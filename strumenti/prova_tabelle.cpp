// prova_tabelle.cpp - controlla le tabelle di firmware/motore/tabelle.h usandole come le usera' il motore
// (solo interi) e confrontando il risultato con la formula esatta (qui, sul PC, si puo' usare il double).
//
//   prova_tabelle          -> tutte le prove devono passare (uscita 0)
//   prova_tabelle N        -> mutazione N (1-12): un guasto inserito apposta, la prova DEVE fallire (uscita 1)
//
// Le tabelle vengono copiate in vettori modificabili: le mutazioni cambiano le copie, mai il file.

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "../firmware/motore/tabelle.h"

static uint32_t t_fase[3072], t_lfo[128], t_atte[128];
static int32_t t_att[128], t_calo[128], t_g48[1089], t_g96[1089], t_sat[257], t_ent[128], t_liv[128];
static int mutazione = 0;
static int errori = 0;

#define CONTROLLA(cond, ...) do { if (!(cond)) { if (errori < 10) { printf("  ERRORE: "); printf(__VA_ARGS__); printf("\n"); } errori++; } } while (0)

static double freq_nota(double n) { return 440.0 * pow(2.0, (n - 69.0) / 12.0); }
// curve di Hera: 5 punti a cursore 0, 1/4, 1/2, 3/4, 1, interpolati linearmente
static double punti(int v, const double (&p)[5])
{
	double x = v / 127.0 * 4;
	int k = x >= 4 ? 3 : (int)x;
	return p[k] + (p[k + 1] - p[k]) * (x - k);
}
static const double ATT[5] = { 0.001, 0.03, 0.24, 0.65, 3.25 }, CALO[5] = { 0.002, 0.096, 0.984, 4.449, 19.783 };
static const double LFO_HZ[5] = { 0.3, 0.85, 3.39, 11.49, 22.22 }, ATTESA[5] = { 0.0, 0.0639, 0.85, 1.2, 2.685 };
static const double ENTRATA[5] = { 0.001, 0.053, 0.188, 0.348, 1.15 };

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
	CONTROLLA(fabs(ENV_PICCO_ATTACCO / 1073741824.0 - 1.632) < 1e-8, "picco dell'attacco %d", ENV_PICCO_ATTACCO);
	for (int v = 0; v < 128; v++) {
		// attacco (Hera): da 0 a 1,0 puntando a 1,632, esattamente nel tempo del cursore
		double atteso = punti(v, ATT) * FREQ_CAMPIONAMENTO;
		long n = 0;
		for (int32_t l = 0; l < ENV_UNO; n++) l = passo_inviluppo(l, ENV_PICCO_ATTACCO, t_att[v]);
		double d = fabs(n - atteso) / atteso;
		if (d > peggiore_a) peggiore_a = d;
		CONTROLLA(fabs(n - atteso) <= 0.01 * atteso + 2, "attacco %d: %ld campioni, attesi %.1f", v, n, atteso);

		// rilascio da 1,0 a 0 (Hera): nel tempo del cursore resta 1/41 del percorso; poi la fine sotto la soglia
		atteso = punti(v, CALO) * FREQ_CAMPIONAMENTO;
		int32_t l = ENV_UNO;
		for (n = 0; l > ENV_UNO / 41; n++) l = passo_inviluppo(l, 0, t_calo[v]);
		d = fabs(n - atteso) / atteso;
		if (d > peggiore_c) peggiore_c = d;
		CONTROLLA(fabs(n - atteso) <= 0.01 * atteso + 2, "calo %d: %ld campioni, attesi %.1f", v, n, atteso);
		long limite = (long)(3 * atteso) + 1000;			// -72 dB arriva a ~2,2 volte il tempo del cursore
		for (; l >= ENV_SOGLIA_FINE && n < limite; n++) l = passo_inviluppo(l, 0, t_calo[v]);
		CONTROLLA(l < ENV_SOGLIA_FINE, "rilascio %d: non finisce (fermo a %d)", v, l);
		if (n > rilascio_max) rilascio_max = n;

		// decadimento verso un sustain a meta': deve arrivarci esattamente
		l = ENV_UNO;
		for (n = 0; n < (long)(40 * atteso) + 200000 && l != ENV_UNO / 2; n++)
			l = passo_inviluppo(l, ENV_UNO / 2, t_calo[v]);
		CONTROLLA(l == ENV_UNO / 2, "decadimento %d: fermo a %d invece di %d", v, l, ENV_UNO / 2);
	}
	printf("inviluppo (Hera): scarto massimo attacco %.3f%%, calo %.3f%%; rilascio piu' lungo %.2f s\n",
		   peggiore_a * 100, peggiore_c * 100, rilascio_max / (double)FREQ_CAMPIONAMENTO);
}

static void prova_lfo()
{
	double peggiore = 0;
	for (int v = 0; v < 128; v++) {
		double f = t_lfo[v] * (double)FREQ_CAMPIONAMENTO / 4294967296.0;
		double d = fabs(f / punti(v, LFO_HZ) - 1);
		if (d > peggiore) peggiore = d;
		CONTROLLA(d < 0.001, "lfo %d: %.5f Hz invece di %.5f", v, f, punti(v, LFO_HZ));
		CONTROLLA(v == 0 || t_lfo[v] > t_lfo[v - 1], "lfo %d: non crescente", v);
		// attesa: campioni a 0
		double atteso = punti(v, ATTESA) * FREQ_CAMPIONAMENTO;
		CONTROLLA(fabs(t_atte[v] - atteso) <= 0.5, "attesa %d: %u campioni, attesi %.1f", v, t_atte[v], atteso);
		// entrata a blocchi di LFO_BLOCCO: da 0 a 1,0 puntando a 1,03 nel tempo del cursore
		atteso = punti(v, ENTRATA) * FREQ_CAMPIONAMENTO / LFO_BLOCCO;
		long b = 0;
		for (int32_t a = 0; a < (1 << 30) && b < 100000; b++) a += (int32_t)(((int64_t)((int32_t)(1.03 * (1 << 30)) - a) * t_ent[v]) >> 31);
		CONTROLLA(fabs(b - atteso) <= 0.01 * atteso + 1, "entrata %d: %ld blocchi, attesi %.1f", v, b, atteso);
		// livello del VCA: 0,1 * 10^(v/127) in Q15
		double g = 0.1 * pow(10.0, v / 127.0) * 32768;
		CONTROLLA(fabs(t_liv[v] - g) <= 0.5, "livello %d: %d invece di %.2f", v, t_liv[v], g);
	}
	// uscita: da 1,0 a 0 in 0,1 s (verso -0,025)
	long b = 0;
	for (int32_t a = 1 << 30; a > 0 && b < 100000; b++) a += (int32_t)(((int64_t)(-(int32_t)(0.025 * (1 << 30)) - a) * LFO_USCITA_K) >> 31);
	CONTROLLA(fabs(b - 0.1 * FREQ_CAMPIONAMENTO / LFO_BLOCCO) <= 1, "uscita dell'LFO: %ld blocchi invece di %.0f", b, 0.1 * FREQ_CAMPIONAMENTO / LFO_BLOCCO);
	CONTROLLA(TAGLIO_ZERO == (int)lround((69 + 12 * log2(7.8 / 440)) * 256), "TAGLIO_ZERO %d", TAGLIO_ZERO);
	printf("lfo (Hera): scarto massimo velocita' %.4f%%; attesa, entrata, uscita, livello, taglio controllati\n", peggiore * 100);
}

static void prova_filtro(const int32_t* t, double ff, const char* nome)
{
	double peggiore = 0;
	for (int j = 0; j <= 136 * 8; j++) {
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
	memcpy(t_calo, env_calo, sizeof t_calo);      memcpy(t_lfo, lfo_fase, sizeof t_lfo);
	memcpy(t_atte, lfo_attesa, sizeof t_atte);    memcpy(t_g48, filtro_g48, sizeof t_g48);
	memcpy(t_g96, filtro_g96, sizeof t_g96);      memcpy(t_sat, satura, sizeof t_sat);
	memcpy(t_ent, lfo_entrata, sizeof t_ent);     memcpy(t_liv, livello_guadagno, sizeof t_liv);
	static_assert(sizeof t_fase == sizeof fase_ottava && sizeof t_g48 == sizeof filtro_g48 &&
				  sizeof t_sat == sizeof satura, "dimensioni delle tabelle cambiate");

	switch (mutazione) {										// guasti inseriti apposta
	case 1:  t_fase[1000] = (uint32_t)(t_fase[1000] * 1.001); break;	// una nota stonata di 1,7 cent
	case 2:  break;														// (in incremento())
	case 3:  t_att[64] = (int32_t)(t_att[64] * 1.05); break;			// attacco piu' corto del 5%
	case 4:  t_calo[100] = (int32_t)(t_calo[100] * 0.97); break;		// rilascio piu' lungo del 3%
	case 5:  t_lfo[10] = (uint32_t)(t_lfo[10] * 1.01); break;			// LFO veloce dell'1%
	case 6:  t_ent[50] = (int32_t)(t_ent[50] * 1.03); break;			// entrata dell'LFO corta del 3%
	case 7:  { int32_t x = t_g48[500]; t_g48[500] = t_g48[501]; t_g48[501] = x; } break;	// due valori scambiati
	case 8:  t_g96[800] = t_g48[800]; break;							// formula a 48 kHz nella tabella a 96
	case 9:  t_sat[100] += 2; break;									// arrotondamento sbagliato
	case 10: t_calo[0] = t_att[0]; break;								// coefficiente d'attacco nel rilascio
	case 11: t_liv[36] += 2; break;										// livello del VCA sbagliato
	case 12: t_atte[64] += 100; break;									// attesa dell'LFO di 2 ms in piu'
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
