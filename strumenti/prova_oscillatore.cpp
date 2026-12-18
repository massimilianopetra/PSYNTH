// prova_oscillatore.cpp - suoni di prova dell'oscillatore (WAV da ascoltare) e misura dell'aliasing.
//
//   prova_oscillatore wav     -> scrive i WAV in strumenti/wav/
//   prova_oscillatore         -> solo la misura: deve passare (uscita 0); con una copia mutata di
//                                oscillatore.h (vedi prova_oscillatore.sh) deve fallire (uscita 1)
//
// Misura: 65 536 campioni di una nota alta, finestra di Blackman-Harris, FFT; la potenza vicino alle armoniche vere e'
// "segnale", tutto il resto e' aliasing (+ rumore di calcolo). Si confronta con la stessa onda ingenua.

#include <cmath>
#include <complex>
#include <cstdio>
#include <cstring>
#include <vector>
#include "oscillatore.h"
#include "wav.h"

static const char* CARTELLA = "wav/";

// ---------------------------------------------------------------- onde ingenue (senza PolyBLEP), per confronto
struct Ingenua { uint32_t fase = 0, inc = 0, sub = 0; };

static int32_t ingenua(Ingenua& o, int tipo, uint32_t larghezza)
{
	uint32_t t = o.fase;
	int32_t s = 0;
	if (tipo == 0) s = (int32_t)(t >> 3) - OSC_UNO;
	if (tipo == 1) s = t < larghezza ? -OSC_UNO : OSC_UNO;	// basso all'inizio (Juno-60)
	if (tipo == 2) s = o.sub ? OSC_UNO : -OSC_UNO;
	uint32_t n = t + o.inc;
	if (n < t) o.sub ^= 1;
	o.fase = n;
	return s;
}

// ---------------------------------------------------------------- FFT e misura
static void fft(std::vector<std::complex<double>>& a)
{
	size_t n = a.size();
	for (size_t i = 1, j = 0; i < n; i++) {
		size_t bit = n >> 1;
		for (; j & bit; bit >>= 1) j ^= bit;
		j ^= bit;
		if (i < j) std::swap(a[i], a[j]);
	}
	for (size_t len = 2; len <= n; len <<= 1) {
		double ang = -2 * 3.14159265358979323846 / len;
		std::complex<double> w(cos(ang), sin(ang));
		for (size_t i = 0; i < n; i += len) {
			std::complex<double> u(1);
			for (size_t k = 0; k < len / 2; k++) {
				std::complex<double> x = a[i + k], y = a[i + k + len / 2] * u;
				a[i + k] = x + y; a[i + k + len / 2] = x - y;
				u *= w;
			}
		}
	}
}

// rapporto in dB tra la potenza vicino alle armoniche di f0 e quella altrove (aliasing)
static double rapporto_db(const std::vector<int32_t>& x, double f0)
{
	const size_t N = x.size();
	std::vector<std::complex<double>> a(N);
	for (size_t i = 0; i < N; i++) {				// finestra di Blackman-Harris a 4 termini (lobi a -92 dB)
		double w = 2 * 3.14159265358979323846 * i / N;
		a[i] = x[i] * (0.35875 - 0.48829 * cos(w) + 0.14128 * cos(2 * w) - 0.01168 * cos(3 * w));
	}
	fft(a);
	double armoniche = 0, alias = 0;
	double passo = f0 * N / FREQ_CAMPIONAMENTO;			// distanza tra armoniche, in righe della FFT
	for (size_t k = 8; k < N / 2; k++) {				// righe 0-7: componente continua, esclusa
		double h = k / passo;
		double distanza = fabs(h - floor(h + 0.5)) * passo;
		(distanza <= 6 ? armoniche : alias) += std::norm(a[k]);
	}
	return 10 * log10(armoniche / alias);
}

// miglioramento minimo richiesto a PolyBLEP: misurato 15-16 dB a Do5 e a Do7 (16/12/2026),
// soglia con un po' di margine
static const double SOGLIA = 12.0;

static double freq(uint32_t inc) { return inc * (double)FREQ_CAMPIONAMENTO / 4294967296.0; }

// controllo del metodo: un dente di sega ideale (somma delle sole armoniche sotto i 24 kHz) non ha
// aliasing, quindi la misura deve dare un rapporto altissimo; se no e' la misura a essere sbagliata
static bool controlla_metodo(int32_t passo)
{
	const int N = 65536;
	double f0 = freq(incremento_fase(passo));
	std::vector<int32_t> x(N);
	for (int i = 0; i < N; i++) {
		double s = 0;
		for (int k = 1; k * f0 < FREQ_CAMPIONAMENTO / 2; k++)
			s -= sin(2 * 3.14159265358979323846 * k * f0 * i / FREQ_CAMPIONAMENTO) / k;
		x[i] = (int32_t)(s * 2 / 3.14159265358979323846 * OSC_UNO);
	}
	double r = rapporto_db(x, f0);
	printf("metodo (sega ideale, nota %d): %.1f dB %s\n", passo / 256, r, r > 80 ? "ok" : "MISURA SBAGLIATA");
	return r > 80;
}

static bool misura(int32_t NOTA)
{
	const int N = 65536;
	const uint32_t LARGH = (uint32_t)(0.3 * 4294967296.0);
	const char* nomi[3] = { "dente di sega", "impulso 30%", "sub-oscillatore" };
	bool bene = true;
	for (int tipo = 0; tipo < 3; tipo++) {
		Oscillatore o; osc_altezza(o, NOTA);
		OscParametri p; p.sega = tipo == 0 ? 128 : 0; p.impulso = tipo == 1 ? 128 : 0;
		p.sub = tipo == 2 ? 128 : 0; p.larghezza = LARGH;
		Ingenua g; g.inc = o.inc;
		std::vector<int32_t> buono(N), cattivo(N);
		for (int i = 0; i < N; i++) { buono[i] = osc_campione(o, p); cattivo[i] = ingenua(g, tipo, LARGH); }
		double f0 = freq(o.inc) / (tipo == 2 ? 2 : 1);
		double rb = rapporto_db(buono, f0), rc = rapporto_db(cattivo, f0);
		bool ok = rb >= rc + SOGLIA;
		printf("nota %3d  %-16s ingenua %5.1f dB  PolyBLEP %5.1f dB  miglioramento %5.1f dB  %s\n",
			   NOTA / 256, nomi[tipo], rc, rb, rb - rc, ok ? "ok" : "TROPPO POCO");
		bene = bene && ok;
	}
	return bene;
}

// ---------------------------------------------------------------- confronto con la formula esatta
// PolyBLEP calcolato in double direttamente dalla definizione: il codice a interi deve dare gli stessi
// campioni a meno degli arrotondamenti (x in Q16). Note da 0 a 131, larghezze diverse, 4096 campioni l'una.
static double blep_esatto(double t, double dt)		// t, dt in giri (0-1)
{
	if (t < dt) { double x = t / dt; return -(1 - x) * (1 - x); }
	if (t > 1 - dt) { double y = (1 - t) / dt; return (1 - y) * (1 - y); }
	return 0;
}

static bool confronta_formula()
{
	const double G = 4294967296.0;
	double peggiore[3] = { 0, 0, 0 };
	for (int nota = 0; nota <= 131; nota++) {
		uint32_t larg = (uint32_t)((0.05 + 0.9 * (nota % 10) / 9.0) * G);
		for (int tipo = 0; tipo < 3; tipo++) {
			Oscillatore o; osc_altezza(o, nota * 256 + 77);
			o.fase = 0x9E3779B9u * (uint32_t)(nota + 1);		// fase di partenza qualunque
			OscParametri p; p.sega = tipo == 0 ? 128 : 0; p.impulso = tipo == 1 ? 128 : 0;
			p.sub = tipo == 2 ? 128 : 0; p.larghezza = larg;
			double dt = o.inc / G, d = larg / G;
			for (int i = 0; i < 4096; i++) {
				double t = o.fase / G, atteso;
				uint32_t stato_sub = o.sub;
				if (tipo == 0) atteso = 2 * t - 1 - blep_esatto(t, dt);
				else if (tipo == 1) {
					double t2 = t - d; if (t2 < 0) t2 += 1;
					atteso = (t < d ? -1 : 1) - blep_esatto(t, dt) + blep_esatto(t2, dt);	// basso all'inizio
				} else {
					double s = stato_sub ? 1 : -1;			// dopo il salto: segno del nuovo stato
					double dopo = t < dt ? blep_esatto(t, dt) : 0, prima = t > 1 - dt ? blep_esatto(t, dt) : 0;
					atteso = s + s * dopo - s * prima;
				}
				double v = osc_campione(o, p) / (double)OSC_UNO;
				double e = fabs(v - atteso);
				if (e > peggiore[tipo]) peggiore[tipo] = e;
			}
		}
	}
	bool ok = peggiore[0] < 1e-4 && peggiore[1] < 1e-4 && peggiore[2] < 1e-4;
	printf("formula esatta: scarto massimo sega %.2g, impulso %.2g, sub %.2g  %s\n",
		   peggiore[0], peggiore[1], peggiore[2], ok ? "ok" : "DIVERSO");
	return ok;
}

// triangolo e seno: nessun salto, quindi nessuna correzione: devono essere uguali alla formula
static bool confronta_triangolo_seno()
{
	const double G = 4294967296.0, PI2 = 2 * 3.14159265358979323846;
	double peggiore[2] = { 0, 0 };
	for (int nota = 0; nota <= 131; nota += 3)
		for (int tipo = 0; tipo < 2; tipo++) {
			Oscillatore o; osc_altezza(o, nota * 256 + 31);
			o.fase = 0x7F4A7C15u * (uint32_t)(nota + 1);
			OscParametri p; p.sega = 0; p.triangolo = tipo == 0 ? 128 : 0; p.seno = tipo == 1 ? 128 : 0;
			for (int i = 0; i < 4096; i++) {
				double t = o.fase / G;
				double atteso = tipo == 0 ? 1 - 2 * fabs(2 * t - 1) : sin(PI2 * t);
				double e = fabs(osc_campione(o, p) / (double)OSC_UNO - atteso);
				if (e > peggiore[tipo]) peggiore[tipo] = e;
			}
		}
	// a Do5 il triangolo ingenuo ha poco aliasing (armoniche che calano di 12 dB per ottava)
	Oscillatore o; osc_altezza(o, 72 * 256);
	OscParametri p; p.sega = 0; p.triangolo = 128;
	std::vector<int32_t> x(65536);
	for (auto& v : x) v = osc_campione(o, p);
	double rt = rapporto_db(x, freq(o.inc));
	bool ok = peggiore[0] < 1e-6 && peggiore[1] < 2e-5 && rt > 45;
	printf("triangolo: scarto %.2g, aliasing a Do5 %.1f dB; seno: scarto %.2g  %s\n", peggiore[0], rt, peggiore[1], ok ? "ok" : "DIVERSO");
	return ok;
}

// ---------------------------------------------------------------- rumore filtrato
// Stessa successione xorshift, poi due passa-basso a un polo calcolati in double con k ricavato qui da
// 6450 Hz (non da RUMORE_K): l'uscita a interi deve stare vicina (arrotondamenti di Q16/Q28) e la potenza
// deve essere quella del modello. Controlla anche il livello: alla tacca 10 il rumore efficace = 0,4064.
static bool prova_rumore()
{
	const double k = 1 - exp(-2 * 3.14159265358979323846 * 6450.0 / FREQ_CAMPIONAMENTO);
	Oscillatore o; OscParametri p; p.sega = 0; p.rumore = 128;
	uint32_t r = o.rumore;
	double a = 0, b = 0, peggiore = 0, potenza = 0;
	const int N = 1 << 18;
	for (int i = 0; i < N; i++) {
		r ^= r << 13; r ^= r >> 17; r ^= r << 5;
		a += (((int32_t)r >> 3) / (double)OSC_UNO - a) * k;
		b += (a - b) * k;
		double v = osc_campione(o, p) / (double)OSC_UNO;
		if (fabs(v - b) > peggiore) peggiore = fabs(v - b);
		potenza += v * v;
	}
	double efficace = sqrt(potenza / N);
	// potenza del modello per un ingresso uniforme +-1: (1/3) * somma dei quadrati della risposta all'impulso
	double ra = 0, rb = 0, somma = 0;
	for (int n = 0; n < 20000; n++) { ra += ((n == 0) - ra) * k; rb += (ra - rb) * k; somma += rb * rb; }
	double atteso = sqrt(somma / 3);
	// alla tacca 10 (127) la voce usa rumore_livello[127] / 128
	double tacca10 = efficace * rumore_livello[127] / 128.0;
	bool ok = peggiore < 2e-4 && fabs(efficace / atteso - 1) < 0.02 && fabs(tacca10 / 0.4064 - 1) < 0.02;
	printf("rumore filtrato: scarto dal modello %.2g, efficace %.4f (modello %.4f), tacca 10 %.4f (Juno 0,4064)  %s\n",
		   peggiore, efficace, atteso, tacca10, ok ? "ok" : "DIVERSO");
	return ok;
}

// ---------------------------------------------------------------- WAV da ascoltare
static std::vector<int16_t> uscita;

// aggiunge n campioni di una nota fissa, con 5 ms di salita e discesa per non avere scatti
static void nota(Oscillatore& o, const OscParametri& p, int32_t passo, int n)
{
	osc_altezza(o, passo);
	const int R = 240;
	for (int i = 0; i < n; i++) {
		int64_t v = osc_campione(o, p);
		int g = i < R ? i : (n - 1 - i < R ? n - 1 - i : R);
		uscita.push_back(q28_a_16((int32_t)(v * g / R / 4)));	// /4: due sorgenti piene = -12 dB
	}
}

static void salva(const char* nome)
{
	char percorso[256];
	snprintf(percorso, sizeof percorso, "%s%s", CARTELLA, nome);
	if (scrivi_wav(percorso, uscita, 1, FREQ_CAMPIONAMENTO))
		printf("scritto %s (%.1f s)\n", percorso, uscita.size() / (double)FREQ_CAMPIONAMENTO);
	uscita.clear();
}

static void scrivi_tutti()
{
	const int S = FREQ_CAMPIONAMENTO;
	// 1-2: salita da Do2 a Do9 in 12 s, ingenua e con PolyBLEP: nella prima si sentono i fischi che scendono
	for (int buona = 0; buona < 2; buona++) {
		Oscillatore o; OscParametri p; Ingenua g;
		for (int i = 0; i < 12 * S; i++) {
			int32_t passo = 36 * 256 + (int32_t)((int64_t)i * (84 * 256) / (12 * S));
			int32_t v;
			if (buona) { if ((i & 31) == 0) osc_altezza(o, passo); v = osc_campione(o, p); }
			else { g.inc = incremento_fase(passo); v = ingenua(g, 0, 0); }
			uscita.push_back(q28_a_16(v / 2));
		}
		salva(buona ? "02_sega_salita_polyblep.wav" : "01_sega_salita_ingenua.wav");
	}
	// 3: impulso su Do3, larghezza che va da 50% a 5% e torna (come un PWM lento a mano)
	{
		Oscillatore o; OscParametri p; p.sega = 0; p.impulso = 128;
		osc_altezza(o, 48 * 256);
		for (int i = 0; i < 8 * S; i++) {
			int64_t q = (int64_t)i * 2 * 4096 / (8 * S);		// 0 - 8191: triangolo
			int64_t tri = q < 4096 ? q : 8191 - q;
			p.larghezza = (uint32_t)((1ull << 31) - ((uint64_t)tri * (uint64_t)(0.45 * 4294967296.0) >> 12));
			uscita.push_back(q28_a_16(osc_campione(o, p) / 2));
		}
		salva("03_impulso_pwm.wav");
	}
	// 4: arpeggio Do-Mib-Sol-Do: solo sega, poi sega + sub, poi impulso + sub, poi sega + impulso
	{
		const int note[4] = { 36, 39, 43, 48 };
		OscParametri mix[4];
		mix[1].sub = 128;
		mix[2].sega = 0; mix[2].impulso = 128; mix[2].sub = 128; mix[2].larghezza = 3u << 29;
		mix[3].impulso = 128; mix[3].larghezza = 3u << 29;
		for (int m = 0; m < 4; m++) {
			Oscillatore o;
			for (int k = 0; k < 4; k++) nota(o, mix[m], note[k] * 256, S / 2);
			for (int k = 0; k < 4; k++) nota(o, mix[m], (note[k] + 12) * 256, S / 2);
		}
		salva("04_arpeggio_sega_sub_impulso.wav");
	}
	// 9: le forme che non c'erano: triangolo e seno, Do-Mib-Sol-Do su due ottave
	{
		const int note[4] = { 48, 51, 55, 60 };
		for (int m = 0; m < 2; m++) {
			Oscillatore o; OscParametri p; p.sega = 0; p.triangolo = m == 0 ? 128 : 0; p.seno = m == 1 ? 128 : 0;
			for (int k = 0; k < 8; k++) nota(o, p, (note[k % 4] + 12 * (k / 4)) * 256, S / 2);
		}
		salva("09_triangolo_seno.wav");
	}
	// 5: rumore (filtrato come il Juno-60)
	{
		Oscillatore o; OscParametri p; p.sega = 0; p.rumore = 64;
		nota(o, p, 60 * 256, 2 * S);
		salva("05_rumore.wav");
	}
}

int main(int argc, char** argv)
{
	if (argc > 1 && strcmp(argv[1], "wav") == 0) { scrivi_tutti(); return 0; }
	bool ok = confronta_formula();
	ok = confronta_triangolo_seno() && ok;
	ok = prova_rumore() && ok;
	ok = controlla_metodo(96 * 256) && ok;
	ok = misura(96 * 256) && ok;
	ok = misura(72 * 256) && ok;
	printf(ok ? "TUTTO BENE\n" : "FALLITA\n");
	return ok ? 0 : 1;
}
