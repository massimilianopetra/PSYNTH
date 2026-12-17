// misura_suoni.cpp - livello di ognuno dei 64 suoni di fabbrica, per equilibrarli (Fase E).
//   misura_suoni      -> una riga per suono con il LIVELLO consigliato: quello che porta il volume "sentito"
//                        (RMS piu' alto su 100 ms) a OBIETTIVO_DB, senza che il picco superi PICCO_DB.
// Prova: accordo di 4 note (Do3 Sol3 Do4 Mi4), velocity 100, volume generale 100, 2 s premuto + 0,5 s.
// Il livello agisce in modo lineare: si misura, si corregge e si rimisura (4 giri), fra 1 e 127.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include "strumento.h"
#include "suoni.h"

static const double OBIETTIVO_DB = -14.0, PICCO_DB = -1.0;

static void misura(const Suono& s, double& rms_db, double& picco_db, uint32_t& saturazioni)
{
	static Strumento st;
	strumento_inizia(st, s);
	st.volume = 100;
	for (int nota : { 48, 55, 60, 64 }) strumento_midi(st, 0x90, (uint8_t)nota, 100);
	const long FINESTRA = FREQ_CAMPIONAMENTO / 10;
	double somma = 0, massimo = 0;
	int picco = 0;
	long k = 0;
	int16_t b[2 * VOCE_BLOCCO];
	for (; k < 5 * FREQ_CAMPIONAMENTO / 2; k += VOCE_BLOCCO) {
		if (k == 2 * FREQ_CAMPIONAMENTO) for (int nota : { 48, 55, 60, 64 }) strumento_midi(st, 0x80, (uint8_t)nota, 0);
		strumento_blocco(st, b);
		for (int i = 0; i < 2 * VOCE_BLOCCO; i++) {
			somma += (double)b[i] * b[i];
			if (abs(b[i]) > picco) picco = abs(b[i]);
		}
		if ((k + VOCE_BLOCCO) % FINESTRA == 0) { if (somma > massimo) massimo = somma; somma = 0; }
	}
	rms_db = 10 * log10(massimo / (2 * FINESTRA) / (32768.0 * 32768.0) + 1e-20);
	picco_db = 20 * log10(picco / 32768.0 + 1e-12);
	saturazioni = st.saturazioni;
}

int main()
{
	for (int n = 0; n < NUM_SUONI; n++) {
		SuonoFabbrica f = suono_fabbrica(n);
		Suono s = f.s;
		double rms, picco;
		uint32_t sat;
		misura(s, rms, picco, sat);
		double rms0 = rms;
		for (int giro = 0; giro < 4; giro++) {
			double g = fmin(pow(10, (OBIETTIVO_DB - rms) / 20), pow(10, (PICCO_DB - picco) / 20));
			if (sat) g = fmin(g, 0.7);
			int l = (int)lround(s.livello * g);
			s.livello = l < 1 ? 1 : l > 127 ? 127 : l;
			misura(s, rms, picco, sat);
		}
		char num[4]; numero_suono_testo(n, num);
		printf("%s %-10s %3d -> %3d   rms %6.1f -> %6.1f dB   picco %6.1f dB   sat %u\n", num, f.nome, f.s.livello, s.livello, rms0, rms, picco, (unsigned)sat);
	}
	return 0;
}
