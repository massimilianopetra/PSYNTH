// lfo.h - LFO con quattro forme (triangolo, quadra, dente di sega, casuale) e ritardo d'ingresso come il
// DELAY TIME del Juno-60 misurato (vedi genera_tabelle.py): alla nota l'LFO resta MUTO per un tempo
// (lfo_attesa), poi l'ampiezza sale in linea retta (lfo_salita) fino al pieno, dove resta.
// Come nei polifonici dei primi anni '80 e' UNO per tutto lo strumento: il ritardo riparte quando si preme
// un tasto dopo che tutti erano rilasciati. Si aggiorna una volta per blocco (LFO_BLOCCO campioni).
// Il triangolo ha le punte arrotondate come quello del Juno (t * (1,5 - 0,5 t^2)).
// Uscita Q28 (-1 ... +1). "Casuale" = campiona e tieni: un valore nuovo a caso a ogni giro.

#pragma once
#include <stdint.h>
#include "tabelle.h"

enum FormaLfo { LFO_TRIANGOLO, LFO_QUADRA, LFO_SEGA, LFO_CASUALE, NUM_FORME_LFO };
enum StatoLfo { LFO_MUTO, LFO_ENTRATA, LFO_PIENO };

constexpr int32_t LFO_UNO = 1 << 30;							// ampiezza piena (Q30)

struct Lfo {
	uint32_t fase = 0;
	uint32_t inc = 0;			// per campione
	int forma = LFO_TRIANGOLO;
	// ritardo
	int32_t stato = LFO_MUTO;
	uint32_t blocchi_muti = 0;	// tabella lfo_attesa: blocchi muti dopo la ripartenza
	int32_t salita = LFO_UNO;	// tabella lfo_salita: passo Q30 per blocco (LFO_UNO = subito pieno)
	uint32_t attesa = 0;		// blocchi muti che restano
	int32_t ampiezza = 0;		// Q30
	uint32_t caso = 0x9E3779B9u;	// generatore del valore casuale (xorshift, mai 0)
	int32_t tenuto = 0;			// valore casuale del giro in corso (Q28)
};

inline void lfo_imposta(Lfo& l, int velocita, int ritardo, int forma = LFO_TRIANGOLO)
{
	l.inc = lfo_fase[velocita & 127];
	l.blocchi_muti = lfo_attesa[ritardo & 127];
	l.salita = lfo_salita[ritardo & 127];
	l.forma = forma >= 0 && forma < NUM_FORME_LFO ? forma : LFO_TRIANGOLO;
}

// un tasto premuto dopo che tutti erano rilasciati: il ritardo riparte, muto e ampiezza da 0
inline void lfo_riparti(Lfo& l) { l.stato = LFO_MUTO; l.attesa = l.blocchi_muti; l.ampiezza = 0; }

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
		int32_t t = (int32_t)(a >> 2) - (1 << 28);				// -1 ... +1 (Q28)
		int32_t t2 = (int32_t)(((int64_t)t * t) >> 28);			// t^2 (Q28)
		onda = (int32_t)(((int64_t)t * ((3 << 27) - (t2 >> 1))) >> 28);	// punte arrotondate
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
	// ampiezza (ritardo): muto per "attesa" blocchi, poi in linea retta fino al pieno (ci arriva esattamente)
	if (l.stato == LFO_MUTO) {
		if (l.attesa) l.attesa--;
		else l.stato = LFO_ENTRATA;
	}
	if (l.stato == LFO_ENTRATA) {
		l.ampiezza = l.ampiezza < LFO_UNO - l.salita ? l.ampiezza + l.salita : LFO_UNO;
		if (l.ampiezza == LFO_UNO) l.stato = LFO_PIENO;
	}
	return v;
}
