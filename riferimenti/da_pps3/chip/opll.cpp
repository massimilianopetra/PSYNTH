/*
 * opll.cpp
 *
 * Yamaha YM2413 (vedi opll.h). Come nel chip, il suono si calcola in decibel: la sinusoide e' una
 * tabella di logaritmi, l'inviluppo e il volume si sommano come attenuazioni e solo alla fine si
 * torna al valore lineare con una tabella di esponenziali.
 *
 * Il chip fa un campione ogni 72 colpi di clock (49 716 Hz); i campioni a 44 100 Hz della finestra
 * si ottengono per interpolazione lineare tra due campioni del chip.
 *
 * Velocita' (14/12/2026, per il Pico 2): i valori che dipendono da strumento e frequenza si ricalcolano
 * in applica() solo dopo una scrittura (prima si rileggevano a ogni campione), il rumore avanza 8 passi
 * alla volta. I campioni sono IDENTICI a quelli di prima: test/prova_opll_veloce.cpp li confronta con
 * la copia congelata in test/opll_rif/.
 */

#include <string.h>
#include "opll.h"
#include "tradu2413.h"

// ------------------------------------------------------------------ tabelle

// Strumenti in ROM del YM2413: la tabella e' in tradu2413.cpp (una sola copia)
#define ROM YM2413_ROM

// Passi dell'inviluppo per i 4 valori bassi del rate (ricerche di andete sul chip)
static const uint8_t PASSI_EG[4][8] = {
	{ 0, 1, 0, 1, 0, 1, 0, 1 },
	{ 0, 1, 0, 1, 1, 1, 0, 1 },
	{ 0, 1, 1, 1, 0, 1, 1, 1 },
	{ 0, 1, 1, 1, 1, 1, 1, 1 },
};

// Moltiplicatore di frequenza (x 2: il valore 0 vale 1/2)
static const uint8_t MULT[16] = { 1, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 20, 24, 24, 30, 30 };

enum { ATTACCO, DECADIMENTO, SOSTEGNO, RILASCIO, SMORZA };
enum { AGG_TLL = 1, AGG_RKS = 2, AGG_EG = 4, AGG_TUTTO = 7 };

static const int EG_MUTO = 127;		// inviluppo spento
static const int EG_MAX = 123;		// sopra questo l'operatore tace
static const int RATE_SMORZA = 12;	// smorzamento prima del KEY ON

// operatori delle percussioni
enum { OP_CASSA1 = 12, OP_CASSA2 = 13, OP_CHARLESTON = 14, OP_RULLANTE = 15, OP_TOM = 16, OP_PIATTO = 17 };

// seno (log2), esponenziale, scala di tastiera, tremolo e vibrato: tabelle costanti, generate da
// genera_tabelle_fm.py
#include "opll_tab.h"

// ------------------------------------------------------------------ registri

Opll::Opll()
{
	campione = 0;
	tick = 0;
	reset();
}

void Opll::voce_da_rom(int n, const uint8_t *d)
{
	Voce *m = &voci[n][0], *p = &voci[n][1];
	for (int i = 0; i < 2; i++)
	{
		Voce *v = i ? p : m;
		v->am = d[i] >> 7 & 1;
		v->pm = d[i] >> 6 & 1;
		v->eg = d[i] >> 5 & 1;
		v->kr = d[i] >> 4 & 1;
		v->ml = d[i] & 15;
		v->kl = d[2 + i] >> 6 & 3;
		v->ar = d[4 + i] >> 4;
		v->dr = d[4 + i] & 15;
		v->sl = d[6 + i] >> 4;
		v->rr = d[6 + i] & 15;
	}
	m->tl = d[2] & 63;
	p->tl = 0;
	m->fb = d[3] & 7;
	p->fb = 0;
	m->ws = d[3] >> 3 & 1;
	p->ws = d[3] >> 4 & 1;
}

void Opll::reset()
{
	for (int i = 0; i < 19; i++)
		voce_da_rom(i, ROM[i]);
	memset(reg, 0, sizeof(reg));
	memset(op, 0, sizeof(op));
	for (int i = 0; i < 18; i++)
	{
		op[i].tipo = i & 1;
		op[i].meta = i & 1;
		op[i].v = &voci[0][i & 1];
		op[i].stato = RILASCIO;
		op[i].eg = EG_MUTO;
		op[i].passi = PASSI_EG[0];
		op[i].onda = seno[0];
		op[i].vib = vibrato[0];
		op[i].richieste = AGG_TUTTO;
	}
	prova = 0;
	percussioni = 0;
	tasti = 0;
	eg_conta = 0;
	pm_fase = am_fase = 0;
	am = 0;
	am_passo = 0xFFFFFFFF;		// am ancora da calcolare
	rumore = 1;
	rumore_corto = 0;
	prec = ora = 0;
	for (int r = 0; r < 0x40; r++)
		scrivi(r, 0);
}

void Opll::imposta_strumento(int ch, int n)
{
	op[2 * ch].strumento = op[2 * ch + 1].strumento = n;
	op[2 * ch].v = &voci[n][op[2 * ch].meta];
	op[2 * ch + 1].v = &voci[n][op[2 * ch + 1].meta];
	op[2 * ch].richieste |= AGG_TUTTO;
	op[2 * ch + 1].richieste |= AGG_TUTTO;
}

void Opll::aggiorna_tasti()
{
	uint32_t nuovi = 0;
	for (int ch = 0; ch < 9; ch++)
		if (reg[0x20 + ch] & 0x10)
			nuovi |= 3u << (2 * ch);
	uint8_t r = reg[0x0E];
	if (percussioni)
	{
		if (r & 0x10) nuovi |= 3u << OP_CASSA1;
		if (r & 0x01) nuovi |= 1u << OP_CHARLESTON;
		if (r & 0x08) nuovi |= 1u << OP_RULLANTE;
		if (r & 0x04) nuovi |= 1u << OP_TOM;
		if (r & 0x02) nuovi |= 1u << OP_PIATTO;
	}
	uint32_t cambiati = tasti ^ nuovi;
	for (int i = 0; i < 18; i++)
	{
		if (!(cambiati >> i & 1))
			continue;
		Operatore &o = op[i];
		if (nuovi >> i & 1)			// KEY ON: prima si smorza la nota precedente
		{
			o.key = 1;
			o.stato = SMORZA;
		}
		else
		{
			o.key = 0;
			if (o.tipo & 1)
				o.stato = RILASCIO;
		}
		o.richieste |= AGG_EG;
	}
	tasti = nuovi;
}

void Opll::aggiorna_percussioni()
{
	uint8_t nuovo = reg[0x0E] >> 5 & 1;
	if (nuovo == percussioni)
		return;
	percussioni = nuovo;
	if (nuovo)
	{
		op[OP_CHARLESTON].tipo = 3;
		op[OP_CHARLESTON].tieni_fase = 1;
		op[OP_RULLANTE].tipo = 3;
		op[OP_TOM].tipo = 3;
		op[OP_PIATTO].tipo = 3;
		op[OP_PIATTO].tieni_fase = 1;
		imposta_strumento(6, 16);
		imposta_strumento(7, 17);
		imposta_strumento(8, 18);
		op[OP_CHARLESTON].volume = (reg[0x37] >> 4) << 2;
		op[OP_TOM].volume = (reg[0x38] >> 4) << 2;
	}
	else
	{
		op[OP_CHARLESTON].tipo = 0;
		op[OP_CHARLESTON].tieni_fase = 0;
		op[OP_RULLANTE].tipo = 1;
		op[OP_TOM].tipo = 0;
		op[OP_PIATTO].tipo = 1;
		op[OP_PIATTO].tieni_fase = 0;
		for (int ch = 6; ch < 9; ch++)
			imposta_strumento(ch, reg[0x30 + ch] >> 4);
	}
}

void Opll::scrivi(int r, uint8_t v)
{
	r &= 0x3F;
	if ((r >= 0x19 && r <= 0x1F) || (r >= 0x29 && r <= 0x2F) || (r >= 0x39))
		r -= 9;			// copie dei registri dei canali
	reg[r] = v;

	if (r < 8)			// strumento utente
	{
		voce_da_rom(0, reg);
		for (int i = 0; i < 18; i++)
			if (op[i].strumento == 0)
				op[i].richieste |= AGG_TUTTO;
	}
	else if (r == 0x0E)
	{
		aggiorna_percussioni();
		aggiorna_tasti();
	}
	else if (r == 0x0F)
		prova = v;
	else if (r >= 0x10 && r <= 0x28 && (r & 0x0F) < 9)
	{
		int ch = r & 0x0F;
		uint16_t fnum = (uint16_t)(reg[0x10 + ch] | (reg[0x20 + ch] & 1) << 8);
		uint8_t blocco = reg[0x20 + ch] >> 1 & 7;
		for (int k = 0; k < 2; k++)
		{
			Operatore &o = op[2 * ch + k];
			o.fnum = fnum;
			o.blocco = blocco;
			o.blk_fnum = (uint16_t)(blocco << 9 | fnum);
			o.richieste |= AGG_TUTTO;
		}
		if (r >= 0x20)
		{
			op[2 * ch + 1].sus = v >> 5 & 1;
			if (op[2 * ch].tipo & 1)
				op[2 * ch].sus = v >> 5 & 1;
			aggiorna_tasti();
		}
	}
	else if (r >= 0x30 && r <= 0x38)
	{
		int ch = r - 0x30;
		if (percussioni && ch >= 6)
		{
			if (ch == 7)
				op[OP_CHARLESTON].volume = (v >> 4) << 2;
			else if (ch == 8)
				op[OP_TOM].volume = (v >> 4) << 2;
			op[2 * ch].richieste |= AGG_TLL;
		}
		else
			imposta_strumento(ch, v >> 4);
		op[2 * ch + 1].volume = (v & 15) << 2;
		op[2 * ch + 1].richieste |= AGG_TLL;
	}
}

// ------------------------------------------------------------------ inviluppo e fase

int Opll::rate_parametro(const Operatore &o) const
{
	if (!(o.tipo & 1) && !o.key)		// modulatore senza KEY ON: fermo
		return 0;
	const Voce &v = *o.v;
	switch (o.stato)
	{
	case ATTACCO: return v.ar;
	case DECADIMENTO: return v.dr;
	case SOSTEGNO: return v.eg ? 0 : v.rr;
	case RILASCIO: return o.sus ? 5 : v.eg ? v.rr : 7;
	case SMORZA: return RATE_SMORZA;
	}
	return 0;
}

// Ricalcola i valori che dipendono da registri e stato (al campione dopo la modifica, come il chip)
void Opll::applica(Operatore &o)
{
	const Voce &v = *o.v;
	// copie della voce e della frequenza (la voce cambia solo con una scrittura, che chiede applica)
	o.onda = seno[v.ws];
	o.am_on = v.am;
	o.fb = v.fb;
	o.sl = v.sl;
	o.pm_on = v.pm;
	o.fnum2 = (o.fnum & 0x1FF) * 2;
	o.mult = MULT[v.ml];
	o.vib = vibrato[(o.fnum >> 6) & 7];
	o.inc0 = (o.fnum2 * o.mult) << o.blocco >> 2;
	if (o.richieste & AGG_TLL)
	{
		int tl = (o.tipo & 1) ? o.volume : v.tl;
		o.tll = ksl[o.blk_fnum >> 5][v.kl] + (tl << 1);
	}
	if (o.richieste & AGG_RKS)
		o.rks = v.kr ? o.blk_fnum >> 8 : o.blk_fnum >> 10;
	if (o.richieste & (AGG_RKS | AGG_EG))
	{
		int p = rate_parametro(o);
		if (p == 0)
			o.rate_h = o.rate_l = o.shift = 0;
		else
		{
			o.rate_h = p + (o.rks >> 2) > 15 ? 15 : p + (o.rks >> 2);
			o.rate_l = o.rks & 3;
			if (o.stato == ATTACCO)
				o.shift = (o.rate_h > 0 && o.rate_h < 12) ? 13 - o.rate_h : 0;
			else
				o.shift = o.rate_h < 13 ? 13 - o.rate_h : 0;
		}
		o.maschera = (1u << o.shift) - 1;
		o.passi = PASSI_EG[o.rate_l];
	}
	o.richieste = 0;
}

void Opll::inizia_inviluppo(Operatore &o)
{
	if (o.v->ar + (o.rks >> 2) >= 15)	// attacco istantaneo
	{
		o.stato = DECADIMENTO;
		o.eg = 0;
	}
	else
		o.stato = ATTACCO;
	o.richieste |= AGG_EG;
}

void Opll::inviluppo(Operatore &o, int i)
{
	uint32_t conta = eg_conta & 0xFFFF;
	bool prova_eg = prova & 1;

	if (!prova_eg && (o.stato == SOSTEGNO || o.stato == RILASCIO) && (o.eg >= EG_MUTO || o.rate_h == 0))
		return;			// livello fermo

	uint32_t maschera = o.maschera;
	const uint8_t *passi = o.passi;

	if (o.stato == ATTACCO)
	{
		if (o.eg > 0 && o.rate_h > 0 && (conta & maschera & ~3u) == 0)
		{
			int s;
			int i = (conta & 0xC) >> 1;
			switch (o.rate_h)
			{
			case 12: s = 4 - passi[i]; break;
			case 13: s = 3 - passi[i]; break;
			case 14: s = 2 - passi[i]; break;
			case 15: s = 0; break;
			default: s = passi[(conta >> o.shift) & 7] ? 4 : 0; break;
			}
			if (s > 0)
			{
				int e = o.eg - (o.eg >> s) - 1;
				o.eg = e < 0 ? 0 : e;
			}
		}
	}
	else if (o.rate_h > 0 && (conta & maschera) == 0)
	{
		int s;
		switch (o.rate_h)
		{
		case 13: s = passi[((conta & 0xC) >> 1) | (conta & 1)]; break;
		case 14: s = passi[(conta & 0xC) >> 1] + 1; break;
		case 15: s = 2; break;
		default: s = passi[(conta >> o.shift) & 7]; break;
		}
		int e = o.eg + s;
		o.eg = e > EG_MUTO ? EG_MUTO : e;
	}

	switch (o.stato)
	{
	case SMORZA:		// nota precedente smorzata: parte l'attacco, la fase riparte da zero
		if (o.eg >= EG_MAX && (conta & maschera) == 0)
		{
			inizia_inviluppo(o);
			if (o.tipo & 1)
			{
				if (!o.tieni_fase)
					o.fase = 0;
				// il compagno: tipo 1 = il modulatore prima (tipo 3, percussione, non ne ha)
				if (o.tipo == 1 && !op[i - 1].tieni_fase)
					op[i - 1].fase = 0;
			}
		}
		break;
	case ATTACCO:
		if (o.eg == 0)
		{
			o.stato = DECADIMENTO;
			o.richieste |= AGG_EG;
		}
		break;
	case DECADIMENTO:
		if ((o.eg >> 3) == o.sl)
		{
			o.stato = SOSTEGNO;
			o.richieste |= AGG_EG;
		}
		break;
	}
	if (prova_eg)
		o.eg = 0;
}

void Opll::passo_fase(Operatore &o)
{
	int inc = o.pm_on ? ((o.fnum2 + o.vib[(pm_fase >> 10) & 7]) * o.mult) << o.blocco >> 2 : o.inc0;
	if (prova & 4)
		o.fase = 0;
	o.fase += inc;
	o.fase &= (1u << 19) - 1;
	o.pg = o.fase >> 9;
}

// ------------------------------------------------------------------ uscita

// Da attenuazione logaritmica a valore lineare (-4095 ... 4095 circa)
inline int Opll::lineare(uint16_t h, const Operatore &o, int am_op)
{
	if (o.eg > EG_MAX)
		return 0;
	int att = o.eg + o.tll + am_op;
	if (att > EG_MUTO)
		att = EG_MUTO;
	int i = h + (att << 4);
	int spost = (i & 0x7F00) >> 8;
	int r = spost >= 16 ? 0 : (espo[(i & 0xFF) ^ 0xFF] + 1024) >> spost;
	return ((i & 0x8000) ? ~r : r) << 1;
}

inline int Opll::modulatore(int ch)
{
	Operatore &o = op[2 * ch];
	int fm = o.fb ? (o.uscita[1] + o.uscita[0]) >> (9 - o.fb) : 0;
	o.uscita[1] = o.uscita[0];
	o.uscita[0] = lineare(o.onda[(o.pg + fm) & 1023], o, o.am_on ? am : 0);
	return o.uscita[0];
}

inline int Opll::portante(int ch, int fm)
{
	Operatore &o = op[2 * ch + 1];
	o.uscita[1] = o.uscita[0];
	o.uscita[0] = lineare(o.onda[(o.pg + 2 * (fm >> 1)) & 1023], o, o.am_on ? am : 0);
	return o.uscita[0];
}

// LFSR: a ogni passo, se il bit 0 e' 1 si inverte con $800200, poi si sposta a destra. Fino a 8 passi
// alla volta: il bit 9 invertito torna al bit 0 solo dopo 9 passi, quindi decidono i bit 0-7 di
// partenza; le loro inversioni (bit 9-16 e 23-30 di b x $800200) non si sovrappongono tra loro.
inline void Opll::avanza_rumore(int n)
{
	while (n > 0)
	{
		int k = n > 8 ? 8 : n;
		uint32_t b = rumore & ((1u << k) - 1);
		rumore = (rumore >> k) ^ ((b * 0x800200u) >> k);
		n -= k;
	}
}

int32_t Opll::calcola()
{
	// tremolo e vibrato
	if (prova & 2)
		pm_fase = am_fase = 0;
	else
	{
		pm_fase += (prova & 8) ? 1024 : 1;
		am_fase += (prova & 8) ? 64 : 1;
	}
	if ((am_fase >> 6) != am_passo)
	{
		am_passo = am_fase >> 6;
		am = onda_am[am_passo % sizeof(onda_am)];
	}

	// rumore "corto" di charleston e piatto: bit delle loro fasi
	uint32_t h = op[OP_CHARLESTON].pg, c = op[OP_PIATTO].pg;
	rumore_corto = (uint8_t)(((h >> 2 ^ h >> 7) | (h >> 3 ^ c >> 5) | (c >> 3 ^ c >> 5)) & 1);

	eg_conta++;
	for (int i = 0; i < 18; i++)
	{
		Operatore &o = op[i];
		if (o.richieste)
			applica(o);
		inviluppo(o, i);
		passo_fase(o);
	}

	int32_t s = 0;
	for (int ch = 0; ch < 6; ch++)
		s += -portante(ch, modulatore(ch)) >> 1;
	if (!percussioni)
	{
		for (int ch = 6; ch < 9; ch++)
			s += -portante(ch, modulatore(ch)) >> 1;
		avanza_rumore(18);
		return s;
	}

	// percussioni (a volume pieno, il doppio dei canali melodici)
	s += portante(6, modulatore(6));		// cassa
	avanza_rumore(14);

	Operatore &hh = op[OP_CHARLESTON];
	uint16_t f = rumore_corto ? ((rumore & 1) ? 0x2D0 : 0x234) : ((rumore & 1) ? 0x34 : 0xD0);
	s += lineare(hh.onda[f], hh, 0);
	Operatore &sd = op[OP_RULLANTE];
	f = (sd.pg >> 8 & 1) ? ((rumore & 1) ? 0x300 : 0x200) : ((rumore & 1) ? 0x000 : 0x100);
	s += lineare(sd.onda[f], sd, 0);
	avanza_rumore(2);

	Operatore &tom = op[OP_TOM];
	s += lineare(tom.onda[tom.pg], tom, 0);
	Operatore &cym = op[OP_PIATTO];
	s += lineare(cym.onda[rumore_corto ? 0x300 : 0x100], cym, 0);
	avanza_rumore(2);
	return s;
}

void Opll::allinea(uint64_t c, uint32_t hz)
{
	campione = c * CAMPIONI / hz;
	tick = campione * CLOCK / (72ull * CAMPIONI);
}

void Opll::avanza(uint64_t c, uint32_t hz, std::vector<int16_t> &out, size_t da)
{
	uint64_t fine = c * CAMPIONI / hz;
	const uint64_t T = 72ull * CAMPIONI;		// durata di un campione del chip (in 1/(CLOCK x CAMPIONI) s)

	for (size_t i = da; campione < fine; i++, campione++)
	{
		uint64_t t = campione * CLOCK;		// istante del campione d'uscita
		while (tick == 0 || (tick - 1) * T < t)		// l'ultimo campione del chip (ora) non e' prima di t
		{
			prec = ora;
			ora = calcola();
			tick++;
		}
		// t sta tra i campioni del chip tick - 2 (prec, prima di t) e tick - 1 (ora)
		double frac = (double)(t - (tick - 2) * T) / T;
		if (tick < 2)
			frac = 1;
		double v = prec + (ora - prec) * frac;
		// un canale melodico al massimo (2042) vale circa come un canale dell'AY al massimo
		double s = v * 2.0;
		if (i < out.size())
			s += out[i];
		if (s > 32767) s = 32767;
		if (s < -32768) s = -32768;
		int16_t w = (int16_t)s;
		if (i < out.size())
			out[i] = w;
		else
			out.push_back(w);
	}
}
