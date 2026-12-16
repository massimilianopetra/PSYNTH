// lfo.h - LFO con quattro forme (triangolo, quadra, dente di sega, casuale) e ritardo d'ingresso
// (l'ampiezza sale linearmente da 0 dopo la nota).
// Come nei polifonici dei primi anni '80 e' UNO per tutto lo strumento: il ritardo riparte quando si preme
// un tasto dopo che tutti erano rilasciati. Si aggiorna una volta per blocco. Uscita Q28 (-1 ... +1).
// "Casuale" = campiona e tieni: un valore nuovo a caso a ogni giro, fermo fino al giro dopo.

#pragma once
#include <stdint.h>
#include "tabelle.h"

enum FormaLfo { LFO_TRIANGOLO, LFO_QUADRA, LFO_SEGA, LFO_CASUALE, NUM_FORME_LFO };

struct Lfo {
	uint32_t fase = 0;
	uint32_t inc = 0;			// per campione
	uint32_t rampa = 0;			// ampiezza del ritardo: 0 ... 2^32 - 1
	uint32_t inc_rampa = 0xFFFFFFFFu;
	int forma = LFO_TRIANGOLO;
	uint32_t caso = 0x9E3779B9u;	// generatore del valore casuale (xorshift, mai 0)
	int32_t tenuto = 0;			// valore casuale del giro in corso (Q28)
};

inline void lfo_imposta(Lfo& l, int velocita, int ritardo, int forma = LFO_TRIANGOLO)
{
	l.inc = lfo_fase[velocita & 127];
	l.inc_rampa = lfo_ritardo[ritardo & 127];
	l.forma = forma >= 0 && forma < NUM_FORME_LFO ? forma : LFO_TRIANGOLO;
}

inline void lfo_riparti(Lfo& l) { l.rampa = 0; }

// avanza di n campioni e restituisce il valore (Q28) con il ritardo applicato
inline int32_t lfo_blocco(Lfo& l, int n)
{
	int32_t onda;
	switch (l.forma) {
	case LFO_QUADRA:
		onda = l.fase < 0x80000000u ? (1 << 28) : -(1 << 28);
		break;
	case LFO_SEGA:												// sale da -1 a +1
		onda = (int32_t)(l.fase >> 3) - (1 << 28);
		break;
	case LFO_CASUALE:
		onda = l.tenuto;
		break;
	default: {													// triangolo: -1 a fase 0, +1 a meta' giro
		int32_t s = (int32_t)l.fase;
		uint32_t a = s < 0 ? 0u - (uint32_t)s : (uint32_t)s;	// 0 ... 2^31
		onda = (int32_t)(a >> 2) - (1 << 28);					// -1 ... +1 (Q28)
		break;
	}
	}
	int32_t v = (int32_t)(((int64_t)onda * (l.rampa >> 1)) >> 31);
	uint32_t nuova = l.fase + l.inc * (uint32_t)n;
	if (nuova < l.fase) {										// un giro finito: valore casuale nuovo
		uint32_t r = l.caso;
		r ^= r << 13; r ^= r >> 17; r ^= r << 5;
		l.caso = r;
		l.tenuto = (int32_t)r >> 3;								// -1 ... +1 (Q28)
	}
	l.fase = nuova;
	uint64_t r = (uint64_t)l.rampa + (uint64_t)l.inc_rampa * (uint32_t)n;
	l.rampa = r > 0xFFFFFFFFu ? 0xFFFFFFFFu : (uint32_t)r;
	return v;
}
