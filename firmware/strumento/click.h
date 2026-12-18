// click.h - il click del metronomo del sequencer: un "tic" breve (onda quadra che si spegne in ~30 ms), piu'
// acuto sul primo tempo della battuta. Si somma all'uscita dopo lo strumento (niente chorus, niente volume
// generale: deve sentirsi sempre). Solo interi, costanti scritte qui (nessun calcolo all'avvio).

#pragma once
#include <stdint.h>

constexpr int CLICK_PERIODO = 48, CLICK_PERIODO_PRIMO = 24;	// 1 kHz, 2 kHz sul primo tempo (a 48 kHz)
constexpr int32_t CLICK_AMPIEZZA = 6000;					// su 32767: ~-15 dB
constexpr int32_t CLICK_CALO = 32440;						// per campione, Q15 (0,99: -30 dB in ~7 ms, -60 dB in ~14 ms)
constexpr int CLICK_DURATA = 1440;							// 30 ms

struct Click {
	int32_t ampiezza = 0;		// in unita' dell'uscita a 16 bit
	int32_t resta = 0;			// campioni che mancano
	int32_t fase = 0, periodo = CLICK_PERIODO;
};

// livello 0-10 (8 = CLICK_AMPIEZZA)
inline void click_suona(Click& c, bool primo, int livello = 8)
{
	c.ampiezza = CLICK_AMPIEZZA * livello / 8;
	c.resta = CLICK_DURATA;
	c.fase = 0;
	c.periodo = primo ? CLICK_PERIODO_PRIMO : CLICK_PERIODO;
}

// somma il click a n campioni stereo (sinistro, destro alternati), con il taglio a 16 bit
inline void click_blocco(Click& c, int16_t* uscita, int n)
{
	for (int i = 0; i < n && c.resta > 0; i++, c.resta--) {
		int32_t v = c.fase < c.periodo / 2 ? c.ampiezza : -c.ampiezza;
		if (++c.fase == c.periodo) c.fase = 0;
		c.ampiezza = (c.ampiezza * CLICK_CALO) >> 15;
		for (int k = 0; k < 2; k++) {
			int32_t x = uscita[2 * i + k] + v;
			uscita[2 * i + k] = (int16_t)(x > 32767 ? 32767 : x < -32768 ? -32768 : x);
		}
	}
}
