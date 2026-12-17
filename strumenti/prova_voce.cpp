// prova_voce.cpp - prove di filtro, inviluppo, LFO e voce completa; con "wav" scrive i suoni tecnici.
//
//   prova_voce          -> tutte le prove (uscita 0 = bene); con copie mutate dei file del motore deve
//                          fallire (vedi prova_voce.sh)
//   prova_voce wav      -> scrive in strumenti/wav/ i suoni di prova del filtro

#include <cmath>
#include <complex>
#include <cstdio>
#include <cstring>
#include <vector>
#include "voce.h"
#include "wav.h"

static const double PI = 3.14159265358979323846;
static const double FS = FREQ_CAMPIONAMENTO;
static int errori = 0;
#define CONTROLLA(cond, ...) do { if (!(cond)) { if (errori < 8) { printf("  ERRORE: "); printf(__VA_ARGS__); printf("\n"); } errori++; } } while (0)

static double freq_passo(int32_t p) { return 440.0 * pow(2.0, (p / 256.0 - 69) / 12.0); }

// ampiezza (Goertzel) della componente a f Hz intera su n campioni (n = FS: riga esatta)
static double ampiezza(const std::vector<double>& x, double f)
{
	std::complex<double> acc(0);
	for (size_t i = 0; i < x.size(); i++) acc += x[i] * std::polar(1.0, -2 * PI * f * i / FS);
	return 2 * std::abs(acc) / x.size();
}

// ---------------------------------------------------------------- filtro: risposta lineare contro la formula
// TPT a un polo: H1(z) = g (1 + z^-1) / ((1 + g) + (g - 1) z^-1); scala a 4 poli: H = H1^4 / (1 + k H1^4)
static double risposta_db(double G, double k, double f, bool alto)
{
	double g = G / (1 - G);
	std::complex<double> z1 = std::polar(1.0, -2 * PI * f / FS);
	std::complex<double> h1 = g * (1.0 + z1) / ((1 + g) + (g - 1) * z1);
	std::complex<double> h = alto ? 1.0 - h1 : h1 * h1 * h1 * h1 / (1.0 + k * h1 * h1 * h1 * h1);
	return 20 * log10(std::abs(h));
}

static void prova_risposta()
{
	const double A = 0.001;							// segnale piccolo: la saturazione e' lineare
	double peggiore = 0;
	int misure = 0;
	const int note[5] = { 36, 60, 84, 108, 124 };
	const double kk[3] = { 0.0, 2.0, 3.8 };
	const double rapporti[6] = { 0.25, 0.5, 0.9, 1.0, 2.0, 4.0 };
	for (int nn = 0; nn < 5; nn++)
		for (int kq = 0; kq < 4; kq++)				// kq = 3: passa-alto
			for (int r = 0; r < 6; r++) {
				int32_t passo = note[nn] * 256 + 77;	// +77: si prova anche l'interpolazione della tabella
				double fc = freq_passo(passo);
				double f = floor(fc * rapporti[r] + 0.5);
				if (f < 5 || f > 23000) continue;
				bool alto = kq == 3;
				PassaBasso pb; PassaAlto pa;
				int32_t k = alto ? 0 : (int32_t)(kk[kq] * (1 << 28));
				filtro_imposta(pb, passo, k);
				passa_alto_imposta(pa, passo);
				std::vector<double> y((size_t)FS);
				int assestamento = (int)(2 * FS);
				for (int i = 0; i < assestamento + (int)FS; i++) {
					int32_t x = (int32_t)floor(A * sin(2 * PI * f * i / FS) * (1 << 28) + 0.5);
					int32_t u = alto ? passa_alto_campione(pa, x) : filtro_campione(pb, x);
					if (i >= assestamento) y[i - assestamento] = u / (double)(1 << 28);
				}
				double misurato = 20 * log10(ampiezza(y, f) / A);
				double atteso = risposta_db(filtro_g(passo) / 2147483648.0, alto ? 0 : k / (double)(1 << 28), f, alto);
				if (atteso < -70) continue;				// troppo in basso: conta il rumore di calcolo
				double d = fabs(misurato - atteso);
				if (d > peggiore) peggiore = d;
				misure++;
				CONTROLLA(d < 0.05, "%s nota %d k %.1f f %.0f Hz: %.3f dB invece di %.3f",
						  alto ? "passa-alto" : "passa-basso", note[nn], alto ? 0 : kk[kq], f, misurato, atteso);
			}
	printf("risposta dei filtri: %d misure, scarto massimo dalla formula %.4f dB\n", misure, peggiore);
}

// ---------------------------------------------------------------- filtro: taglio contro la formula esatta
// G dalla tabella interpolata, per ogni altezza, contro g = tan(pi fc / FS) calcolato qui
static void prova_taglio()
{
	double peggiore = 0;
	for (int32_t p = 0; p < FILTRO_PASSO_MAX; p++) {
		double G = filtro_g(p) / 2147483648.0;
		double fc = FS / PI * atan(G / (1 - G));
		double cent = 1200 * log2(fc / freq_passo(p));
		if (fabs(cent) > peggiore) peggiore = fabs(cent);
		CONTROLLA(fabs(cent) < 0.05, "taglio p=%d: %.3f cent", p, cent);
	}
	printf("taglio interpolato: %d altezze, errore massimo %.4f cent\n", FILTRO_PASSO_MAX, peggiore);
}

// ---------------------------------------------------------------- filtro: modello di riferimento in double
// Lo stesso algoritmo (anello risolto senza ritardo, saturazione 2 tanh(u/2)) in virgola mobile, con la
// tanh vera: il codice a interi deve seguirlo anche con segnali fortissimi e risonanza al massimo.
struct Riferimento { double s[4] = { 0, 0, 0, 0 }; };

static double rif_campione(Riferimento& r, double G, double k, double x)
{
	double G4 = G * G * G * G;
	double S = G * G * G * (1 - G) * r.s[0] + G * G * (1 - G) * r.s[1] + G * (1 - G) * r.s[2] + (1 - G) * r.s[3];
	double y4 = (G4 * x + S) / (1 + k * G4);
	double u = 2 * tanh((x - k * y4) / 2);
	for (int i = 0; i < 4; i++) { double v = G * (u - r.s[i]); double y = v + r.s[i]; r.s[i] = y + v; u = y; }
	return u;
}

static void prova_riferimento()
{
	double peggiore = 0;
	const int note[4] = { 40, 64, 88, 112 };
	const int32_t kk[3] = { 0, 3 << 28, RISONANZA_MAX };
	for (int nn = 0; nn < 4; nn++)
		for (int kq = 0; kq < 3; kq++) {
			int32_t passo = note[nn] * 256 + 133;
			PassaBasso pb; filtro_imposta(pb, passo, kk[kq]);
			Riferimento r;
			double G = pb.G / 2147483648.0, k = kk[kq] / (double)(1 << 28);
			int periodo = (int)(FS / 55);						// quadra a 55 Hz, ampiezza 4,0 (il massimo della voce)
			for (int i = 0; i < (int)(FS / 2); i++) {
				int32_t x = (i % periodo) < periodo / 2 ? (1 << 30) : -(1 << 30);
				double y = filtro_campione(pb, x) / (double)(1 << 28);
				double yr = rif_campione(r, G, k, x / (double)(1 << 28));
				double d = fabs(y - yr);
				if (d > peggiore) peggiore = d;
				CONTROLLA(d < 2e-3, "riferimento nota %d k %.1f campione %d: %.5f invece di %.5f", note[nn], k, i, y, yr);
				if (d >= 2e-3) break;
			}
		}
	printf("filtro contro il modello in double (quadra a 4,0): scarto massimo %.2g\n", peggiore);
}

// ---------------------------------------------------------------- filtro: auto-oscillazione
static void prova_autooscillazione()
{
	double peggiore = 0, amin = 1e9, amax = 0;
	for (int nota = 36; nota <= 108; nota += 12) {
		PassaBasso pb;
		filtro_imposta(pb, nota * 256, RISONANZA_MAX);
		pb.s[0] = 1 << 20;								// una piccola spinta per partire
		const int N = (int)(2 * FS);
		std::vector<int32_t> y(N);
		for (int i = 0; i < N; i++) y[i] = filtro_campione(pb, 0);
		// frequenza dagli attraversamenti dello zero in salita (interpolati) nel secondo secondo
		double primo = -1, ultimo = 0; int giri = 0; int32_t picco = 0;
		for (int i = N / 2; i < N; i++) {
			if (abs(y[i]) > picco) picco = abs(y[i]);
			if (y[i - 1] < 0 && y[i] >= 0) {
				double t = i - 1 + (double)-y[i - 1] / (y[i] - y[i - 1]);
				if (primo < 0) primo = t; else giri++;
				ultimo = t;
			}
		}
		double f = giri ? giri * FS / (ultimo - primo) : 0;
		double cent = f > 0 ? 1200 * log2(f / freq_passo(nota * 256)) : 9999;
		double a = picco / (double)(1 << 28);
		if (fabs(cent) > peggiore) peggiore = fabs(cent);
		if (a < amin) amin = a;
		if (a > amax) amax = a;
		CONTROLLA(fabs(cent) < 25, "auto-oscillazione nota %d: %.1f Hz, %.1f cent", nota, f, cent);
		CONTROLLA(a > 0.1 && a < 2.5, "auto-oscillazione nota %d: ampiezza %.3f", nota, a);
	}
	printf("auto-oscillazione: stonatura massima %.1f cent, ampiezza %.2f - %.2f\n", peggiore, amin, amax);
}

// ---------------------------------------------------------------- inviluppo
static void prova_inviluppo()
{
	Inviluppo e;
	inviluppo_imposta(e, 40, 60, 64, 50);
	inviluppo_premi(e);
	long n = 0;
	int32_t prec = 0;
	while (e.stato == ENV_ATTACCO && n < 10 * FS) {
		int32_t l = inviluppo_campione(e); n++;
		CONTROLLA(l >= prec, "attacco non crescente al campione %ld", n);
		prec = l;
	}
	double atteso = (0.03 + (0.24 - 0.03) * (40 / 127.0 * 4 - 1)) * FS;		// Hera: punti 1/4 e 1/2 interpolati
	CONTROLLA(fabs(n - atteso) <= 0.01 * atteso + 2, "attacco: %ld campioni invece di %.0f", n, atteso);
	CONTROLLA(e.livello == ENV_UNO && e.stato == ENV_DECADIMENTO, "dopo l'attacco: livello %d stato %d", e.livello, e.stato);
	for (n = 0; n < 20 * FS && e.livello != e.sostegno; n++) inviluppo_campione(e);
	CONTROLLA(e.livello == e.sostegno, "decadimento: fermo a %d invece di %d", e.livello, e.sostegno);
	CONTROLLA(e.stato == ENV_DECADIMENTO, "col tasto premuto lo stato deve restare decadimento/sostegno");
	// rilascio per un po', poi nota di nuovo: il livello deve ripartire da dove era (nessuno scatto)
	inviluppo_rilascia(e);
	for (int i = 0; i < 2000; i++) inviluppo_campione(e);
	int32_t prima = e.livello;
	inviluppo_premi(e);
	int32_t dopo = inviluppo_campione(e);
	CONTROLLA(dopo >= prima && dopo - prima < ENV_UNO / 100, "nota ripetuta: da %d a %d (scatto)", prima, dopo);
	// rilascio fino in fondo: deve finire
	inviluppo_rilascia(e);
	for (n = 0; n < 60 * FS && e.stato != ENV_FERMO; n++) inviluppo_campione(e);
	CONTROLLA(e.stato == ENV_FERMO && e.livello == 0, "il rilascio non finisce (livello %d)", e.livello);
	printf("inviluppo: attacco, decadimento, nota ripetuta e rilascio controllati\n");
}

// ---------------------------------------------------------------- scale dei cursori (come Hera)
// FREQ 200 semitoni sopra 7,8 Hz (+ mezza ottava con RES), ENV +-12 ottave, LFO -> VCF +-3 ottave per
// l'inviluppo del volume, vibrato +-3 semitoni, tutti lineari
static int32_t g_di(int32_t passo) { Voce w; filtro_imposta(w.pb, passo, 0); return w.pb.G; }

static void prova_scale_juno()
{
	{
		Suono s; s.taglio = 0; s.risonanza = 0;
		CONTROLLA(taglio_base(s) == TAGLIO_ZERO, "FREQ 0: %d", taglio_base(s));
		s.taglio = 127; s.risonanza = 127;
		CONTROLLA(taglio_base(s) == TAGLIO_ZERO + 200 * 256 + 6 * 256, "FREQ 10 RES 10: %d", taglio_base(s));
		s.taglio = 64; s.risonanza = 0;
		CONTROLLA(taglio_base(s) == TAGLIO_ZERO + 64 * 200 * 256 / 127, "FREQ 5: %d", taglio_base(s));
	}
	for (int e : { 0, 1, 64, 89, 127 }) {
		Voce v; Suono s; s.taglio = 13; s.inviluppo_filtro = e; s.f_attacco = 0; s.f_sostegno = 127; s.tastiera = 0;
		s.inviluppo_unico = 0;
		voce_imposta(v, s);
		voce_premi(v, 60);
		int32_t mix[VOCE_BLOCCO];
		for (int b = 0; b < 200; b++) { for (int32_t& m : mix) m = 0; voce_blocco(v, s, 0, mix); }	// inviluppo pieno
		for (int32_t& m : mix) m = 0;
		voce_blocco(v, s, 0, mix);
		int32_t atteso = taglio_base(s) + e * (144 * 256) / 127;			// +-12 ottave
		CONTROLLA(v.pb.G == g_di(atteso), "inviluppo -> taglio %d: G %d invece di %d", e, v.pb.G, g_di(atteso));
	}
	// LFO -> taglio: LFO al massimo, moltiplicato per l'inviluppo del volume (sustain a meta')
	for (int lf : { 0, 50, 127 }) {
		Voce v; Suono s; s.taglio = 40; s.lfo_filtro = lf; s.attacco = 0; s.sostegno = 64; s.decadimento = 0; s.tastiera = 0;
		voce_imposta(v, s);
		voce_premi(v, 60);
		int32_t mix[VOCE_BLOCCO];
		for (int b = 0; b < 400; b++) { for (int32_t& m : mix) m = 0; voce_blocco(v, s, 1 << 28, mix); }
		int32_t g = v.env.livello;
		for (int32_t& m : mix) m = 0;
		voce_blocco(v, s, 1 << 28, mix);
		int32_t atteso = taglio_base(s) + (int32_t)(((int64_t)(lf * (36 * 256) / 127) * g) >> 30);	// +-3 ottave
		CONTROLLA(g > (1 << 29) && v.pb.G == g_di(atteso), "LFO -> taglio %d: G %d invece di %d (inviluppo %d)", lf, v.pb.G, g_di(atteso), g);
	}
	// vibrato: con l'LFO al massimo l'altezza si sposta di vib * 3 semitoni / 127
	for (int vib : { 0, 28, 46, 127 }) {
		Voce v; Suono s; s.vibrato = vib;
		voce_imposta(v, s);
		voce_premi(v, 60);
		int32_t mix[VOCE_BLOCCO] = {};
		voce_blocco(v, s, 1 << 28, mix);
		CONTROLLA(v.passo_osc == 60 * 256 + vib * 768 / 127, "vibrato %d: passo %d invece di %d", vib, v.passo_osc, 60 * 256 + vib * 768 / 127);
	}
	printf("scale come Hera: FREQ, RES, inviluppo e LFO -> taglio, vibrato controllati\n");
}

// ---------------------------------------------------------------- LFO
static void prova_lfo()
{
	Lfo l;
	lfo_imposta(l, 60, 0);
	double periodo = 4294967296.0 / l.inc;			// campioni
	int32_t mx = INT32_MIN, mn = INT32_MAX;
	for (int i = 0; i < (int)(periodo * 2); i += VOCE_BLOCCO) {
		int32_t v = lfo_blocco(l, VOCE_BLOCCO);
		if (v > mx) mx = v;
		if (v < mn) mn = v;
	}
	CONTROLLA(mx > (1 << 28) * 0.99 && mn < -(1 << 28) * 0.99, "LFO: escursione %d ... %d", mn, mx);
	// ritardo 80: a 0 per l'attesa, poi l'entrata fino all'ampiezza piena, che resta (anche molto dopo);
	// rilasciato esce in 0,1 s e resta fermo a 0
	lfo_imposta(l, 60, 80);
	lfo_riparti(l);
	long n = 0, zero = 0;
	while (l.stato != LFO_PIENO && n < 20 * FS) { int32_t v = lfo_blocco(l, VOCE_BLOCCO); if (v == 0) zero += VOCE_BLOCCO; n += VOCE_BLOCCO; }
	double attesa = lfo_attesa[80], entrata = 80 / 127.0 * 4;		// entrata: punti di Hera interpolati
	{ int k = (int)entrata; const double E[5] = { 0.001, 0.053, 0.188, 0.348, 1.15 }; entrata = (E[k] + (E[k + 1] - E[k]) * (entrata - k)) * FS; }
	CONTROLLA(zero >= attesa && zero <= attesa + 2 * VOCE_BLOCCO, "ritardo LFO: %ld campioni a 0 invece di %.0f", zero, attesa);
	CONTROLLA(fabs(n - attesa - entrata) <= 0.01 * entrata + 2 * VOCE_BLOCCO, "ritardo LFO: piena dopo %ld campioni invece di %.0f", n, attesa + entrata);
	for (int i = 0; i < 100000; i++) lfo_blocco(l, VOCE_BLOCCO);
	CONTROLLA(l.stato == LFO_PIENO && l.ampiezza == LFO_UNO, "ritardo LFO: l'ampiezza non resta piena");
	lfo_rilascia(l);
	for (n = 0; l.stato != LFO_FERMO && n < FS; n += VOCE_BLOCCO) lfo_blocco(l, VOCE_BLOCCO);
	CONTROLLA(fabs(n - 0.1 * FS) <= 2 * VOCE_BLOCCO && l.ampiezza == 0, "uscita LFO: %ld campioni invece di 4800", n);
	for (int i = 0; i < 1000; i++) CONTROLLA(lfo_blocco(l, VOCE_BLOCCO) == 0, "uscita LFO: non resta a 0");
	// forme: quadra, dente di sega, casuale (rampa piena: valore = onda a meno di 1)
	for (int forma = LFO_QUADRA; forma <= LFO_CASUALE; forma++) {
		Lfo q; lfo_imposta(q, 90, 0, forma);
		for (int b = 0; b < 10; b++) lfo_blocco(q, VOCE_BLOCCO);		// ritardo 0: l'entrata dura 1 ms
		int32_t giro_val = 0, massimo = 0; int cambi = 0, giri = 0;
		for (int b = 0; b < 4000; b++) {
			uint32_t fase = q.fase;
			int32_t atteso = forma == LFO_QUADRA ? (fase < 0x80000000u ? 1 << 28 : -(1 << 28))
						   : forma == LFO_SEGA ? (int32_t)(fase >> 3) - (1 << 28) : q.tenuto;
			int32_t v = lfo_blocco(q, VOCE_BLOCCO);
			CONTROLLA(abs(v - atteso) <= 2, "LFO forma %d: %d invece di %d", forma, v, atteso);
			CONTROLLA(v >= -(1 << 28) && v <= (1 << 28), "LFO forma %d fuori scala", forma);
			if (q.fase < fase) { giri++; cambi += q.tenuto != giro_val; giro_val = q.tenuto; if (abs(q.tenuto) > massimo) massimo = abs(q.tenuto); }
		}
		if (forma == LFO_CASUALE) CONTROLLA(giri > 5 && cambi >= giri - 1 && massimo > (1 << 28) * 0.7,
											"LFO casuale: %d giri, %d valori nuovi, massimo %d", giri, cambi, massimo);
	}
	printf("lfo: escursione, ritardo, forme quadra / sega / casuale controllati\n");
}

// ---------------------------------------------------------------- forma d'onda, inviluppi, velocity, ottava, glide
static void blocco(Voce& v, const Suono& s, int32_t* mix = nullptr)
{
	int32_t m[VOCE_BLOCCO] = {};
	voce_blocco(v, s, 0, mix ? mix : m);
}

static void prova_forme_e_modulazioni()
{
	// forma -> sorgenti accese (sega, impulso, triangolo, seno), scritto a mano
	const int attese[NUM_FORME_ONDA][4] = { { 1, 0, 0, 0 }, { 0, 1, 0, 0 }, { 0, 1, 0, 0 }, { 0, 0, 1, 0 }, { 0, 0, 0, 1 }, { 1, 1, 0, 0 }, { 0, 0, 0, 0 } };
	for (int f = 0; f < NUM_FORME_ONDA; f++) {
		OscParametri op; voce_forma(op, f);
		CONTROLLA(op.sega == 128 * attese[f][0] && op.impulso == 128 * attese[f][1] && op.triangolo == 128 * attese[f][2] && op.seno == 128 * attese[f][3],
				  "forma %d: sorgenti %d %d %d %d", f, op.sega, op.impulso, op.triangolo, op.seno);
	}
	// due inviluppi (ENV LINK spento): ognuno segue i suoi tempi (confronto con due inviluppi a parte);
	// ENV LINK acceso: quello del filtro segue i tempi del volume, anche se i suoi valori sono diversi
	CONTROLLA(Suono().inviluppo_unico == 1, "ENV LINK: un suono nuovo deve partire acceso (come il Juno)");
	for (int link = 0; link <= 1; link++) {
		Suono s; s.f_attacco = 0; s.f_decadimento = 40; s.f_sostegno = 10; s.f_rilascio = 30; s.inviluppo_unico = link;
		s.attacco = 70; s.decadimento = 90; s.sostegno = 120; s.rilascio = 60;
		Voce v; voce_imposta(v, s); voce_premi(v, 60);
		Inviluppo ef, ev;
		if (link) inviluppo_imposta(ef, 70, 90, 120, 60); else inviluppo_imposta(ef, 0, 40, 10, 30);
		inviluppo_imposta(ev, 70, 90, 120, 60);
		inviluppo_premi(ef); inviluppo_premi(ev);
		for (int b = 0; b < 3000; b++) {
			if (b == 2000) { voce_rilascia(v); inviluppo_rilascia(ef); inviluppo_rilascia(ev); }
			blocco(v, s);
			for (int i = 0; i < VOCE_BLOCCO; i++) { inviluppo_campione(ef); inviluppo_campione(ev); }
			if (b % 100 == 0) CONTROLLA(v.env_f.livello == ef.livello && v.env.livello == ev.livello,
										"link %d, blocco %d: inviluppi %d %d invece di %d %d", link, b, v.env_f.livello, v.env.livello, ef.livello, ev.livello);
		}
	}
	// velocity -> volume: con 127 il volume e' proporzionale alla velocity, con 0 non cambia
	for (int vv = 0; vv <= 127; vv += 127) {
		double picco[2] = { 0, 0 };
		for (int k = 0; k < 2; k++) {
			Suono s; s.vca_porta = 1; s.velocita_volume = vv;
			Voce v; voce_imposta(v, s); voce_premi(v, 57, k ? 32 : 127);
			int32_t mix[VOCE_BLOCCO];
			for (int b = 0; b < 3000; b++) {
				memset(mix, 0, sizeof mix); blocco(v, s, mix);
				if (b > 1000) for (int i = 0; i < VOCE_BLOCCO; i++) if (abs(mix[i]) > picco[k]) picco[k] = abs(mix[i]);
			}
		}
		double rapporto = picco[1] / picco[0], atteso = vv ? 32.0 / 127 : 1.0;
		CONTROLLA(fabs(rapporto - atteso) < 0.01 * atteso, "velocity -> volume %d: rapporto %.4f invece di %.4f", vv, rapporto, atteso);
	}
	// velocity -> taglio: fino a +-4 ottave attorno alla velocity 64
	for (int vel = 1; vel <= 127; vel += 63) {
		Suono s; s.taglio = 64; s.velocita_filtro = 127;
		Voce v; voce_imposta(v, s); voce_premi(v, 60, vel);
		blocco(v, s);
		int32_t atteso = taglio_base(s) + 48 * 256 * (vel - 64) / 64;
		CONTROLLA(v.pb.G == filtro_g(atteso), "velocity %d -> taglio: G %d invece di %d", vel, v.pb.G, filtro_g(atteso));
	}
	// ottava
	for (int o = 0; o < 3; o++) {
		Suono s; s.ottava = o;
		Voce v; voce_imposta(v, s); voce_premi(v, 60);
		blocco(v, s);
		CONTROLLA(v.passo_osc == 60 * 256 + (o - 1) * 3072, "ottava %d: altezza %d", o, v.passo_osc);
	}
	// glide: da Do4 a Do5; il 99% del percorso (12 semitoni -> entro 0,12) nel tempo della tabella
	{
		Suono s; Voce v; voce_imposta(v, s); voce_premi(v, 72, 100, 60 * 256);
		blocco(v, s);
		CONTROLLA(v.passo_osc == 72 * 256, "glide spento: deve arrivare subito (%d)", v.passo_osc);
	}
	for (int g = 1; g <= 127; g += 42) {
		Suono s; s.glide = g;
		Voce v; voce_imposta(v, s); voce_premi(v, 72, 100, 60 * 256);
		long n = 0;
		while (72 * 256 - v.passo_osc > 31 && n < 10 * FS) { blocco(v, s); n += VOCE_BLOCCO; }
		double atteso = 0.010 * pow(400.0, (g - 1) / 126.0) * FS;
		CONTROLLA(fabs(n - atteso) <= 0.02 * atteso + 2 * VOCE_BLOCCO, "glide %d: %ld campioni invece di %.0f", g, n, atteso);
		for (int b = 0; b < 30000; b++) blocco(v, s);
		CONTROLLA(v.passo_osc == 72 * 256, "glide %d: non arriva alla nota (%d)", g, v.passo_osc);
		voce_premi(v, 48, 100, 72 * 256);								// e in discesa
		blocco(v, s);
		CONTROLLA(v.passo_osc < 72 * 256 && v.passo_osc > 48 * 256, "glide %d in discesa: %d", g, v.passo_osc);
	}
	printf("forme d'onda, due inviluppi, velocity (volume e taglio), ottava e glide controllati\n");
}

// ---------------------------------------------------------------- voce completa con suoni estremi
static uint32_t caso = 12345;
static int a_caso(int n) { caso = caso * 1664525u + 1013904223u; return (int)((caso >> 8) % (uint32_t)n); }

static void prova_voce_estrema()
{
	int32_t picco = 0;
	for (int prova = 0; prova < 40; prova++) {
		Suono s;
		bool massimo = prova < 4;							// le prime: tutto al massimo
		s.forma = massimo ? ONDA_SEGA_IMPULSO : a_caso(NUM_FORME_ONDA);
		s.sub = massimo ? 127 : a_caso(128); s.rumore = massimo ? 127 : a_caso(128);
		s.larghezza = a_caso(128); s.pwm = a_caso(3); s.vibrato = a_caso(128);
		s.ottava = massimo ? 2 : a_caso(3); s.glide = a_caso(128); s.velocita_filtro = a_caso(128); s.velocita_volume = a_caso(128);
		s.f_attacco = a_caso(60); s.f_decadimento = a_caso(100); s.f_sostegno = a_caso(128); s.f_rilascio = a_caso(70);
		s.passa_alto = massimo ? prova : a_caso(4); s.taglio = massimo ? 127 : a_caso(128);
		s.risonanza = massimo ? 127 : a_caso(128); s.inviluppo_filtro = massimo ? 127 : a_caso(128);
		s.inviluppo_inverso = a_caso(2); s.lfo_filtro = a_caso(128); s.tastiera = a_caso(128);
		s.vca_porta = a_caso(2); s.livello = massimo ? 127 : a_caso(128);
		s.attacco = a_caso(60); s.decadimento = a_caso(100); s.sostegno = a_caso(128); s.rilascio = a_caso(70);
		Voce v; voce_imposta(v, s);
		Lfo l; lfo_imposta(l, a_caso(128), a_caso(128), a_caso(NUM_FORME_LFO)); lfo_riparti(l);
		voce_premi(v, 24 + a_caso(84), massimo ? 127 : 1 + a_caso(127), a_caso(2) ? a_caso(128) * 256 : -1);
		int32_t mix[VOCE_BLOCCO];
		long n = 0;
		for (; n < 30 * FS; n += VOCE_BLOCCO) {
			if (n == (long)FS) voce_rilascia(v);
			bool ferma = !voce_attiva(v);				// ferma gia' prima del blocco: deve tacere
			memset(mix, 0, sizeof mix);
			voce_blocco(v, s, lfo_blocco(l, VOCE_BLOCCO), mix);
			for (int i = 0; i < VOCE_BLOCCO; i++) {
				if (abs(mix[i]) > picco) picco = abs(mix[i]);
				CONTROLLA(abs(mix[i]) < (1 << 30), "suono %d: campione %d troppo grande", prova, mix[i]);
				if (ferma) CONTROLLA(mix[i] == 0, "suono %d: voce ferma ma non muta", prova);
			}
			if (ferma) break;
		}
		CONTROLLA(!voce_attiva(v), "suono %d: la voce non si ferma dopo il rilascio", prova);
	}
	printf("voce: 40 suoni (4 al massimo, 36 a caso), picco %.2f (limite 4,0)\n", picco / (double)(1 << 28));
}

// ---------------------------------------------------------------- guadagno della voce
// filtro aperto, niente risonanza, volume pieno e fisso: un dente di sega pieno (+-1) entra nel filtro
// dimezzato (+-0,5) ed esce attorno a +-0,49 (2 tanh(0,25)); la prova tiene il livello sotto controllo
static void prova_guadagno()
{
	Suono s; s.taglio = 127; s.vca_porta = 1; s.livello = 127;
	Voce v; voce_imposta(v, s); voce_premi(v, 45);
	int32_t mix[VOCE_BLOCCO], picco = 0;
	for (int n = 0; n < (int)FS; n += VOCE_BLOCCO) {
		memset(mix, 0, sizeof mix);
		voce_blocco(v, s, 0, mix);
		if (n > (int)(FS / 2)) for (int i = 0; i < VOCE_BLOCCO; i++) if (abs(mix[i]) > picco) picco = abs(mix[i]);
	}
	double p = picco / (double)(1 << 28);
	CONTROLLA(p > 0.50 && p < 0.63, "guadagno della voce: picco %.3f invece di ~0,57", p);	// misurato 0,567 (16/12/2026): +15% di sovraelongazione del dente di sega limitato in banda
	printf("guadagno della voce: picco %.3f con un dente di sega pieno\n", p);
	// LEVEL del VCA (Hera): 0 = -20 dB, 64 = -9,9 dB rispetto a 127
	double picchi[3];
	const int livelli[3] = { 127, 64, 0 };
	for (int k = 0; k < 3; k++) {
		Suono t = s; t.livello = livelli[k];
		Voce w; voce_imposta(w, t); voce_premi(w, 45);
		int32_t pk = 0;
		for (int n = 0; n < (int)FS; n += VOCE_BLOCCO) {
			memset(mix, 0, sizeof mix);
			voce_blocco(w, t, 0, mix);
			if (n > (int)(FS / 2)) for (int i = 0; i < VOCE_BLOCCO; i++) if (abs(mix[i]) > pk) pk = abs(mix[i]);
		}
		picchi[k] = pk;
	}
	double db64 = 20 * log10(picchi[1] / picchi[0]), db0 = 20 * log10(picchi[2] / picchi[0]);
	CONTROLLA(fabs(db64 + 20 * 63 / 127.0) < 0.05 && fabs(db0 + 20) < 0.05, "LEVEL: 64 = %.2f dB, 0 = %.2f dB (attesi -9,92 e -20)", db64, db0);
}

// ---------------------------------------------------------------- WAV tecnici
static void scrivi_wav_tecnici()
{
	struct Brano { const char* nome; int nota; Suono s; int secondi; };
	std::vector<int32_t> out;
	auto salva = [&](const char* nome) {
		char p[128]; snprintf(p, sizeof p, "wav/%s", nome);
		int32_t picco = scrivi_wav_normalizzato(p, out, FREQ_CAMPIONAMENTO);
		if (picco) printf("scritto %s (%.1f s), picco %.2f (Q28 = 1,0) portato a -1 dB\n", p, out.size() / FS, picco / (double)(1 << 28));
		out.clear();
	};
	// 06: dente di sega su Do2, risonanza alta, taglio che sale e scende in 8 s ("wow")
	// 07: nessuna sorgente salvo un filo di rumore, risonanza massima: il filtro fischia da solo
	for (int quale = 0; quale < 2; quale++) {
		Suono s; s.vca_porta = 1; s.livello = 127;
		if (quale == 0) { s.risonanza = 110; }
		else { s.forma = ONDA_NESSUNA; s.rumore = 2; s.risonanza = 127; }
		Voce v; voce_imposta(v, s); voce_premi(v, 36);
		int32_t mix[VOCE_BLOCCO];
		const int N = (int)(8 * FS);
		for (int n = 0; n < N; n += VOCE_BLOCCO) {
			int q = (int)((int64_t)n * 2 * 1000 / N);			// 0-1999: triangolo
			int tri = q < 1000 ? q : 1999 - q;
			s.taglio = 20 + tri * 100 / 1000;
			if (n > N - (int)(0.05 * FS)) voce_rilascia(v);
			memset(mix, 0, sizeof mix);
			voce_blocco(v, s, 0, mix);
			for (int i = 0; i < VOCE_BLOCCO; i++) out.push_back(mix[i]);
		}
		salva(quale ? "07_filtro_autooscillazione.wav" : "06_filtro_wow.wav");
	}
	// 08: note corte con l'inviluppo che apre il filtro, dall'inviluppo morbido a quello secco
	{
		const int note[8] = { 36, 43, 48, 51, 36, 43, 48, 55 };
		for (int giro = 0; giro < 4; giro++) {
			Suono s; s.taglio = 25; s.risonanza = 30 + giro * 25; s.inviluppo_filtro = 100;
			s.attacco = 0; s.decadimento = 70 - giro * 12; s.sostegno = 0; s.rilascio = 40;
			s.tastiera = 64;
			Voce v; voce_imposta(v, s);
			int32_t mix[VOCE_BLOCCO];
			for (int k = 0; k < 8; k++) {
				voce_premi(v, note[k]);
				for (int n = 0; n < (int)(0.3 * FS); n += VOCE_BLOCCO) {
					if (n >= (int)(0.2 * FS)) voce_rilascia(v);
					memset(mix, 0, sizeof mix);
					voce_blocco(v, s, 0, mix);
					for (int i = 0; i < VOCE_BLOCCO; i++) out.push_back(mix[i]);
				}
			}
		}
		salva("08_inviluppo_filtro.wav");
	}
}

int main(int argc, char** argv)
{
	if (argc > 1 && strcmp(argv[1], "wav") == 0) { scrivi_wav_tecnici(); return 0; }
	prova_taglio();
	prova_risposta();
	prova_riferimento();
	prova_autooscillazione();
	prova_inviluppo();
	prova_lfo();
	prova_scale_juno();
	prova_forme_e_modulazioni();
	prova_guadagno();
	prova_voce_estrema();
	if (errori) { printf("FALLITA: %d errori\n", errori); return 1; }
	printf("TUTTO BENE\n");
	return 0;
}
