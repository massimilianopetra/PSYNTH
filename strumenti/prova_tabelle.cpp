// prova_tabelle.cpp - controlla le tabelle di firmware/motore/tabelle.h usandole come le usera' il motore
// (solo interi) e confrontando il risultato con la formula esatta (qui, sul PC, si puo' usare il double).
//
//   prova_tabelle          -> tutte le prove devono passare (uscita 0)
//   prova_tabelle N        -> mutazione N (1-32): un guasto inserito apposta, la prova DEVE fallire (uscita 1)
//
// Le tabelle vengono copiate in vettori modificabili: le mutazioni cambiano le copie, mai il file.

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "../firmware/motore/tabelle.h"

static uint32_t t_fase[3072], t_lfo[128];
static int32_t t_att[128], t_calo[128], t_sost[128], t_g48[1105], t_g96[1105], t_inv[128], t_ris[128], t_sat[257], t_liv[128];
static uint32_t t_att_lfo[128];
static int32_t t_sal[128];					// lfo_attesa, lfo_salita
static int32_t t_vib[128], t_lf[128], t_sub[128], t_rum[128];
static uint32_t t_pwm[128];
static int32_t t_tf[128], t_sf[128];					// taglio_freq, env_sostegno_filtro
static int mutazione = 0;
static int errori = 0;

#define CONTROLLA(cond, ...) do { if (!(cond)) { if (errori < 10) { printf("  ERRORE: "); printf(__VA_ARGS__); printf("\n"); } errori++; } } while (0)

static double freq_nota(double n) { return 440.0 * pow(2.0, (n - 69.0) / 12.0); }
// LFO misurato sul Juno-60 vero (18/12/2026), riscritto qui in double, indipendente dal generatore:
// punti (tacca, valore) e linea retta (o scala logaritmica) fra un punto e l'altro
static double fra_punti(double t, const double* tacche, const double* p, int n, bool logaritmico)
{
	int k = 0;
	while (k < n - 2 && t > tacche[k + 1]) k++;
	double f = (t - tacche[k]) / (tacche[k + 1] - tacche[k]);
	if (logaritmico) return exp(log(p[k]) + f * (log(p[k + 1]) - log(p[k])));
	return p[k] + f * (p[k + 1] - p[k]);
}
static const double TACCHE5[5] = { 0, 2.5, 5, 7.5, 10 };
static const double LFO_TACCHE[5] = { 0, 2.3, 5, 7.5, 10 }, LFO_HZ[5] = { 0.3, 0.943, 3.42, 11.67, 22.07 };
static const double MUTO[5] = { 0, 0.04, 0.41, 1.00, 2.52 }, SALITA[5] = { 0, 0.05, 0.20, 0.62, 1.40 };
static const double VIBRATO[5] = { 0, 0.27, 0.93, 1.17, 2.21 }, LFO_FILTRO[5] = { 0, 4.2, 15.5, 31.0, 39.6 };
static double retta5(int v, const double* p) { return fra_punti(v * 10 / 127.0, TACCHE5, p, 5, false); }
// inviluppo tarato sul Juno-60 vero (18/12/2026): costanti di tempo alle tacche 0 / 2,5 / 5 / 7,5 / 10, in log
static const double ATT_TAU[5] = { 0.001191, 0.04180, 0.25375, 0.77400, 3.89887 };
static const double CALO_TAU[5] = { 0.00095, 0.02707, 0.28171, 1.09696, 4.94264 };
static const double PICCO = 1.76, FONDO = -0.01;
static double cinque(int v, const double (&p)[5])
{
	double x = v / 127.0 * 4;
	int k = x >= 4 ? 3 : (int)x;
	return exp(log(p[k]) + (x - k) * (log(p[k + 1]) - log(p[k])));
}
// misure del Juno-60 vero (strumenti/misura_juno, 18/12/2026): larghezza dell'impulso alle tacche 0/2,5/5/7,5/10
static const double PWM[5] = { 0.5, 0.4495, 0.3065, 0.1740, 0.0540 };
static double lfo_hz(int v) { return fra_punti(v * 10 / 127.0, LFO_TACCHE, LFO_HZ, 5, true); }

// --------------------------------------------------------------- come le usera' il motore (solo interi)
static uint32_t incremento(int32_t p)
{
	int ottava = p / 3072;
	int spost = 10 - ottava;
	if (mutazione == 2 && ottava == 5) spost++;			// guasto: ottava sbagliata
	return t_fase[p % 3072] >> spost;
}

static int32_t passo_inviluppo(int32_t livello, int32_t bersaglio, int32_t k)
{
	return livello + (int32_t)(((int64_t)(bersaglio - livello) * k) >> 31);
}

// --------------------------------------------------------------- prove
static void prova_altezza()
{
	double peggiore = 0;
	uint32_t prec = 0;
	for (int32_t p = 0; p <= PASSO_MAX; p++) {
		uint32_t inc = incremento(p);
		double f = inc * (double)FREQ_CAMPIONAMENTO / 4294967296.0;
		double cent = 1200.0 * log2(f / freq_nota(p / 256.0));
		if (fabs(cent) > peggiore) peggiore = fabs(cent);
		CONTROLLA(fabs(cent) < 0.01, "altezza p=%d: errore %.4f cent", p, cent);
		CONTROLLA(p == 0 || inc > prec, "altezza p=%d: incremento non crescente", p);
		prec = inc;
	}
	double la = incremento(69 * 256) * (double)FREQ_CAMPIONAMENTO / 4294967296.0;
	CONTROLLA(fabs(la - 440.0) < 0.001, "La = %.5f Hz", la);
	printf("altezza: %d passi, errore massimo %.5f cent, La = %.5f Hz\n", PASSO_MAX + 1, peggiore, la);
}

static void prova_inviluppo()
{
	double peggiore_a = 0, peggiore_c = 0;
	long rilascio_max = 0;
	CONTROLLA(fabs(ENV_PICCO_ATTACCO / 1073741824.0 - PICCO) < 1e-8, "picco dell'attacco %d", ENV_PICCO_ATTACCO);
	CONTROLLA(fabs(ENV_FONDO_RILASCIO / 1073741824.0 - FONDO) < 1e-8, "fondo del rilascio %d", ENV_FONDO_RILASCIO);
	CONTROLLA(fabs(ENV_SOGLIA_FINE / 1073741824.0 - 1e-5) < 1e-9, "fine del rilascio %d", ENV_SOGLIA_FINE);
	for (int v = 0; v < 128; v++) {
		// attacco: da 0 a 1,0 puntando a PICCO con tau dalla tabella: tempo = tau ln(PICCO / (PICCO - 1))
		double atteso = cinque(v, ATT_TAU) * log(PICCO / (PICCO - 1)) * FREQ_CAMPIONAMENTO;
		long n = 0;
		for (int32_t l = 0; l < ENV_UNO; n++) l = passo_inviluppo(l, ENV_PICCO_ATTACCO, t_att[v]);
		double d = fabs(n - atteso) / atteso;
		if (d > peggiore_a) peggiore_a = d;
		CONTROLLA(fabs(n - atteso) <= 0.01 * atteso + 2, "attacco %d: %ld campioni, attesi %.1f", v, n, atteso);

		// rilascio da 1,0 verso FONDO: misura fino a meta' percorso, tau ln 2
		atteso = cinque(v, CALO_TAU) * log(2.0) * FREQ_CAMPIONAMENTO;
		int32_t l = ENV_UNO;
		const int32_t META = (ENV_UNO + ENV_FONDO_RILASCIO) / 2;
		for (n = 0; l > META; n++) l = passo_inviluppo(l, ENV_FONDO_RILASCIO, t_calo[v]);
		d = fabs(n - atteso) / atteso;
		if (d > peggiore_c) peggiore_c = d;
		CONTROLLA(fabs(n - atteso) <= 0.01 * atteso + 2, "calo %d: %ld campioni, attesi %.1f", v, n, atteso);
		long limite = (long)(8 * atteso) + 1000;	// fino a 1e-5 verso -0,01: tau ln(1,01 / 0,01) = 6,7 volte tau ln 2
		for (; l >= ENV_SOGLIA_FINE && n < limite; n++) l = passo_inviluppo(l, ENV_FONDO_RILASCIO, t_calo[v]);
		CONTROLLA(l < ENV_SOGLIA_FINE, "rilascio %d: non finisce (fermo a %d)", v, l);
		if (n > rilascio_max) rilascio_max = n;
	}
	// sostegno: (S / 127) ^ 1,2 in Q30, S = 0 = fondo del rilascio; a S = 64 (tacca 5) circa -7,2 dB come il Juno
	CONTROLLA(t_sost[0] == ENV_FONDO_RILASCIO, "sostegno 0: %d invece del fondo del rilascio", t_sost[0]);
	for (int v = 1; v < 128; v++) {
		double atteso = pow(v / 127.0, 1.2) * 1073741824.0;
		CONTROLLA(fabs(t_sost[v] - atteso) <= 0.5, "sostegno %d: %d invece di %.1f", v, t_sost[v], atteso);
	}
	double db5 = 20 * log10(t_sost[64] / 1073741824.0);
	CONTROLLA(fabs(db5 + 7.2) < 0.15, "sostegno a meta' corsa: %.2f dB invece di -7,2", db5);
	printf("inviluppo (Juno-60 misurato): scarto massimo attacco %.3f%%, calo %.3f%%; rilascio piu' lungo %.2f s\n",
		   peggiore_a * 100, peggiore_c * 100, rilascio_max / (double)FREQ_CAMPIONAMENTO);
}

static void prova_lfo()
{
	double peggiore = 0;
	CONTROLLA(t_att_lfo[0] == 0 && t_sal[0] == 1 << 30, "ritardo 0: l'LFO deve entrare subito (%u, %d)", t_att_lfo[0], t_sal[0]);
	for (int v = 0; v < 128; v++) {
		double f = t_lfo[v] * (double)FREQ_CAMPIONAMENTO / 4294967296.0;
		double d = fabs(f / lfo_hz(v) - 1);
		if (d > peggiore) peggiore = d;
		CONTROLLA(d < 0.001, "lfo %d: %.5f Hz invece di %.5f", v, f, lfo_hz(v));
		CONTROLLA(v == 0 || t_lfo[v] > t_lfo[v - 1], "lfo %d: non crescente", v);
		// ritardo: muto per MUTO s, poi in linea retta fino al pieno in SALITA s (come lo usa lfo.h, a blocchi):
		// primo blocco non muto e blocco del pieno entro un blocco dal tempo misurato
		{
			const double blocco = (double)LFO_BLOCCO / FREQ_CAMPIONAMENTO;
			long b = 0, primo = -1;
			uint32_t attesa = t_att_lfo[v];
			int32_t a = 0;
			for (; a < (1 << 30) && b < 1000000; b++) {
				if (attesa) { attesa--; continue; }
				if (primo < 0) primo = b;
				a = a < (1 << 30) - t_sal[v] ? a + t_sal[v] : 1 << 30;
			}
			double muto = retta5(v, MUTO), pieno = muto + retta5(v, SALITA);
			CONTROLLA(fabs(primo * blocco - muto) <= blocco, "ritardo %d: muto %.4f s invece di %.4f", v, primo * blocco, muto);
			CONTROLLA(fabs(b * blocco - pieno) <= 1.5 * blocco, "ritardo %d: pieno a %.4f s invece di %.4f", v, b * blocco, pieno);
			CONTROLLA(v == 0 || (t_att_lfo[v] >= t_att_lfo[v - 1] && t_sal[v] <= t_sal[v - 1]), "ritardo %d: non cresce con il cursore", v);
		}
		// livello del VCA: 0,1 * 10^(v/127) in Q15
		double g = 0.1 * pow(10.0, v / 127.0) * 32768;
		CONTROLLA(fabs(t_liv[v] - g) <= 0.5, "livello %d: %d invece di %.2f", v, t_liv[v], g);
		// profondita' misurate (1/256 di semitono): vibrato e VCF LFO in linea retta fra le tacche 0/2,5/5/7,5/10
		CONTROLLA(fabs(t_vib[v] - retta5(v, VIBRATO) * 256) <= 0.5, "vibrato %d: %d invece di %.1f", v, t_vib[v], retta5(v, VIBRATO) * 256);
		CONTROLLA(fabs(t_lf[v] - retta5(v, LFO_FILTRO) * 256) <= 0.5, "lfo -> taglio %d: %d invece di %.1f", v, t_lf[v], retta5(v, LFO_FILTRO) * 256);
		// sub (in 1/128): parabola per 0, tacca 5 = 0,433, tacca 10 = 0,950 (controllati i due punti misurati)
		double x = v / 127.0, sub = 0.950 * x * ((4 * 0.433 / 0.950 - 1) + (2 - 4 * 0.433 / 0.950) * x) * 128;
		CONTROLLA(fabs(t_sub[v] - sub) <= 0.5, "sub %d: %d invece di %.2f", v, t_sub[v], sub);
		// rumore (in 1/128): forma con il ginocchio all'11%, normalizzata, per il massimo che da' 0,4064 efficace
		// dopo i due passa-basso (potenza del rumore uniforme +-1 = 1/3 per la somma dei quadrati della risposta)
		auto forma = [](double s) { double d = s - 0.112; return (sqrt(d * d + 0.0227 * 0.0227) + d) / 2; };
		static double massimo = 0;
		if (massimo == 0) {
			double k = RUMORE_K / 65536.0, a = 0, b = 0, somma = 0;
			for (int n = 0; n < 20000; n++) { a += ((n == 0) - a) * k; b += (a - b) * k; somma += b * b; }
			massimo = 0.4064 / sqrt(somma / 3);
		}
		double rum = v ? forma(x) / forma(1.0) * massimo * 128 : 0;
		CONTROLLA(fabs(t_rum[v] - rum) <= 0.5, "rumore %d: %d invece di %.2f", v, t_rum[v], rum);
		// PWM: larghezza = 50% - riduzione, in linea retta fra le 5 tacche misurate
		double xp = x * 4; int kp = xp >= 4 ? 3 : (int)xp;
		double larg = PWM[kp] + (xp - kp) * (PWM[kp + 1] - PWM[kp]);
		CONTROLLA(fabs((0.5 - larg) * 4294967296.0 - t_pwm[v]) <= 0.5, "pwm %d: larghezza %.5f invece di %.5f", v, 0.5 - t_pwm[v] / 4294967296.0, larg);
		CONTROLLA(v == 0 || t_pwm[v] > t_pwm[v - 1], "pwm %d: non crescente", v);
	}
	// cursore FREQ (18/12/2026): forma C (A 2^(k t) + B) per i tre punti misurati sul Juno di pendragon
	// (tacca 0 / 2,5 / 5 = 12 / 63,1 / 1290,4 Hz), spostata da C perche' la tacca 3 dia 248 Hz (taratura Roland)
	double fA, fB, fK, fC;
	{
		double u = (1290.4 - 12.0) / (63.1 - 12.0) - 1.0;
		fA = (63.1 - 12.0) / (u - 1.0); fB = 12.0 - fA; fK = log2(u) / 2.5;
		fC = 248.0 / (fA * pow(2.0, 3 * fK) + fB);
		CONTROLLA(fabs(fA + fB - 12.0) < 1e-9 && fabs(fA * pow(2.0, 2.5 * fK) + fB - 63.1) < 1e-9 && fabs(fA * pow(2.0, 5 * fK) + fB - 1290.4) < 1e-6,
				  "FREQ: la forma non passa per i tre punti misurati");
		for (int v = 0; v < 128; v++) {
			double hz = fC * (fA * pow(2.0, fK * v * 10 / 127.0) + fB);
			double atteso = (69 + 12 * log2(hz / 440.0)) * 256;
			CONTROLLA(fabs(t_tf[v] - atteso) <= 0.5, "FREQ %d: %d invece di %.1f", v, t_tf[v], atteso);
		}
	}
	// RES del Juno-60 misurato: k alle tacche 0 / 2,5 / 5 / 7,5 / 10, in linea retta fra i punti
	{
		const double RIS[5] = { 0.0, 0.385, 1.8, 5.16, 7.0 };
		for (int v = 0; v < 128; v++) {
			double xr = v / 127.0 * 4; int kr = xr >= 4 ? 3 : (int)xr;
			double atteso = (RIS[kr] + (xr - kr) * (RIS[kr + 1] - RIS[kr])) * (1 << 28);
			CONTROLLA(fabs(t_ris[v] - atteso) <= 0.5, "RES %d: k %.5f invece di %.5f", v, t_ris[v] / 268435456.0, atteso / 268435456.0);
		}
	}
	// VCF ENV (18/12/2026): a inviluppo pieno ENV 10 porta il taglio da FREQ 0 a ~30 kHz (Service Notes, suono di
	// prova 93); nel sostegno S = 5 (curva del filtro, s5 del pieno) sale di 2,957 ottave a 64 e 6,551 a 127
	const double pieno = log2(30000.0 / (fC * (fA + fB))), s5 = 6.551 / pieno, ps = log(s5) / log(64 / 127.0);
	CONTROLLA(fabs(t_inv[127] / 3072.0 - pieno) < 0.001, "VCF ENV pieno: %.4f ottave invece di %.4f", t_inv[127] / 3072.0, pieno);
	CONTROLLA(fabs(t_inv[64] * s5 / 3072 - 2.957) < 0.001 && fabs(t_inv[127] * s5 / 3072 - 6.551) < 0.001,
			  "VCF ENV nel sostegno: %.4f e %.4f ottave invece di 2,957 e 6,551", t_inv[64] * s5 / 3072, t_inv[127] * s5 / 3072);
	CONTROLLA(t_sf[0] == t_sost[0], "sostegno del filtro a S = 0: %d invece di %d (come il volume, -0,01)", t_sf[0], t_sost[0]);
	for (int v = 1; v < 128; v++) {
		double atteso = pow(v / 127.0, ps) * 1073741824.0;
		CONTROLLA(fabs(t_sf[v] - atteso) <= 0.5, "sostegno del filtro %d: %d invece di %.1f", v, t_sf[v], atteso);
	}
	{
		const double e10 = pieno, p = log(6.551 / 2.957) / log(127 / 64.0);
		for (int v = 0; v < 128; v++) {
			double atteso = e10 * pow(v / 127.0, p) * 3072;
			CONTROLLA(fabs(t_inv[v] - atteso) <= 0.5, "VCF ENV %d: %d invece di %.1f", v, t_inv[v], atteso);
		}
	}
	CONTROLLA(INV_FILTRO_MAX_INVERSO == (int)lround(7.766 / log(2.0) * 12 * 256), "INV_FILTRO_MAX_INVERSO %d", INV_FILTRO_MAX_INVERSO);
	const double HPF[4] = { 0, 276, 600, 1256 };	// misurati sul nostro motore = 252 / 554 / 1171 del Juno-60
	for (int k = 1; k < 4; k++)
		CONTROLLA(PASSA_ALTO_PASSO[k] == (int)lround((69 + 12 * log2(HPF[k] / 440)) * 256), "passa-alto %d: %d", k, PASSA_ALTO_PASSO[k]);
	CONTROLLA(PASSA_ALTO_PASSO[0] == 0, "passa-alto 0 deve essere piatto");
	CONTROLLA(fabs(t_sub[64] / 128.0 / 0.950 - 0.4558) < 0.01 && t_sub[127] == 122, "sub ai punti misurati: %d %d", t_sub[64], t_sub[127]);
	CONTROLLA(t_pwm[0] == 0 && fabs(0.5 - t_pwm[127] / 4294967296.0 - 0.054) < 1e-6, "pwm agli estremi");
	CONTROLLA(RUMORE_K == (int)lround((1 - exp(-2 * 3.14159265358979323846 * 6450.0 / FREQ_CAMPIONAMENTO)) * 65536), "RUMORE_K %d", RUMORE_K);
	printf("lfo e cursori (Juno-60 misurato): scarto massimo velocita' %.4f%%; ritardo, livello, vibrato, sub, rumore, PWM, filtro controllati\n", peggiore * 100);
}

static void prova_filtro(const int32_t* t, double ff, const char* nome)
{
	double peggiore = 0;
	for (int j = 0; j <= 138 * 8; j++) {
		double G = t[j] / 2147483648.0;
		double fc = ff / 3.14159265358979323846 * atan(G / (1 - G));
		double cent = 1200.0 * log2(fc / freq_nota(j / 8.0));
		if (fabs(cent) > peggiore) peggiore = fabs(cent);
		CONTROLLA(fabs(cent) < 0.05, "%s[%d]: errore %.4f cent", nome, j, cent);
		CONTROLLA(j == 0 || t[j] > t[j - 1], "%s[%d]: non crescente", nome, j);
	}
	printf("%s: errore massimo del taglio %.5f cent\n", nome, peggiore);
}

static void prova_satura()
{
	double peggiore = 0;
	for (int i = 0; i <= 256; i++) {
		double d = fabs(t_sat[i] / 1073741824.0 - tanh(i / 64.0));
		if (d > peggiore) peggiore = d;
		CONTROLLA(d < 1e-9, "satura[%d]: scarto %g", i, d);
		CONTROLLA(i == 0 || t_sat[i] > t_sat[i - 1], "satura[%d]: non crescente", i);
	}
	printf("satura: scarto massimo %.2g\n", peggiore);
}

int main(int argc, char** argv)
{
	if (argc > 1) mutazione = atoi(argv[1]);
	memcpy(t_fase, fase_ottava, sizeof t_fase);   memcpy(t_att, env_attacco, sizeof t_att);
	memcpy(t_calo, env_calo, sizeof t_calo);      memcpy(t_sost, env_sostegno, sizeof t_sost);  memcpy(t_inv, inv_filtro_prof, sizeof t_inv);  memcpy(t_ris, risonanza_k, sizeof t_ris);      memcpy(t_lfo, lfo_fase, sizeof t_lfo);
	memcpy(t_g48, filtro_g48, sizeof t_g48);
	memcpy(t_vib, vibrato_prof, sizeof t_vib);
	memcpy(t_lf, lfo_filtro_prof, sizeof t_lf);    memcpy(t_sub, sub_livello, sizeof t_sub);
	memcpy(t_rum, rumore_livello, sizeof t_rum);    memcpy(t_pwm, pwm_riduzione, sizeof t_pwm);
	memcpy(t_g96, filtro_g96, sizeof t_g96);      memcpy(t_sat, satura, sizeof t_sat);
	memcpy(t_att_lfo, lfo_attesa, sizeof t_att_lfo); memcpy(t_sal, lfo_salita, sizeof t_sal); memcpy(t_liv, livello_guadagno, sizeof t_liv);
	memcpy(t_tf, taglio_freq, sizeof t_tf);       memcpy(t_sf, env_sostegno_filtro, sizeof t_sf);
	static_assert(sizeof t_fase == sizeof fase_ottava && sizeof t_g48 == sizeof filtro_g48 &&
				  sizeof t_sat == sizeof satura && sizeof t_sub == sizeof sub_livello, "dimensioni delle tabelle cambiate");

	switch (mutazione) {										// guasti inseriti apposta
	case 1:  t_fase[1000] = (uint32_t)(t_fase[1000] * 1.001); break;	// una nota stonata di 1,7 cent
	case 2:  break;														// (in incremento())
	case 3:  t_att[64] = (int32_t)(t_att[64] * 1.05); break;			// attacco piu' corto del 5%
	case 4:  t_calo[100] = (int32_t)(t_calo[100] * 0.97); break;		// rilascio piu' lungo del 3%
	case 5:  t_lfo[10] = (uint32_t)(t_lfo[10] * 1.01); break;			// LFO veloce dell'1%
	case 6:  t_att_lfo[50] += 2; break;									// LFO muto 2 blocchi in piu'
	case 30: t_sal[90] = (int32_t)(t_sal[90] * 1.03); break;			// salita del ritardo corta del 3%
	case 31: t_lfo[64] = (uint32_t)(t_lfo[64] * 0.6); break;			// velocita' vecchia (circuito KR-106)
	case 32: t_att_lfo[100] = 0; break;									// ritardo vecchio: niente silenzio
	case 7:  { int32_t x = t_g48[500]; t_g48[500] = t_g48[501]; t_g48[501] = x; } break;	// due valori scambiati
	case 8:  t_g96[800] = t_g48[800]; break;							// formula a 48 kHz nella tabella a 96
	case 9:  t_sat[100] += 2; break;									// arrotondamento sbagliato
	case 10: t_calo[0] = t_att[0]; break;								// coefficiente d'attacco nel rilascio
	case 11: t_liv[36] += 2; break;										// livello del VCA sbagliato
	case 12: t_att[127] = t_att[126]; break;							// attacco piu' lungo sbagliato
	case 13: t_vib[90] += 3; break;										// vibrato un po' piu' profondo
	case 14: t_lf[40] = (int32_t)lround(36 * pow(40 / 127.0, 1.2) * 256); break;	// VCF LFO vecchio (36 s^1,2)
	case 15: t_sub[70] += 2; break;										// sub sbagliato
	case 16: t_rum[60] += 2; break;										// rumore sbagliato
	case 17: t_pwm[40] += 50000000; break;								// larghezza dell'impulso sbagliata dell'1%
	case 18: t_sub[127] = 152; break;									// sub massimo vecchio (KR-106)
	case 19: t_sost[64] = (int32_t)(64 * 1073741824LL / 127); break;	// sostegno lineare vecchio
	case 20: t_sost[0] = 0; break;										// S = 0 fermo a 0 invece di puntare sotto
	case 21: t_inv[90] += 2; break;										// VCF ENV sbagliato di 2/256 di semitono
	case 22: t_inv[127] = 10 * 3072; break;								// VCF ENV vecchio: 10 ottave
	case 23: t_g48[138 * 8] = t_g48[136 * 8]; break;					// tabella del filtro ferma a 21 kHz
	case 24: t_ris[32] = (int32_t)(4.4 * 32 / 127 * (1 << 28)); break;	// RES lineare vecchio alla tacca 2,5
	case 25: t_ris[100] += 1 << 20; break;								// k sbagliato di 0,004
	case 26: t_tf[0] -= 2 * 12 * 256; break;							// FREQ 0 della retta (2 ottave sotto)
	case 27: t_tf[60] += 2; break;										// FREQ sbagliato di 2/256 di semitono
	case 28: t_sf[64] = t_sost[64]; break;								// il filtro con la curva del volume
	case 29: t_sf[0] = 0; break;										// S = 0 del filtro fermo a 0
	}

	prova_altezza();
	prova_inviluppo();
	prova_lfo();
	prova_filtro(t_g48, 48000.0, "filtro_g48");
	prova_filtro(t_g96, 96000.0, "filtro_g96");
	prova_satura();

	if (errori) { printf("FALLITA: %d errori (mutazione %d)\n", errori, mutazione); return 1; }
	printf("TUTTO BENE (mutazione %d)\n", mutazione);
	return 0;
}
