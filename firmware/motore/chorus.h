// chorus.h - chorus stereo: il segnale (mono) passa in una linea di ritardo letta in due punti mossi da un LFO
// a triangolo: a sinistra il segnale + la prima lettura, a destra il segnale + la seconda. Il ritardo che
// cambia sposta di poco l'altezza: le copie "battono" con il segnale e il suono si allarga nello spazio.
// Valori misurati sul Juno-60 vero (misura_juno/misura_chorus.py, 18/12/2026): I e II hanno lo stesso ritardo
// (3,05 +- 1,85 ms: la misura legge il 4,5% in meno, provato sul nostro) e velocita' diverse, le due letture in senso opposto (stereo largo); I+II e' un vibrato
// veloce e leggero con le due letture INSIEME (quasi mono). La copia e' 1,38 volte il segnale e non si
// compensa: col chorus acceso il suono e' ~3 dB piu' forte, come nel Juno. Solo interi; ritardo frazionario
// con interpolazione lineare.
//
// Segnali in Q24 (la miscela delle voci divisa per 16: c'e' posto per sommare senza traboccare).

#pragma once
#include <stdint.h>

constexpr int CHORUS_LUNGHEZZA = 1024;			// 21 ms a 48 kHz (potenza di 2)
constexpr int CHORUS_MASCHERA = CHORUS_LUNGHEZZA - 1;

enum ModoChorus { CHORUS_SPENTO, CHORUS_I, CHORUS_II, CHORUS_I_II, NUM_MODI_CHORUS };

struct ModoChorusValori { uint32_t inc; int32_t centro, profondita; int opposte; };	// inc per campione; ritardi in Q16 campioni

// velocita' dell'LFO e ritardi (centro +- profondita'): costanti calcolate dal compilatore
constexpr uint32_t chorus_inc(double hz) { return (uint32_t)(hz * 4294967296.0 / 48000.0); }
constexpr int32_t chorus_ms(double ms) { return (int32_t)(ms * 48.0 * 65536.0); }
static const ModoChorusValori CHORUS_VALORI[NUM_MODI_CHORUS] = {
	{ 0, 0, 0, 0 },
	{ chorus_inc(0.513), chorus_ms(3.05), chorus_ms(1.85), 1 },	// I: lento (Juno-60: 1,20 - 4,90 ms)
	{ chorus_inc(0.862), chorus_ms(3.05), chorus_ms(1.85), 1 },	// II: stesso ritardo, piu' veloce
	{ chorus_inc(9.73), chorus_ms(3.05), chorus_ms(0.19), 0 },	// I+II: vibrato veloce, sinistra e destra insieme
};
// la copia ritardata rispetto al segnale: 1,38 (Juno-60 misurato su tutte le armoniche fino a 2 kHz) in /256
constexpr int32_t CHORUS_COPIA = 353;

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
	int32_t ra = m.centro + spost, rb = m.opposte ? m.centro - spost : ra;	// in senso opposto (I, II) o insieme (I+II)
	for (int i = 0; i < n; i++) {
		c.scrivi++;
		c.linea[c.scrivi & CHORUS_MASCHERA] = entrata[i];
		if (modo <= CHORUS_SPENTO || modo >= NUM_MODI_CHORUS) { sx[i] = dx[i] = entrata[i]; continue; }
		// segnale + 1,38 x copia ritardata (Juno-60: niente compensazione del volume)
		sx[i] = entrata[i] + (int32_t)(((int64_t)chorus_leggi(c, ra) * CHORUS_COPIA) >> 8);
		dx[i] = entrata[i] + (int32_t)(((int64_t)chorus_leggi(c, rb) * CHORUS_COPIA) >> 8);
	}
	c.fase += m.inc * (uint32_t)n;
}
