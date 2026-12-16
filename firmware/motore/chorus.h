// chorus.h - chorus stereo: il segnale (mono) passa in una linea di ritardo letta in due punti che si muovono
// in senso opposto (un LFO a triangolo li sposta): a sinistra il segnale + la prima lettura, a destra il
// segnale + la seconda. Il ritardo che cambia sposta di poco l'altezza: le due copie "battono" con il segnale
// e tra loro, e il suono si allarga nello spazio. Come il chorus a BBD dei polifonici anni '80, ma con valori
// nostri. Solo interi; ritardo frazionario con interpolazione lineare.
//
// Segnali in Q24 (la miscela delle voci divisa per 16: c'e' posto per sommare senza traboccare).

#pragma once
#include <stdint.h>

constexpr int CHORUS_LUNGHEZZA = 1024;			// 21 ms a 48 kHz (potenza di 2)
constexpr int CHORUS_MASCHERA = CHORUS_LUNGHEZZA - 1;

enum ModoChorus { CHORUS_SPENTO, CHORUS_I, CHORUS_II, CHORUS_I_II, NUM_MODI_CHORUS };

struct ModoChorusValori { uint32_t inc; int32_t centro, profondita; };	// inc per campione; ritardi in Q16 campioni

// velocita' dell'LFO e ritardi (centro +- profondita'): costanti calcolate dal compilatore
constexpr uint32_t chorus_inc(double hz) { return (uint32_t)(hz * 4294967296.0 / 48000.0); }
constexpr int32_t chorus_ms(double ms) { return (int32_t)(ms * 48.0 * 65536.0); }
static const ModoChorusValori CHORUS_VALORI[NUM_MODI_CHORUS] = {
	{ 0, 0, 0 },
	{ chorus_inc(0.5), chorus_ms(3.2), chorus_ms(1.6) },	// I: lento e largo
	{ chorus_inc(0.8), chorus_ms(3.2), chorus_ms(2.0) },	// II: un po' piu' veloce e profondo
	{ chorus_inc(8.0), chorus_ms(3.2), chorus_ms(0.25) },	// I+II: veloce e leggero (tremolio)
};

struct Chorus {
	int32_t linea[CHORUS_LUNGHEZZA] = {};
	uint32_t scrivi = 0;		// posizione dell'ultimo campione scritto
	uint32_t fase = 0;			// LFO
};

// lettura "ritardo" (Q16 campioni) prima dell'ultimo campione scritto
inline int32_t chorus_leggi(const Chorus& c, int32_t ritardo)
{
	uint32_t pos = ((c.scrivi & CHORUS_MASCHERA) << 16) - (uint32_t)ritardo;
	uint32_t i = (pos >> 16) & CHORUS_MASCHERA, f = pos & 0xFFFF;
	int32_t a = c.linea[i], b = c.linea[(i + 1) & CHORUS_MASCHERA];
	return a + (int32_t)(((int64_t)(b - a) * f) >> 16);
}

// n campioni: entrata mono -> sinistro e destro (Q24). Spento: uscita = entrata (la linea si riempie lo
// stesso, cosi' accendendolo non si sente quello che c'era prima).
inline void chorus_blocco(Chorus& c, int modo, const int32_t* entrata, int32_t* sx, int32_t* dx, int n)
{
	const ModoChorusValori& m = CHORUS_VALORI[modo >= 0 && modo < NUM_MODI_CHORUS ? modo : 0];
	int32_t s = (int32_t)c.fase;
	uint32_t a = s < 0 ? 0u - (uint32_t)s : (uint32_t)s;		// 0 ... 2^31
	int32_t tri = (int32_t)(a >> 14) - 65536;					// triangolo -1 ... +1 in Q16
	int32_t spost = (int32_t)(((int64_t)m.profondita * tri) >> 16);
	int32_t ra = m.centro + spost, rb = m.centro - spost;		// le due letture vanno in senso opposto
	for (int i = 0; i < n; i++) {
		c.scrivi++;
		c.linea[c.scrivi & CHORUS_MASCHERA] = entrata[i];
		if (modo <= CHORUS_SPENTO || modo >= NUM_MODI_CHORUS) { sx[i] = dx[i] = entrata[i]; continue; }
		// segnale + copia ritardata, per 0,72 (23/32): circa lo stesso volume percepito che da spento
		sx[i] = (int32_t)(((int64_t)entrata[i] + chorus_leggi(c, ra)) * 23 >> 5);
		dx[i] = (int32_t)(((int64_t)entrata[i] + chorus_leggi(c, rb)) * 23 >> 5);
	}
	c.fase += m.inc * (uint32_t)n;
}
