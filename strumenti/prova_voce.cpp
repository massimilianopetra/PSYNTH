// prova_voce.cpp - prove di filtro, inviluppo, LFO e voce completa; con "wav" scrive i suoni tecnici.
//
//   prova_voce          -> tutte le prove (uscita 0 = bene); con copie mutate dei file del motore deve
//                          fallire (vedi prova_voce.sh)
//   prova_voce wav      -> scrive in strumenti/wav/ i suoni di prova del filtro

#include <algorithm>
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
// TPT a un polo: H1(z) = g (1 + z^-1) / ((1 + g) + (g - 1) z^-1); scala a 4 poli con l'ingresso che entra anche
// nell'anello (u = x - k (y4 - c x), c = 0,3): H = (1 + c k) H1^4 / (1 + k H1^4)
static double risposta_db(double G, double k, double f, bool alto)
{
	double g = G / (1 - G);
	std::complex<double> z1 = std::polar(1.0, -2 * PI * f / FS);
	std::complex<double> h1 = g * (1.0 + z1) / ((1 + g) + (g - 1) * z1);
	std::complex<double> h = alto ? 1.0 - h1 : (1.0 + 0.3 * k) * h1 * h1 * h1 * h1 / (1.0 + k * h1 * h1 * h1 * h1);
	return 20 * log10(std::abs(h));
}

static void prova_risposta()
{
	const double A = 0.0005;						// segnale piccolo: la saturazione e' lineare (anche quella dell'OTA, 1/4)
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
// Lo stesso algoritmo (anello risolto senza ritardo, ingresso saturato 2 tanh(x/2), OTA della risonanza
// L tanh((y4 - c xs) / L) con L = 1/4 e c = 0,3) in virgola mobile, con la tanh vera: il codice a interi deve
// seguirlo anche con segnali fortissimi e risonanza al massimo.
struct Riferimento { double s[4] = { 0, 0, 0, 0 }; };

static double rif_campione(Riferimento& r, double G, double k, double x)
{
	double G4 = G * G * G * G;
	double S = G * G * G * (1 - G) * r.s[0] + G * G * (1 - G) * r.s[1] + G * (1 - G) * r.s[2] + (1 - G) * r.s[3];
	double xs = 2 * tanh(x / 2);
	double y4 = (G4 * xs * (1 + 0.3 * k) + S) / (1 + k * G4);
	double u = xs - k * 0.25 * tanh((y4 - 0.3 * xs) / 0.25);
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
// curve del KR-106 in double: tau dell'attacco (11 punti in log) e di decadimento / rilascio
// inviluppo tarato sul Juno-60 vero (18/12/2026): costanti di tempo alle tacche 0 / 2,5 / 5 / 7,5 / 10, in log;
// attacco verso 1,76 fino a 1,0; decadimento (S = 0) e rilascio verso -0,01
static double cinque(int v, const double (&p)[5])
{
	double x = v / 127.0 * 4; int k = x >= 4 ? 3 : (int)x;
	return exp(log(p[k]) + (x - k) * (log(p[k + 1]) - log(p[k])));
}
static double tau_attacco(int v) { static const double P[5] = { 0.001191, 0.04180, 0.25375, 0.77400, 3.89887 }; return cinque(v, P); }
static double tau_calo(int v) { static const double P[5] = { 0.00095, 0.02707, 0.28171, 1.09696, 4.94264 }; return cinque(v, P); }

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
	double atteso = tau_attacco(40) * log(1.76 / 0.76) * FS;	// verso 1,76, fino a 1,0 = tau ln(1,76 / 0,76)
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

// ---------------------------------------------------------------- inviluppo del Juno-60 (misurato)
// decadimento verso il sostegno (con S = 0 verso -0,01 fermandosi a 0), rilascio verso -0,01 fino a 1e-5,
// R conta anche con S = 0; con D = R il decadimento da S = 0 ha i tempi del rilascio (come nel Juno);
// VCA lineare. Tempi attesi calcolati in double dalle costanti di tempo misurate.
static long conta_fino(Inviluppo& e, int stato_finale)
{
	long n = 0;
	while (e.stato != stato_finale && n < 120 * FS) { inviluppo_campione(e); n++; }
	return n;
}

static void prova_inviluppo_juno()
{
	{	// sostegno a meta': a meta' strada dopo tau ln 2, poi esattamente sul sostegno
		Inviluppo e; inviluppo_imposta(e, 0, 60, 64, 50); inviluppo_premi(e);
		conta_fino(e, ENV_DECADIMENTO);
		double S = pow(64 / 127.0, 1.2);							// sostegno (S / 127) ^ 1,2 (env_sostegno)
		int32_t meta = e.sostegno + (ENV_UNO - e.sostegno) / 2;
		long n = 0;
		while (e.livello > meta && n < 60 * FS) { inviluppo_campione(e); n++; }
		double atteso = tau_calo(60) * log(2.0) * FS;
		CONTROLLA(fabs(n - atteso) <= 0.01 * atteso + 2, "decadimento a meta': %ld invece di %.0f", n, atteso);
		while (e.livello != e.sostegno && n < 120 * FS) { inviluppo_campione(e); n++; }
		CONTROLLA(e.livello == e.sostegno && e.stato == ENV_DECADIMENTO, "sostegno non raggiunto (%d)", e.livello);
		// rilascio: da S verso -0,01, finisce appena sotto 1e-5 (mai un livello sotto soglia ancora acceso)
		inviluppo_rilascia(e);
		n = 0;
		bool sotto_acceso = false;
		while (e.stato != ENV_FERMO && n < 120 * FS) {
			inviluppo_campione(e); n++;
			if (e.livello < ENV_SOGLIA_FINE && e.stato != ENV_FERMO) sotto_acceso = true;
		}
		CONTROLLA(!sotto_acceso, "rilascio: sotto 1e-5 la nota deve finire");
		atteso = tau_calo(50) * log((S + 0.01) / (1e-5 + 0.01)) * FS;
		CONTROLLA(fabs(n - atteso) <= 0.01 * atteso + 2, "rilascio: %ld invece di %.0f", n, atteso);
		CONTROLLA(e.livello == 0, "dopo il rilascio il livello deve essere 0 (%d)", e.livello);
	}
	{	// S = 0: il decadimento punta a -0,01 come il rilascio e si ferma a 0; il rilascio usa sempre R
		Inviluppo e; inviluppo_imposta(e, 0, 20, 0, 100); inviluppo_premi(e);
		CONTROLLA(e.sostegno == ENV_FONDO_RILASCIO, "S 0: il decadimento deve puntare a -0,01 (%d)", e.sostegno);
		conta_fino(e, ENV_DECADIMENTO);
		inviluppo_rilascia(e);
		long n = conta_fino(e, ENV_FERMO);
		double atteso = tau_calo(100) * log(1.01 / (1e-5 + 0.01)) * FS;
		CONTROLLA(fabs(n - atteso) <= 0.01 * atteso + 2, "S 0: rilascio di %ld campioni invece di %.0f", n, atteso);
		inviluppo_premi(e);
		bool sotto_zero = false;
		for (int i = 0; i < 60 * FS; i++) { inviluppo_campione(e); if (e.livello < 0) sotto_zero = true; }
		CONTROLLA(!sotto_zero && e.stato == ENV_DECADIMENTO && e.livello == 0, "S 0: a tasto premuto deve arrivare a 0 e restarci (%d)", e.livello);
	}
	{	// come nel Juno: con D = R il decadimento con S = 0 e il rilascio da 1,0 scendono insieme
		Inviluppo d, r;
		inviluppo_imposta(d, 0, 70, 0, 70); inviluppo_imposta(r, 0, 70, 127, 70);
		inviluppo_premi(d); inviluppo_premi(r);
		conta_fino(d, ENV_DECADIMENTO); conta_fino(r, ENV_DECADIMENTO);
		inviluppo_rilascia(r);
		long diversi = 0;
		for (int i = 0; i < 20 * FS && r.stato != ENV_FERMO; i++) {
			int32_t a = inviluppo_campione(d), b = inviluppo_campione(r);
			if (r.stato == ENV_FERMO) break;				// sotto 1e-5 il rilascio finisce (la voce si libera)
			if (abs(a - (b < 0 ? 0 : b)) > 4) diversi++;
		}
		CONTROLLA(diversi == 0, "decadimento con S 0 e rilascio da 1,0: %ld campioni diversi", diversi);
	}
	// VCA lineare: 0 sotto zero, pieno sopra 1,0, il livello in mezzo
	CONTROLLA(vca_guadagno(0) == 0 && vca_guadagno(-5) == 0, "VCA a 0");
	CONTROLLA(vca_guadagno(ENV_UNO) == ENV_UNO && vca_guadagno(ENV_UNO + 5) == ENV_UNO, "VCA pieno");
	CONTROLLA(vca_guadagno(ENV_UNO / 2) == ENV_UNO / 2 && vca_guadagno(12345) == 12345, "VCA lineare");
	{	// la voce usa il VCA lineare: a sostegno 32/127 l'uscita e' 32/127 di quella piena
		Voce v; Suono s; s.forma = ONDA_QUADRA; s.taglio = 127; s.attacco = 0; s.decadimento = 0; s.sostegno = 32; s.livello = 127;
		voce_imposta(v, s);
		voce_premi(v, 60);
		int32_t mix[VOCE_BLOCCO];
		for (int b = 0; b < 3000; b++) { for (int32_t& x : mix) x = 0; voce_blocco(v, s, 0, mix); }
		int32_t picco = 0;
		for (int b = 0; b < 200; b++) { for (int32_t& x : mix) x = 0; voce_blocco(v, s, 0, mix); for (int32_t x : mix) picco = abs(x) > picco ? abs(x) : picco; }
		Voce w; Suono t = s; t.sostegno = 127;
		voce_imposta(w, t);
		voce_premi(w, 60);
		for (int b = 0; b < 3000; b++) { for (int32_t& x : mix) x = 0; voce_blocco(w, t, 0, mix); }
		int32_t pieno = 0;
		for (int b = 0; b < 200; b++) { for (int32_t& x : mix) x = 0; voce_blocco(w, t, 0, mix); for (int32_t x : mix) pieno = abs(x) > pieno ? abs(x) : pieno; }
		double r = (double)picco / pieno, atteso = vca_guadagno(v.env.sostegno) / (double)ENV_UNO;
		CONTROLLA(fabs(r - atteso) < 0.01, "VCA nella voce: rapporto %.4f invece di %.4f (lineare %.4f)", r, atteso, 32 / 127.0);
	}
	{	// sub nella voce: livello dalla curva misurata (sub_livello), non lineare
		int32_t picco[2];
		const int liv[2] = { 64, 127 };
		for (int k = 0; k < 2; k++) {
			Voce v; Suono s; s.forma = ONDA_NESSUNA; s.sub = liv[k]; s.taglio = 127; s.attacco = 0; s.sostegno = 127; s.livello = 127;
			voce_imposta(v, s);
			voce_premi(v, 48);
			int32_t mix[VOCE_BLOCCO];
			for (int b = 0; b < 3000; b++) { for (int32_t& x : mix) x = 0; voce_blocco(v, s, 0, mix); }
			picco[k] = 0;
			for (int b = 0; b < 600; b++) { for (int32_t& x : mix) x = 0; voce_blocco(v, s, 0, mix); for (int32_t x : mix) picco[k] = abs(x) > picco[k] ? abs(x) : picco[k]; }
		}
		double r = (double)picco[0] / picco[1], atteso = (double)sub_livello[64] / sub_livello[127];
		CONTROLLA(fabs(r - atteso) < 0.03, "sub nella voce: rapporto 64/127 = %.3f invece di %.3f", r, atteso);
	}
	{	// impulso nella voce (Juno-60 misurato, 18/12/2026): larghezza della parte bassa dalla curva delle 5 tacche
		// (0,5 / 0,4495 / 0,3065 / 0,174 / 0,054) e polarita': sega + impulso si sommano (piu' forte dell'impulso
		// da solo); con la polarita' opposta si annullavano a meta' (una sega un'ottava sopra, piu' debole)
		const double PUNTI[5] = { 0.5, 0.4495, 0.3065, 0.174, 0.054 };
		auto suona = [](const Suono& s, std::vector<int32_t>& x) {
			Voce v; voce_imposta(v, s); voce_premi(v, 48);
			int32_t mix[VOCE_BLOCCO];
			for (int b = 0; b < 600; b++) { for (int32_t& m : mix) m = 0; voce_blocco(v, s, 0, mix); }
			x.clear();
			for (int b = 0; b < 3000; b++) { for (int32_t& m : mix) m = 0; voce_blocco(v, s, 0, mix); x.insert(x.end(), mix, mix + VOCE_BLOCCO); }
		};
		Suono s; s.forma = ONDA_IMPULSO; s.taglio = 127; s.attacco = 0; s.sostegno = 127; s.livello = 127;
		std::vector<int32_t> x;
		for (int v : { 32, 64, 100 }) {
			s.larghezza = v;
			suona(s, x);
			int32_t alto = INT32_MIN, basso = INT32_MAX;
			for (int32_t c : x) { alto = c > alto ? c : alto; basso = c < basso ? c : basso; }
			int32_t mezzo = (int32_t)(((int64_t)alto + basso) / 2);
			long sotto = 0;
			for (int32_t c : x) sotto += c < mezzo;
			double t = v / 127.0 * 4; int k = t >= 4 ? 3 : (int)t;
			double atteso = PUNTI[k] + (t - k) * (PUNTI[k + 1] - PUNTI[k]), misurato = (double)sotto / x.size();
			CONTROLLA(fabs(misurato - atteso) < 0.004, "impulso nella voce, larghezza %d: parte bassa %.4f invece di %.4f", v, misurato, atteso);
		}
		double efficace[2];
		const int forme[2] = { ONDA_IMPULSO, ONDA_SEGA_IMPULSO };
		for (int k = 0; k < 2; k++) {
			s.forma = forme[k]; s.larghezza = 0;
			suona(s, x);
			double p = 0;
			for (int32_t c : x) p += (double)c * c;
			efficace[k] = sqrt(p / x.size());
		}
		double db = 20 * log10(efficace[1] / efficace[0]);
		CONTROLLA(db > 2 && db < 4, "sega + impulso rispetto all'impulso da solo: %+.2f dB (Juno-60: +3,3 dB)", db);
	}
	printf("inviluppo del Juno-60: decadimento, sostegno, rilascio verso -0,01, S = 0 = rilascio, VCA lineare controllati\n");
}

// ---------------------------------------------------------------- scale dei cursori (Juno-60 come il KR-106)
// FREQ come freq_juno_hz (la risonanza non sposta il taglio), ENV pieno da FREQ 0 a 30 kHz (Service Notes, prova 93)
// con la forma delle misure del sostegno (2,957 e 6,551 ottave a S = 5; 11,2 lineare invertito), LFO -> VCF
// e vibrato misurati sul Juno-60 vero (linea retta fra le tacche 0/2,5/5/7,5/10; l'LFO -> VCF non e'
// moltiplicato per l'inviluppo), HPF 276/600/1256 Hz.
static double retta5(double tacca, const double (&p)[5])
{
	int k = tacca >= 7.5 ? 3 : (int)(tacca / 2.5);
	return p[k] + (tacca / 2.5 - k) * (p[k + 1] - p[k]);
}
static const double VIB5[5] = { 0, 0.27, 0.93, 1.17, 2.21 }, LFO_VCF5[5] = { 0, 4.2, 15.5, 31.0, 39.6 };	// semitoni
// I valori attesi sono calcolati qui in double dalle formule, non presi dalle costanti del motore.
// cursore FREQ del Juno-60 (18/12/2026): C (A 2^(k t) + B) per i punti misurati 12 / 63,1 / 1290,4 Hz alle tacche
// 0 / 2,5 / 5, portato da C a 248 Hz alla tacca 3 (taratura Roland); t = tacca 0-10. Calcolato qui in double.
static double freq_juno_hz(double t)
{
	double u = (1290.4 - 12.0) / (63.1 - 12.0) - 1.0, A = (63.1 - 12.0) / (u - 1.0), B = 12.0 - A, k = log2(u) / 2.5;
	return 248.0 / (A * pow(2.0, 3 * k) + B) * (A * pow(2.0, k * t) + B);
}
static int32_t g_di(int32_t passo) { Voce w; filtro_imposta(w.pb, passo, 0); return w.pb.G; }
static int32_t passo_hz(double hz) { return (int32_t)lround((69 + 12 * log2(hz / 440.0)) * 256); }

static void prova_scale_juno()
{
	{	// passa-alto del Juno-60: 0 = piatto, 276 / 600 / 1256 Hz (misurati: 252 / 554 / 1171 come il Juno)
		const double hz[4] = { 0, 276, 600, 1256 };
		for (int k = 0; k < 4; k++) {
			Voce v; Suono s; s.passa_alto = k;
			voce_imposta(v, s);
			voce_premi(v, 60);
			int32_t mix[VOCE_BLOCCO] = { 0 };
			voce_blocco(v, s, 0, mix);
			int32_t atteso = k ? passo_hz(hz[k]) : 0;
			CONTROLLA(PASSA_ALTO_PASSO[k] == atteso, "HPF %d: passo %d invece di %d", k, PASSA_ALTO_PASSO[k], atteso);
			CONTROLLA(v.pa.G == (k ? filtro_g(atteso) : 0), "HPF %d: la voce non usa il taglio giusto", k);
		}
	}
	for (int f : { 0, 30, 64, 100, 127 }) {
		Suono s; s.taglio = f; s.risonanza = 127;
		int32_t atteso = passo_hz(freq_juno_hz(f * 10 / 127.0));
		CONTROLLA(abs(taglio_base(s) - atteso) <= 2, "FREQ %d: %d invece di %d", f, taglio_base(s), atteso);
	}
	for (int r : { 0, 20, 32, 64, 90, 127 }) {		// RES del Juno-60 misurato: k 0 / 0,385 / 1,8 / 5,16 / 7 alle tacche
		Voce v; Suono s; s.risonanza = r;
		voce_imposta(v, s);
		voce_premi(v, 60);
		int32_t mix[VOCE_BLOCCO] = { 0 };
		voce_blocco(v, s, 0, mix);
		const double RIS[5] = { 0.0, 0.385, 1.8, 5.16, 7.0 };
		double xr = r / 127.0 * 4; int kr = xr >= 4 ? 3 : (int)xr;
		double atteso = (RIS[kr] + (xr - kr) * (RIS[kr + 1] - RIS[kr])) * (1 << 28);
		CONTROLLA(fabs(v.pb.k - atteso) <= 1, "RES %d: k della voce %.4f invece di %.4f", r, v.pb.k / 268435456.0, atteso / 268435456.0);
	}
	for (int inv : { 0, 1 })
	for (int e : { 0, 1, 64, 89, 127 }) {
		Voce v; Suono s; s.taglio = 64; s.inviluppo_filtro = e; s.inviluppo_inverso = inv; s.f_attacco = 0; s.f_sostegno = 127; s.tastiera = 0;
		s.inviluppo_unico = 0;
		voce_imposta(v, s);
		voce_premi(v, 60);
		int32_t mix[VOCE_BLOCCO];
		for (int b = 0; b < 200; b++) { for (int32_t& m : mix) m = 0; voce_blocco(v, s, 0, mix); }	// inviluppo pieno
		for (int32_t& m : mix) m = 0;
		voce_blocco(v, s, 0, mix);
		const double e10 = log2(30000.0 / freq_juno_hz(0)), p = log(6.551 / 2.957) / log(127 / 64.0);
		double ottave = inv ? -7.766 / log(2.0) * e / 127.0 : e10 * pow(e / 127.0, p);
		int32_t atteso = taglio_base(s) + (int32_t)lround(ottave * 12 * 256);
		CONTROLLA(abs(v.pb.G - g_di(atteso)) <= abs(g_di(atteso + 1) - g_di(atteso)) + 1,
				  "inviluppo -> taglio %d (inverso %d): G %d invece di %d", e, inv, v.pb.G, g_di(atteso));
	}
	// LFO -> taglio: LFO al massimo, semitoni misurati (LFO_VCF5), qualunque sia l'inviluppo del volume
	for (int lf : { 0, 50, 127 }) {
		Voce v; Suono s; s.taglio = 40; s.lfo_filtro = lf; s.attacco = 0; s.sostegno = 20; s.decadimento = 0; s.tastiera = 0;
		voce_imposta(v, s);
		voce_premi(v, 60);
		int32_t mix[VOCE_BLOCCO];
		for (int b = 0; b < 400; b++) { for (int32_t& m : mix) m = 0; voce_blocco(v, s, 1 << 28, mix); }
		int32_t atteso = taglio_base(s) + (int32_t)lround(retta5(lf * 10 / 127.0, LFO_VCF5) * 256);
		CONTROLLA(abs(v.pb.G - g_di(atteso)) <= abs(g_di(atteso + 1) - g_di(atteso)) + 1, "LFO -> taglio %d: G %d invece di %d", lf, v.pb.G, g_di(atteso));
	}
	// vibrato: con l'LFO al massimo l'altezza si sposta dei semitoni misurati (tacche 0-10, interpolati)
	for (int vib : { 0, 28, 46, 90, 127 }) {
		Voce v; Suono s; s.vibrato = vib;
		voce_imposta(v, s);
		voce_premi(v, 60);
		int32_t mix[VOCE_BLOCCO] = {};
		voce_blocco(v, s, 1 << 28, mix);
		int32_t atteso = 60 * 256 + (int32_t)lround(retta5(vib * 10 / 127.0, VIB5) * 256);
		CONTROLLA(abs(v.passo_osc - atteso) <= 1, "vibrato %d: passo %d invece di %d", vib, v.passo_osc, atteso);
	}
	printf("scale del Juno-60: HPF, FREQ, inviluppo (anche invertito) e LFO -> taglio, vibrato controllati\n");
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
	// ritardo 80 (Juno-60 misurato): l'LFO riparte MUTO (valore 0) per il tempo misurato, poi l'ampiezza sale
	// in linea retta (a meta' salita vale meta'); arriva esattamente al pieno e ci resta (anche a tasti su)
	const double MUTO5[5] = { 0, 0.04, 0.41, 1.00, 2.52 }, SALITA5[5] = { 0, 0.05, 0.20, 0.62, 1.40 };
	const double muto = retta5(80 * 10 / 127.0, MUTO5) * FS, salita = retta5(80 * 10 / 127.0, SALITA5) * FS;
	lfo_imposta(l, 60, 80);
	lfo_riparti(l);
	CONTROLLA(l.ampiezza == 0 && l.stato == LFO_MUTO, "ritardo LFO: non riparte muto da 0");
	long n = 0;
	int32_t piu_alto = 0;
	while (n < muto - 2 * VOCE_BLOCCO) { int32_t x = lfo_blocco(l, VOCE_BLOCCO); piu_alto = std::max(piu_alto, abs(x)); n += VOCE_BLOCCO; }
	CONTROLLA(piu_alto == 0 && l.ampiezza == 0, "ritardo LFO: non muto prima di %.0f campioni (%d)", muto, piu_alto);
	while (l.ampiezza < LFO_UNO / 2 && n < 20 * FS) { lfo_blocco(l, VOCE_BLOCCO); n += VOCE_BLOCCO; }
	double meta = muto + salita / 2;
	CONTROLLA(fabs(n - meta) <= 2 * VOCE_BLOCCO, "ritardo LFO: a meta' dopo %ld campioni invece di %.0f", n, meta);
	while (l.stato != LFO_PIENO && n < 60 * FS) { lfo_blocco(l, VOCE_BLOCCO); n += VOCE_BLOCCO; }
	CONTROLLA(fabs(n - (muto + salita)) <= 2 * VOCE_BLOCCO, "ritardo LFO: pieno dopo %ld campioni invece di %.0f", n, muto + salita);
	while (l.stato != LFO_PIENO && n < 60 * FS) { lfo_blocco(l, VOCE_BLOCCO); n += VOCE_BLOCCO; }
	CONTROLLA(l.stato == LFO_PIENO && l.ampiezza == LFO_UNO, "ritardo LFO: non arriva all'ampiezza piena");
	for (int i = 0; i < 100000; i++) lfo_blocco(l, VOCE_BLOCCO);
	CONTROLLA(l.stato == LFO_PIENO && l.ampiezza == LFO_UNO, "ritardo LFO: l'ampiezza non resta piena");
	// ritardo 0: piena al primo blocco
	lfo_imposta(l, 60, 0);
	lfo_riparti(l);
	lfo_blocco(l, VOCE_BLOCCO);
	CONTROLLA(l.ampiezza >= LFO_UNO - 1, "ritardo 0: l'LFO deve entrare subito (%d)", l.ampiezza);
	// triangolo arrotondato: dove il triangolo dritto vale 0,5 vale 0,5 (1,5 - 0,125) = 0,6875; ai picchi 1
	{
		Lfo t; lfo_imposta(t, 60, 0); lfo_blocco(t, VOCE_BLOCCO);
		t.fase = 0x60000000u;
		int32_t v = lfo_blocco(t, 1);
		CONTROLLA(abs(v - (int32_t)(0.6875 * (1 << 28))) <= 2, "triangolo arrotondato: %d invece di %d", v, (int32_t)(0.6875 * (1 << 28)));
		t.fase = 0x80000000u;
		v = lfo_blocco(t, 1);
		CONTROLLA(abs(v - (1 << 28)) <= 2, "triangolo arrotondato: picco %d", v);
	}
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
		// quello del filtro ha sempre la sua curva del sostegno (env_sostegno_filtro), anche con ENV LINK
		if (link) inviluppo_imposta(ef, 70, 90, 120, 60, env_sostegno_filtro); else inviluppo_imposta(ef, 0, 40, 10, 30, env_sostegno_filtro);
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
	CONTROLLA(p > 0.50 && p < 0.63, "guadagno della voce: picco %.3f invece di ~0,53", p);	// 0,527 (18/12/2026; 0,567 con il filtro fermo a 21 kHz: piu' sovraelongazione)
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
		else { s.forma = ONDA_NESSUNA; s.rumore = 20; s.risonanza = 127; }	// 20: con la curva del Juno sotto ~8 il rumore e' 0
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

// ---------------------------------------------------------------- blocco della continua (C5 del Juno-60, ~1 Hz)
static double continua_guadagno(double hz)
{
	BloccoContinua b;
	double e = 0, u = 0;
	long n = (long)(FS * 8), da = (long)(FS * 4);			// 4 s per assestarsi, poi si misura
	for (long i = 0; i < n; i++) {
		double x = sin(2 * PI * hz * i / FS);
		int32_t y = blocco_continua_campione(b, (int32_t)lround(x * (1 << 27)));
		if (i >= da) { e += x * x; u += (double)y * y / ((double)(1 << 27) * (1 << 27)); }
	}
	return 10 * log10(u / e);
}

static void prova_continua()
{
	// una continua di 0,9 (in Q28 / 2, come nella voce) sparisce: dopo 2 s resta meno di 1/1000
	BloccoContinua b;
	int32_t y = 0;
	for (long i = 0; i < 2 * FS; i++) y = blocco_continua_campione(b, (int32_t)(0.9 * (1 << 27)));
	CONTROLLA(abs(y) < (1 << 27) / 1000, "continua: dopo 2 s resta %d", y);
	// passa-alto a 1 polo a 1 Hz: -3 dB a 1 Hz, -0,02 a 20 Hz, niente a 100 Hz
	const double hz[3] = { 1.0, 20.0, 100.0 };
	for (int k = 0; k < 3; k++) {
		double atteso = -10 * log10(1 + pow(1.0 / hz[k], 2)), g = continua_guadagno(hz[k]);
		CONTROLLA(fabs(g - atteso) < 0.05, "continua: %.0f Hz %.3f dB invece di %.3f", hz[k], g, atteso);
	}
	// voce intera: impulso al 5,4% (valore medio 0,89) a filtro aperto -> uscita a media quasi zero (resta ~1,6%:
	// periodi non interi nella finestra e la saturazione del filtro su un'onda non simmetrica; senza blocco 89%)
	Suono s; s.forma = ONDA_IMPULSO; s.larghezza = 127; s.taglio = 127; s.vca_porta = 1;
	Voce v; voce_imposta(v, s); voce_premi(v, 45);
	double somma = 0, q = 0;
	for (long blk = 0; blk < 3 * FS / VOCE_BLOCCO; blk++) {
		int32_t mix[VOCE_BLOCCO] = {};
		voce_blocco(v, s, 0, mix);
		if (blk * VOCE_BLOCCO >= 2 * FS) for (int i = 0; i < VOCE_BLOCCO; i++) { somma += mix[i]; q += (double)mix[i] * mix[i]; }
	}
	double n = FS, media = somma / n, efficace = sqrt(q / n);
	CONTROLLA(fabs(media) < 0.05 * efficace, "voce con impulso al 5%%: media %.0f su %.0f di valore efficace", media, efficace);
	printf("blocco della continua (1 Hz) controllato\n");
}

int main(int argc, char** argv)
{
	if (argc > 1 && strcmp(argv[1], "wav") == 0) { scrivi_wav_tecnici(); return 0; }
	prova_taglio();
	prova_risposta();
	prova_riferimento();
	prova_autooscillazione();
	prova_inviluppo();
	prova_inviluppo_juno();
	prova_lfo();
	prova_scale_juno();
	prova_forme_e_modulazioni();
	prova_continua();
	prova_guadagno();
	prova_voce_estrema();
	if (errori) { printf("FALLITA: %d errori\n", errori); return 1; }
	printf("TUTTO BENE\n");
	return 0;
}
