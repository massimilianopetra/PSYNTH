// lfo.h - LFO a triangolo con ritardo d'ingresso (l'ampiezza sale linearmente da 0 dopo la nota).
// Come nei polifonici dei primi anni '80 e' UNO per tutto lo strumento: il ritardo riparte quando si preme
// un tasto dopo che tutti erano rilasciati. Si aggiorna una volta per blocco. Uscita Q28 (-1 ... +1).

#pragma once
#include <stdint.h>
#include "tabelle.h"

struct Lfo {
	uint32_t fase = 0;
	uint32_t inc = 0;			// per campione
	uint32_t rampa = 0;			// ampiezza del ritardo: 0 ... 2^32 - 1
	uint32_t inc_rampa = 0xFFFFFFFFu;
};

inline void lfo_imposta(Lfo& l, int velocita, int ritardo)
{
	l.inc = lfo_fase[velocita & 127];
	l.inc_rampa = lfo_ritardo[ritardo & 127];
}

inline void lfo_riparti(Lfo& l) { l.rampa = 0; }

// avanza di n campioni e restituisce il valore (Q28) con il ritardo applicato
inline int32_t lfo_blocco(Lfo& l, int n)
{
	int32_t s = (int32_t)l.fase;								// triangolo dalla fase
	uint32_t a = s < 0 ? 0u - (uint32_t)s : (uint32_t)s;		// 0 ... 2^31
	int32_t tri = (int32_t)(a >> 2) - (1 << 28);				// -1 ... +1 (Q28)
	int32_t v = (int32_t)(((int64_t)tri * (l.rampa >> 1)) >> 31);
	l.fase += l.inc * (uint32_t)n;
	uint64_t r = (uint64_t)l.rampa + (uint64_t)l.inc_rampa * (uint32_t)n;
	l.rampa = r > 0xFFFFFFFFu ? 0xFFFFFFFFu : (uint32_t)r;
	return v;
}
