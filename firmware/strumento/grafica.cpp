// grafica.cpp - vedi grafica.h

#include "grafica.h"
#include "grafica_tabelle.h"
#include "parametri.h"
#include "strumento.h"

// valore di una tabella di forma (CURVA_PUNTI + 1 punti) a i / n del suo tempo, interpolato
static int32_t forma(const int32_t* t, int i, int n)
{
	if (n <= 0 || i >= n) return t[CURVA_PUNTI];
	int32_t p = (int32_t)((int64_t)i * CURVA_PUNTI * 256 / n);		// posizione in 1/256 di punto
	int32_t k = p >> 8, f = p & 255;
	return t[k] + (((t[k + 1] - t[k]) * f) >> 8);
}

// ------------------------------------------------------------------ inviluppo

LarghezzeAdsr grafica_larghezze_adsr(int a, int de, int ri, int l)
{
	LarghezzeAdsr w;
	w.s = l / 6;
	int massimo = (l - w.s) / 3;
	w.a = 3 + (a & 127) * (massimo - 3) / 127;
	w.d = 3 + (de & 127) * (massimo - 3) / 127;
	w.r = 3 + (ri & 127) * (massimo - 3) / 127;
	return w;
}

int32_t grafica_livello_adsr(int a, int de, int so, int ri, int l, int x)
{
	LarghezzeAdsr w = grafica_larghezze_adsr(a, de, ri, l);
	int32_t S = (so & 127) ? env_sostegno[so & 127] >> 15 : 0;		// come il motore: (S / 127) ^ 1,2
	if (x < 0) return 0;
	if (x < w.a) return forma(CURVA_ATTACCO, x, w.a);
	x -= w.a;
	if (x < w.d) return S + (int32_t)(((int64_t)(32768 - S) * forma(CURVA_CALO, x, w.d)) >> 15);
	x -= w.d;
	if (x < w.s) return S;
	x -= w.s;
	if (x < w.r) return (int32_t)(((int64_t)S * forma(CURVA_CALO, x, w.r)) >> 15);
	return 0;
}

// riempie sotto la curva (colonna per colonna) e la traccia spessa 2 pixel
static void traccia(Display& d, int x, int y_prima, int y, int fondo, uint8_t chiaro, uint8_t scuro, bool riempi)
{
	if (riempi && y < fondo) display_rettangolo(d, x, y, 1, fondo - y, scuro);
	display_linea(d, x - 1, y_prima, x, y, chiaro);
	display_linea(d, x - 1, y_prima - 1, x, y - 1, chiaro);
}

void grafica_adsr(Display& d, Riquadro r, int at, int de, int so, int ri, bool porta, uint8_t chiaro, uint8_t scuro)
{
	int x0 = r.x + 8, l = r.l - 16, y0 = r.y + 10, a = r.a - 26, fondo = y0 + a;
	LarghezzeAdsr w = grafica_larghezze_adsr(at, de, ri, l);
	display_rettangolo(d, x0, y0, l, 1, C_GRIGLIA);					// livello 1,0
	display_rettangolo(d, x0, fondo, l, 1, C_BORDO);					// livello 0
	int confini[4] = { w.a, w.a + w.d, w.a + w.d + w.s, w.a + w.d + w.s + w.r };
	for (int c : confini)
		for (int y = y0; y < fondo; y += 4) display_pixel(d, x0 + c, y, C_BORDO);
	int y_prima = fondo;
	for (int x = 0; x <= confini[3] && x < l; x++) {
		int y = fondo - (int)((int64_t)grafica_livello_adsr(at, de, so, ri, l, x) * a >> 15);
		traccia(d, x0 + x, x ? y_prima : y, y, fondo, chiaro, scuro, true);
		y_prima = y;
	}
	// nomi dei tratti sotto la curva, centrati sul loro tratto
	const char* nomi[4] = { "A", "D", "S", "R" };
	int inizio = 0;
	for (int k = 0; k < 4; k++) {
		int centro = x0 + (inizio + confini[k]) / 2;
		display_testo(d, centro - 2, fondo + 5, nomi[k], C_SPENTO);
		inizio = confini[k];
	}
	if (porta) display_testo(d, r.x + r.l - 8 - display_larghezza_testo("AMP: GATE"), r.y + 4, "AMP: GATE", C_GIALLO);
}

// ------------------------------------------------------------------ filtri

int32_t log2_q16(uint64_t x)
{
	if (x == 0) return INT32_MIN;
	int n = 63 - __builtin_clzll(x);
	uint64_t m = n >= 30 ? x >> (n - 30) : x << (30 - n);		// mantissa in [1, 2), Q30
	int32_t r = n << 16;
	for (int b = 15; b >= 0; b--) {								// un bit alla volta, elevando al quadrato
		m = (m * m) >> 30;
		if (m >= (2ull << 30)) { m >>= 1; r |= 1 << b; }
	}
	return r;
}

uint32_t rapporto_q12(int32_t delta, int ottave_max)
{
	int32_t lim = ottave_max * 3072;
	if (delta > lim) delta = lim;
	if (delta < -lim) delta = -lim;
	int32_t ottava = delta >= 0 ? delta / 3072 : -((-delta + 3071) / 3072);	// verso -infinito
	int32_t i = delta - ottava * 3072;										// 0 - 3071
	uint64_t base = ((uint64_t)fase_ottava[i] << 24) / fase_ottava[0];	// 2^(i / 3072) in Q24
	int sposta = 12 - ottava;											// da Q24 a Q12, per 2^ottava (6-18)
	return (uint32_t)((base + (1ull << (sposta - 1))) >> sposta);
}

static const int64_t DB_PER_OTTAVA_Q16 = 197283;		// 10 log10(2) = 3,0103 dB in Q16

int32_t grafica_db_filtro(const Suono& s, int32_t passo)
{
	int32_t taglio = taglio_base(s);						// come il filtro vero: dentro la sua tabella
	if (taglio < 0) taglio = 0;
	if (taglio > FILTRO_PASSO_MAX - 1) taglio = FILTRO_PASSO_MAX - 1;
	int64_t k = (int64_t)risonanza_k[s.risonanza & 127] >> 16;	// Q28 -> Q12, come il motore
	int64_t w = rapporto_q12(passo - taglio, 4);
	int64_t w2 = (w * w) >> 12, w3 = (w2 * w) >> 12, w4 = (w2 * w2) >> 12;
	int64_t re = 4096 - 6 * w2 + w4 + k, im = 4 * w - 4 * w3;		// (1 + jw)^4 + k
	int64_t l2 = log2_q16((uint64_t)(re * re + im * im)) - (24 << 16);	// log2 |D|^2 (Q24 -> numero vero)
	int64_t db = -l2 * DB_PER_OTTAVA_Q16;							// Q32
	int pa = s.passa_alto & 3;
	if (pa) {
		int64_t h = rapporto_q12(passo - PASSA_ALTO_PASSO[pa], 6), h2 = h * h;	// |jh / (1 + jh)|^2
		db += ((int64_t)log2_q16((uint64_t)h2) - log2_q16((uint64_t)(h2 + (1ll << 24)))) * DB_PER_OTTAVA_Q16;
	}
	return (int32_t)(db >> 24);
}

void grafica_filtro(Display& d, Riquadro r, const Suono& s, uint8_t chiaro, uint8_t scuro)
{
	const int32_t DB_ALTO = 18 * 256, DB_BASSO = -48 * 256;
	int x0 = r.x + 8, l = r.l - 16, y0 = r.y + 6, a = r.a - 20, fondo = y0 + a;
	auto x_di = [&](int32_t passo) { return x0 + (int)((int64_t)(passo - FILTRO_GRAFICO_DA) * l / (FILTRO_GRAFICO_A - FILTRO_GRAFICO_DA)); };
	auto y_di = [&](int32_t db) {
		if (db > DB_ALTO) db = DB_ALTO;
		if (db < DB_BASSO) db = DB_BASSO;
		return y0 + (int)((int64_t)(DB_ALTO - db) * a / (DB_ALTO - DB_BASSO));
	};
	// griglia: 0 dB e -24 dB; 100 Hz, 1 kHz, 10 kHz
	display_rettangolo(d, x0, y_di(0), l, 1, C_BORDO);
	display_rettangolo(d, x0, y_di(-24 * 256), l, 1, C_GRIGLIA);
	const int32_t passi[3] = { PASSO_100_HZ, PASSO_1_KHZ, PASSO_10_KHZ };
	const char* nomi[3] = { "100", "1K", "10K" };
	for (int k = 0; k < 3; k++) {
		int x = x_di(passi[k]);
		display_rettangolo(d, x, y0, 1, a, C_GRIGLIA);
		display_testo(d, x - display_larghezza_testo(nomi[k]) / 2, fondo + 4, nomi[k], C_SPENTO);
	}
	display_testo(d, x0 + 2, y_di(0) - 9, "0 DB", C_SPENTO);
	// curva
	int y_prima = 0;
	for (int x = 0; x < l; x++) {
		int32_t passo = FILTRO_GRAFICO_DA + (int32_t)((int64_t)x * (FILTRO_GRAFICO_A - FILTRO_GRAFICO_DA) / l);
		int y = y_di(grafica_db_filtro(s, passo));
		traccia(d, x0 + x, x ? y_prima : y, y, fondo, chiaro, scuro, true);
		y_prima = y;
	}
	// segno del taglio
	int xt = x_di(taglio_base(s));
	if (xt >= x0 && xt < x0 + l)
		for (int y = y0; y < fondo; y += 3) display_pixel(d, xt, y, C_GIALLO);
}

// ------------------------------------------------------------------ oscillatore

int32_t grafica_onda(const Suono& s, uint32_t fase, uint32_t& rumore)
{
	uint32_t t = fase << 1;							// fase del giro dell'oscillatore (due giri)
	bool secondo = fase >= 0x80000000u;				// il sub cambia a ogni giro
	OscParametri op;
	voce_forma(op, s.forma);
	uint32_t larghezza = 1u << 31;
	if (s.forma == ONDA_IMPULSO || s.forma == ONDA_SEGA_IMPULSO)
		larghezza -= pwm_riduzione[s.larghezza & 127];	// stessa curva della voce
	int32_t pesi = 0, somma = 0;						// segnali in Q12, pesi 0-128 come nella voce
	if (op.sega) { somma += 128 * ((int32_t)(t >> 19) - 4096); pesi += 128; }
	if (op.impulso) { somma += 128 * (t < larghezza ? -4096 : 4096); pesi += 128; }	// basso all'inizio, come la voce
	if (op.triangolo) {
		int32_t a = (int32_t)(t - 0x80000000u);
		uint32_t m = a < 0 ? 0u - (uint32_t)a : (uint32_t)a;
		somma += 128 * (4096 - (int32_t)(m >> 18)); pesi += 128;
	}
	if (op.seno) { somma += 128 * (seno[t >> 22] >> 18); pesi += 128; }
	int sub = (s.sub & 127) + ((s.sub & 127) == 127);
	if (sub) { somma += sub * (secondo ? 4096 : -4096); pesi += sub; }
	int rum = (s.rumore & 127) + ((s.rumore & 127) == 127);
	if (rum) {
		rumore ^= rumore << 13; rumore ^= rumore >> 17; rumore ^= rumore << 5;
		somma += rum * ((int32_t)rumore >> 19);
		pesi += rum;
	}
	return pesi ? somma / pesi : 0;
}

void grafica_oscillatore(Display& d, Riquadro r, const Suono& s, uint8_t chiaro, uint8_t scuro)
{
	int x0 = r.x + 8, l = r.l - 16, y0 = r.y + 18, a = r.a - 26, mezzo = y0 + a / 2;
	display_rettangolo(d, x0, mezzo, l, 1, C_BORDO);
	uint32_t rumore = 2463534242u;					// sempre lo stesso: il disegno non tremola
	int y_prima = mezzo;
	for (int x = 0; x < l; x++) {
		uint32_t fase = (uint32_t)((uint64_t)x * 0x100000000ull / (uint32_t)l);
		int y = mezzo - grafica_onda(s, fase, rumore) * (a / 2) / 4096;
		if (y != mezzo) display_rettangolo(d, x0 + x, y < mezzo ? y : mezzo, 1, y < mezzo ? mezzo - y : y - mezzo, scuro);
		display_linea(d, x0 + x - 1, x ? y_prima : y, x0 + x, y, chiaro);
		y_prima = y;
	}
	// che cosa suona, in alto a sinistra
	static const char* forme[NUM_FORME_ONDA] = { "SAWTOOTH", "SQUARE", "PULSE", "TRIANGLE", "SINE", "SAW+PULSE", "OSCILLATOR OFF" };
	char t[64] = "";
	strcat(t, forme[s.forma >= 0 && s.forma < NUM_FORME_ONDA ? s.forma : 0]);
	if ((s.forma == ONDA_IMPULSO || s.forma == ONDA_SEGA_IMPULSO) && s.pwm) strcat(t, s.pwm == PWM_LFO ? " (PWM LFO)" : " (PWM ENV)");
	if (s.sub) strcat(t, " + SUB");
	if (s.rumore) strcat(t, " + NOISE");
	display_testo(d, r.x + 8, r.y + 5, t, chiaro);
}

// ------------------------------------------------------------------ LFO

int32_t grafica_lfo_valore(int forma, uint32_t fase, int giro)
{
	switch (forma) {
	case LFO_QUADRA: return fase < 0x80000000u ? 4096 : -4096;
	case LFO_SEGA:   return (int32_t)(fase >> 19) - 4096;
	case LFO_CASUALE: {											// un valore fisso per giro, sempre lo stesso
		uint32_t h = (uint32_t)giro * 2654435761u + 12345u;
		h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
		return (int32_t)(h >> 19) - 4096;
	}
	default: {												// triangolo arrotondato come l'LFO (lfo.h)
		int32_t s = (int32_t)fase;
		uint32_t a = s < 0 ? 0u - (uint32_t)s : (uint32_t)s;
		int32_t t = (int32_t)(a >> 18) - 4096;
		return (int32_t)((int64_t)t * (3 * 4096 * 4096 / 2 - t * t / 2) / (4096 * 4096));
	}
	}
}

void grafica_lfo(Display& d, Riquadro r, const Suono& s, uint8_t chiaro, uint8_t scuro)
{
	const int GIRI = 3;
	int x0 = r.x + 8, l = r.l - 16, y0 = r.y + 18, a = r.a - 26, mezzo = y0 + a / 2;
	display_rettangolo(d, x0, mezzo, l, 1, C_BORDO);
	// ritardo come il motore (stesse tabelle, blocco per blocco): muto, poi salita in linea retta fino al pieno;
	// meta' riquadro = 6 s (una volta e mezza il ritardo piu' lungo, 3,9 s). Riga tratteggiata dove arriva al 95%.
	const int BLOCCHI_META = 6 * FREQ_CAMPIONAMENTO / LFO_BLOCCO;
	const int64_t muti = lfo_attesa[s.lfo_ritardo & 127];
	const int32_t passo = lfo_salita[s.lfo_ritardo & 127];
	int32_t amp[400];
	int n_amp = l < 400 ? l : 400, rampa = 0;
	{
		int32_t am = 0;
		int64_t fatti = 0;
		for (int x = 0; x < n_amp; x++) {
			int64_t fino = (int64_t)(x + 1) * BLOCCHI_META / (l / 2);
			for (; fatti < fino && am < LFO_UNO; fatti++)
				if (fatti >= muti) am = am < LFO_UNO - passo ? am + passo : LFO_UNO;
			amp[x] = am;
			if (!rampa && am >= LFO_UNO / 20 * 19) rampa = x;
		}
	}
	if (rampa > 1) for (int y = y0; y < y0 + a; y += 4) display_pixel(d, x0 + rampa, y, C_BORDO);
	int y_prima = mezzo;
	for (int x = 0; x < l; x++) {
		uint64_t p = (uint64_t)x * GIRI * 0x100000000ull / (uint32_t)l;
		int32_t v = grafica_lfo_valore(s.lfo_forma, (uint32_t)p, (int)(p >> 32));
		v = (int32_t)(((int64_t)v * amp[x < n_amp ? x : n_amp - 1]) >> 30);
		int y = mezzo - v * (a / 2) / 4096;
		if (y != mezzo) display_rettangolo(d, x0 + x, y < mezzo ? y : mezzo, 1, y < mezzo ? mezzo - y : y - mezzo, scuro);
		display_linea(d, x0 + x - 1, x ? y_prima : y, x0 + x, y, chiaro);
		display_linea(d, x0 + x - 1, (x ? y_prima : y) - 1, x0 + x, y - 1, chiaro);
		y_prima = y;
	}
	static const char* nomi[NUM_FORME_LFO] = { "TRIANGLE", "SQUARE", "SAWTOOTH", "RANDOM" };
	display_testo(d, r.x + 8, r.y + 5, nomi[s.lfo_forma >= 0 && s.lfo_forma < NUM_FORME_LFO ? s.lfo_forma : 0], chiaro);
	if (rampa > 1) display_testo(d, x0 + rampa + 4, r.y + 5, "DELAY", C_SPENTO);
}

// ------------------------------------------------------------------ modo: unisono e chorus

int grafica_unisono_x(int k, int n, int desintonia, int meta_larghezza)
{
	return unisono_scarto(k, n, desintonia) * meta_larghezza / 128;	// 128 = mezzo semitono = bordo
}

void grafica_modo(Display& d, Riquadro r, const Suono& s, uint8_t chiaro, uint8_t scuro)
{
	// a sinistra: unisono. Una riga verticale per voce, sul centro se non c'e' desintonia
	int ml = r.l / 2 - 12, cx = r.x + 6 + ml / 2, y0 = r.y + 20, a = r.a - 36;
	int n = 1 << (s.unisono & 3);
	display_rettangolo(d, cx - ml / 2, y0 + a, ml, 1, C_BORDO);
	display_rettangolo(d, cx, y0, 1, a, C_GRIGLIA);
	for (int k = 0; k < n; k++) {
		int x = cx + grafica_unisono_x(k, n, s.desintonia, ml / 2 - 4);
		int alto = a * (k + 1) / (n + 1);							// altezze diverse: le voci si vedono anche sovrapposte
		display_rettangolo(d, x - 1, y0 + a - alto, 3, alto, chiaro);
	}
	char t[24] = "UNISON: ";
	char num[4]; numero_testo(n, num);
	strcat(t, num); strcat(t, n == 1 ? " VOICE" : " VOICES");
	display_testo(d, r.x + 8, r.y + 5, t, chiaro);
	display_testo(d, cx - ml / 2, y0 + a + 4, "-50", C_SPENTO);
	display_testo(d, cx + ml / 2 - display_larghezza_testo("+50"), y0 + a + 4, "+50", C_SPENTO);
	// a destra: chorus. Le due letture del ritardo nel tempo (2 s): sinistra chiara, destra scura (in I+II
	// vanno insieme: si vede una riga sola)
	int xd = r.x + r.l / 2 + 6, ld = r.l / 2 - 14, md = y0 + a / 2;
	display_rettangolo(d, r.x + r.l / 2, r.y + 4, 1, r.a - 8, C_BORDO);
	static const char* modi[NUM_MODI_CHORUS] = { "CHORUS: OFF", "CHORUS: I", "CHORUS: II", "CHORUS: I+II" };
	int m = s.chorus >= 0 && s.chorus < NUM_MODI_CHORUS ? s.chorus : 0;
	display_testo(d, xd, r.y + 5, modi[m], chiaro);
	display_rettangolo(d, xd, md, ld, 1, C_GRIGLIA);
	if (m == CHORUS_SPENTO) return;
	const ModoChorusValori& v = CHORUS_VALORI[m];
	int ampiezza = (int)((int64_t)v.profondita * (a / 2) / chorus_ms(2.0));	// 2 ms = mezzo riquadro
	int ya = md, yb = md;
	for (int x = 0; x < ld; x++) {
		uint32_t fase = (uint32_t)((uint64_t)v.inc * 96000 * x / (uint32_t)ld);	// 2 s = 96 000 campioni
		int32_t sf = (int32_t)fase;
		uint32_t q = sf < 0 ? 0u - (uint32_t)sf : (uint32_t)sf;
		int32_t tri = (int32_t)(q >> 18) - 4096;						// -4096 ... +4096
		int y1 = md - tri * ampiezza / 4096, y2 = v.opposte ? md + tri * ampiezza / 4096 : y1;	// I+II: insieme
		display_linea(d, xd + x - 1, x ? yb : y2, xd + x, y2, C_SPENTO);
		display_linea(d, xd + x - 1, x ? ya : y1, xd + x, y1, chiaro);
		ya = y1; yb = y2;
	}
	display_testo(d, xd, y0 + a + 4, "LEFT", chiaro);
	display_testo(d, xd + ld - display_larghezza_testo("RIGHT"), y0 + a + 4, "RIGHT", C_SPENTO);
}
