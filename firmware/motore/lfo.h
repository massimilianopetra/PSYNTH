// lfo.h - LFO con quattro forme (triangolo, quadra, dente di sega, casuale) e ritardo d'ingresso come il
// DELAY TIME del Juno-60 (curve di Hera, vedi genera_tabelle.py): dopo la nota l'LFO resta a 0 per il tempo
// di ATTESA, poi ENTRA (curva RC fino all'ampiezza piena); quando tutti i tasti sono rilasciati ESCE in 0,1 s.
// Come nei polifonici dei primi anni '80 e' UNO per tutto lo strumento: il ritardo riparte quando si preme
// un tasto dopo che tutti erano rilasciati. Si aggiorna una volta per blocco (LFO_BLOCCO campioni).
// Uscita Q28 (-1 ... +1). "Casuale" = campiona e tieni: un valore nuovo a caso a ogni giro.

#pragma once
#include <stdint.h>
#include "tabelle.h"

enum FormaLfo { LFO_TRIANGOLO, LFO_QUADRA, LFO_SEGA, LFO_CASUALE, NUM_FORME_LFO };
enum StatoLfo { LFO_ATTESA, LFO_ENTRATA, LFO_PIENO, LFO_USCITA, LFO_FERMO };

constexpr int32_t LFO_UNO = 1 << 30;							// ampiezza piena (Q30)
constexpr int32_t LFO_PICCO_ENTRATA = (int32_t)(1.03 * (1 << 30));	// l'entrata punta a 1,03 e si ferma a 1,0
constexpr int32_t LFO_FONDO_USCITA = -(int32_t)(0.025 * (1 << 30));	// l'uscita punta a -0,025 e si ferma a 0

struct Lfo {
	uint32_t fase = 0;
	uint32_t inc = 0;			// per campione
	int forma = LFO_TRIANGOLO;
	// ritardo
	int32_t stato = LFO_ATTESA;
	uint32_t attesa = 0;		// campioni di attesa del suono (tabella lfo_attesa)
	uint32_t resto = 0;			// campioni di attesa che mancano
	int32_t k_entrata = 0x7FFFFFFF;
	int32_t ampiezza = 0;		// Q30
	uint32_t caso = 0x9E3779B9u;	// generatore del valore casuale (xorshift, mai 0)
	int32_t tenuto = 0;			// valore casuale del giro in corso (Q28)
};

inline void lfo_imposta(Lfo& l, int velocita, int ritardo, int forma = LFO_TRIANGOLO)
{
	l.inc = lfo_fase[velocita & 127];
	l.attesa = lfo_attesa[ritardo & 127];
	l.k_entrata = lfo_entrata[ritardo & 127];
	l.forma = forma >= 0 && forma < NUM_FORME_LFO ? forma : LFO_TRIANGOLO;
}

// un tasto premuto dopo che tutti erano rilasciati: attesa da capo, ampiezza da 0
inline void lfo_riparti(Lfo& l) { l.stato = LFO_ATTESA; l.resto = l.attesa; l.ampiezza = 0; }
// tutti i tasti rilasciati: l'LFO esce in 0,1 s
inline void lfo_rilascia(Lfo& l) { if (l.stato != LFO_FERMO) l.stato = LFO_USCITA; }

// avanza di n campioni (di solito LFO_BLOCCO) e restituisce il valore (Q28) con il ritardo applicato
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
	int32_t v = (int32_t)(((int64_t)onda * l.ampiezza) >> 30);
	uint32_t nuova = l.fase + l.inc * (uint32_t)n;
	if (nuova < l.fase) {										// un giro finito: valore casuale nuovo
		uint32_t r = l.caso;
		r ^= r << 13; r ^= r >> 17; r ^= r << 5;
		l.caso = r;
		l.tenuto = (int32_t)r >> 3;								// -1 ... +1 (Q28)
	}
	l.fase = nuova;
	// ampiezza (ritardo): attesa a 0, entrata, piena; uscita verso 0
	switch (l.stato) {
	case LFO_ATTESA:
		if (l.resto > (uint32_t)n) { l.resto -= (uint32_t)n; break; }
		l.resto = 0;
		l.stato = LFO_ENTRATA;
		[[fallthrough]];
	case LFO_ENTRATA:
		l.ampiezza += (int32_t)(((int64_t)(LFO_PICCO_ENTRATA - l.ampiezza) * l.k_entrata) >> 31);
		if (l.ampiezza >= LFO_UNO) { l.ampiezza = LFO_UNO; l.stato = LFO_PIENO; }
		break;
	case LFO_USCITA:
		l.ampiezza += (int32_t)(((int64_t)(LFO_FONDO_USCITA - l.ampiezza) * LFO_USCITA_K) >> 31);
		if (l.ampiezza <= 0) { l.ampiezza = 0; l.stato = LFO_FERMO; }
		break;
	default:
		break;
	}
	return v;
}
