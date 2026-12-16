/*
 * opl2.cpp
 *
 * Yamaha YM3812 (vedi opl2.h). Come nel chip, il suono si calcola in decibel: la sinusoide e' una
 * tabella di logaritmi, l'inviluppo, il livello e il tremolo si sommano come attenuazioni e solo
 * alla fine si torna al valore lineare con una tabella di esponenziali. L'uscita passa per il
 * convertitore YM3014 (virgola mobile, mantissa di 10 bit), che ne tronca i bit bassi.
 *
 * Il chip fa un campione ogni 72 colpi di clock (49 716 Hz); i campioni a 44 100 Hz della finestra
 * si ottengono per interpolazione lineare tra due campioni del chip (ricampiona.h).
 */

#include <string.h>
#include "opl2.h"

// ------------------------------------------------------------------ tabelle

enum { ATTACCO, DECADIMENTO, SOSTEGNO, RILASCIO };

static const int EG_ZITTO = 0x380;		// sopra questa attenuazione l'operatore tace

// Passi dell'inviluppo: per ogni rate a 6 bit, 8 incrementi da 4 bit (il colpo dell'inviluppo
// sceglie quale); nell'attacco sono la frazione (in sedicesimi) di cui scende l'attenuazione
static const uint32_t PASSI_EG[64] = {
	0x00000000, 0x00000000, 0x10101010, 0x10101010,
	0x10101010, 0x10101010, 0x11101110, 0x11101110,
	0x10101010, 0x10111010, 0x11101110, 0x11111110,
	0x10101010, 0x10111010, 0x11101110, 0x11111110,
	0x10101010, 0x10111010, 0x11101110, 0x11111110,
	0x10101010, 0x10111010, 0x11101110, 0x11111110,
	0x10101010, 0x10111010, 0x11101110, 0x11111110,
	0x10101010, 0x10111010, 0x11101110, 0x11111110,
	0x10101010, 0x10111010, 0x11101110, 0x11111110,
	0x10101010, 0x10111010, 0x11101110, 0x11111110,
	0x10101010, 0x10111010, 0x11101110, 0x11111110,
	0x10101010, 0x10111010, 0x11101110, 0x11111110,
	0x11111111, 0x21112111, 0x21212121, 0x22212221,
	0x22222222, 0x42224222, 0x42424242, 0x44424442,
	0x44444444, 0x84448444, 0x84848484, 0x88848884,
	0x88888888, 0x88888888, 0x88888888, 0x88888888,
};

// Scala di tastiera: attenuazione (in passi di TL, 0,75 dB) per i 4 bit alti di F-NUM, al blocco 7;
// 8 passi (6 dB) in meno per ogni blocco sotto il 7
static const uint8_t KSL[16] = { 0, 24, 32, 37, 40, 43, 45, 47, 48, 50, 51, 52, 53, 54, 55, 56 };

// Vibrato: scarto di F-NUM (in ottavi dei suoi 3 bit alti) nelle 8 parti del periodo
static const int8_t VIBRATO[8] = { 8, 4, 0, -4, -8, -4, 0, 4 };

// forme d'onda (log2) ed esponenziale: tabelle costanti, generate da genera_tabelle_fm.py
#include "opl2_tab.h"

static inline int32_t limita(int32_t v)
{
	return v > 32767 ? 32767 : v < -32768 ? -32768 : v;
}

// Convertitore YM3014: il campione diventa mantissa di 10 bit + esponente di 3; i bit sotto la
// mantissa si perdono
static int32_t dac(int32_t v)
{
	v = limita(v);
	int32_t a = v < 0 ? ~v : v;
	int esponente = 1;
	while (esponente < 7 && (a >> (8 + esponente)) != 0)
		esponente++;
	return v & ~((1 << (esponente - 1)) - 1);
}

// ------------------------------------------------------------------ registri

Opl2::Opl2()
{
	reset();
}

void Opl2::reset()
{
	memset(reg, 0, sizeof(reg));
	memset(op, 0, sizeof(op));
	memset(can, 0, sizeof(can));
	for (int i = 0; i < 18; i++)
	{
		op[i].att = 0x3FF;
		op[i].stato = RILASCIO;
	}
	da_preparare = true;
	eg_conta = 0;
	am_conta = pm_conta = 0;
	am = 0;
	rumore = 1;
	rc.prec = rc.ora = 0;
}

void Opl2::scrivi(int r, uint8_t v)
{
	r &= 0xFF;
	reg[r] = v;
	da_preparare = true;		// i valori ricavati si rifanno al prossimo campione, come nel chip
	if (r >= 0xB0 && r <= 0xB8)		// KEY del canale: tutti e due gli operatori
	{
		int m = modulatore(r - 0xB0);
		uint8_t k = v >> 5 & 1;
		op[m].tasti = (uint8_t)((op[m].tasti & ~1) | k);
		op[m + 3].tasti = (uint8_t)((op[m + 3].tasti & ~1) | k);
	}
	else if (r == 0xBD)				// KEY delle percussioni (solo con il modo percussioni)
	{
		uint8_t b = (v & 0x20) ? v : 0;
		static const struct { uint8_t op, bit; } TAMBURI[6] = {
			{ 12, 4 }, { 15, 4 },	// cassa: canale 6, tutti e due gli operatori
			{ 13, 0 },				// charleston: modulatore del canale 7
			{ 16, 3 },				// rullante: portante del canale 7
			{ 14, 2 },				// tom: modulatore del canale 8
			{ 17, 1 },				// piatto: portante del canale 8
		};
		for (int i = 0; i < 6; i++)
		{
			Operatore &o = op[TAMBURI[i].op];
			o.tasti = (uint8_t)((o.tasti & ~2) | (b >> TAMBURI[i].bit & 1) << 1);
		}
	}
}

// ------------------------------------------------------------------ valori ricavati

static inline uint8_t rate_vero(int r, int ksr)
{
	return (uint8_t)(r == 0 ? 0 : (r + ksr > 63 ? 63 : r + ksr));
}

void Opl2::prepara_op(Operatore &o, int n, int ch)
{
	int ro = registro_op(n);
	uint8_t r20 = reg[0x20 + ro], r40 = reg[0x40 + ro], r60 = reg[0x60 + ro], r80 = reg[0x80 + ro];

	o.blk_fnum = (uint16_t)((reg[0xB0 + ch] & 0x1F) << 8 | reg[0xA0 + ch]);
	int blocco = o.blk_fnum >> 10 & 7;
	o.forma = (reg[0x01] & 0x20) ? reg[0xE0 + ro] & 3 : 0;
	o.am = r20 >> 7 & 1;
	o.pm = r20 >> 6 & 1;
	int m = r20 & 15;			// moltiplicatore x 2: 1/2, 1, 2, ... 10, 10, 12, 12, 15, 15
	o.mult = (uint8_t)(((m & 0xE) | (0xC2AA >> m & 1)) * 2);
	if (o.mult == 0)
		o.mult = 1;
	o.passo = passo_fase(o, 0);

	o.livello = (uint16_t)((r40 & 63) << 3);
	int k = r40 >> 6;			// KSL: 1 = 3 dB/ottava, 2 = 1,5, 3 = 6
	int sposta = (k & 1) << 1 | k >> 1;
	if (sposta)
	{
		int a = KSL[o.blk_fnum >> 6 & 15] - 8 * (7 - blocco);
		if (a > 0)
			o.livello = (uint16_t)(o.livello + (a << sposta));
	}

	int sl = r80 >> 4;			// 15 vale 31: 93 dB
	sl |= (sl + 1) & 0x10;
	o.sostegno = (uint16_t)(sl << 5);

	// codice di tastiera: blocco e un bit di F-NUM (scelto da NOTE-SEL)
	int nts = reg[0x08] >> 6 & 1;
	int codice = blocco << 1 | (o.blk_fnum >> (9 - nts) & 1);
	int ksr = codice >> ((r20 & 0x10) ? 0 : 2);
	o.rate[ATTACCO] = rate_vero((r60 >> 4) * 4, ksr);
	o.rate[DECADIMENTO] = rate_vero((r60 & 15) * 4, ksr);
	o.rate[SOSTEGNO] = (r20 & 0x20) ? 0 : rate_vero((r80 & 15) * 4, ksr);	// EG = 1: suono tenuto
	o.rate[RILASCIO] = rate_vero((r80 & 15) * 4, ksr);

	uint8_t t = o.tasti != 0;
	if (t != o.tasto)
	{
		o.tasto = t;
		if (t)
			inizia_attacco(o);
		else if (o.stato < RILASCIO)
			o.stato = RILASCIO;
	}
}

void Opl2::prepara()
{
	for (int ch = 0; ch < 9; ch++)
	{
		int m = modulatore(ch);
		prepara_op(op[m], m, ch);
		prepara_op(op[m + 3], m + 3, ch);
	}
}

// ------------------------------------------------------------------ inviluppo e fase

uint32_t Opl2::passo_fase(const Operatore &o, int pm_lfo) const
{
	uint32_t fnum = (uint32_t)(o.blk_fnum & 0x3FF) << 2;		// F-NUM con 2 bit di frazione
	fnum = (fnum + ((pm_lfo * (o.blk_fnum >> 7 & 7)) >> 1)) & 0xFFF;
	uint32_t passo = (fnum << (o.blk_fnum >> 10 & 7)) >> 2;
	return (passo * o.mult) >> 1;
}

void Opl2::inizia_attacco(Operatore &o)
{
	if (o.stato == ATTACCO)
		return;
	o.stato = ATTACCO;
	o.fase = 0;
	if (o.rate[ATTACCO] >= 62)		// attacco istantaneo
		o.att = 0;
}

void Opl2::inviluppo(Operatore &o)
{
	if (o.stato == ATTACCO && o.att == 0)
		o.stato = DECADIMENTO;
	if (o.stato == DECADIMENTO && o.att >= o.sostegno)
		o.stato = SOSTEGNO;

	uint32_t rate = o.rate[o.stato];
	uint32_t sh = rate >> 2;
	uint32_t c = eg_conta << sh;
	if (c & 0x7FF)
		return;
	uint32_t i = c >> (sh <= 11 ? 11 : sh) & 7;
	int passo = (int)(PASSI_EG[rate] >> (4 * i) & 15);
	int a = o.att;
	if (o.stato == ATTACCO)
	{
		if (rate < 62)
			a += (~a * passo) >> 4;		// scende di una frazione di se' stessa: curva esponenziale
	}
	else
	{
		a += passo;
		if (a >= 0x400)
			a = 0x3FF;
	}
	o.att = (uint16_t)a;
}

// ------------------------------------------------------------------ uscita

// Uscita di un operatore (-8168 ... 8168) alla fase data (10 bit bassi)
int32_t Opl2::volume(const Operatore &o, uint32_t fase) const
{
	if (o.att > EG_ZITTO)
		return 0;
	uint16_t s = forme[o.forma][fase & 1023];
	uint32_t e = o.att + (o.am ? am : 0) + o.livello;
	if (e > 0x3FF)
		e = 0x3FF;
	uint32_t x = (s & 0x7FFF) + (e << 2);
	int32_t r = potenza[x & 0xFF] >> (x >> 8);
	return (s & 0x8000) ? -r : r;
}

int32_t Opl2::canale_normale(int ch)
{
	Canale &c = can[ch];
	Operatore &m = op[modulatore(ch)], &p = op[modulatore(ch) + 3];
	int fb = reg[0xC0 + ch] >> 1 & 7;
	int32_t mod = fb ? (c.ritorno[0] + c.ritorno[1]) >> (10 - fb) : 0;
	c.ultimo = volume(m, (m.fase >> 10) + mod);
	// la portante usa l'uscita del modulatore del campione prima
	if (!(reg[0xC0 + ch] & 1))		// CON = 0: modulatore -> portante
		return volume(p, (p.fase >> 10) + (c.ritorno[1] >> 1)) >> 1;
	return limita((c.ritorno[1] >> 1) + (volume(p, p.fase >> 10) >> 1));	// CON = 1: somma
}

int32_t Opl2::calcola()
{
	if (da_preparare)
	{
		prepara();
		da_preparare = false;
	}
	eg_conta++;

	// rumore delle percussioni, tremolo (210 x 64 passi, 3,7 Hz) e vibrato (8192 passi, 6,1 Hz)
	rumore <<= 1;		// il bit nuovo viene dai bit 23, 9, 8, 1 dopo lo scorrimento
	rumore |= (rumore >> 23 ^ rumore >> 9 ^ rumore >> 8 ^ rumore >> 1) & 1;
	uint32_t a = am_conta++;
	if (a >= 210 * 64 - 1)
		am_conta = 0;
	am = (uint8_t)(((a < 105 * 64) ? a : 210 * 64 + 63 - a) >> ((reg[0xBD] & 0x80) ? 7 : 9));
	int pm_lfo = VIBRATO[pm_conta++ >> 10 & 7] >> ((reg[0xBD] & 0x40) ? 0 : 1);

	for (int ch = 0; ch < 9; ch++)
	{
		can[ch].ritorno[0] = can[ch].ritorno[1];
		can[ch].ritorno[1] = can[ch].ultimo;
	}
	for (int i = 0; i < 18; i++)
	{
		Operatore &o = op[i];
		inviluppo(o);
		o.fase += o.pm ? passo_fase(o, pm_lfo) : o.passo;
	}

	int32_t s = 0;
	if (!(reg[0xBD] & 0x20))
	{
		for (int ch = 0; ch < 9; ch++)
			s += canale_normale(ch);
		return dac(s);
	}

	// percussioni: canali 6-8 (al doppio del volume dei canali melodici)
	for (int ch = 0; ch < 6; ch++)
		s += canale_normale(ch);

	Canale &c6 = can[6];
	int fb = reg[0xC6] >> 1 & 7;
	int32_t mod = fb ? (c6.ritorno[0] + c6.ritorno[1]) >> (10 - fb) : 0;
	c6.ultimo = volume(op[12], (op[12].fase >> 10) + mod);
	mod = (reg[0xC6] & 1) ? 0 : c6.ultimo >> 1;
	s += (volume(op[15], (op[15].fase >> 10) + mod) >> 1) * 2;		// cassa

	uint32_t f13 = op[13].fase >> 10, f17 = op[17].fase >> 10;
	uint32_t scelta = ((f13 >> 2 ^ f13 >> 7) | f13 >> 3 | (f17 >> 5 ^ f17 >> 3)) & 1;
	uint32_t r = rumore >> 23 & 1;
	int32_t t = volume(op[13], scelta << 9 | (0xD0 >> (2 * (r ^ scelta)))) >> 1;	// charleston
	t += volume(op[16], (0x100u << (f13 >> 8 & 1)) ^ (r << 8)) >> 1;				// rullante
	s += limita(t) * 2;
	t = volume(op[14], op[14].fase >> 10) >> 1;							// tom
	t += volume(op[17], 0x100 | scelta << 9) >> 1;						// piatto
	s += limita(t) * 2;
	return dac(s);
}

