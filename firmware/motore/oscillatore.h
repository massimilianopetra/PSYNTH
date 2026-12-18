// oscillatore.h - l'oscillatore di una voce (stile DCO): dente di sega, impulso con larghezza variabile
// (PWM, al 50% e' la quadra), triangolo, seno, sub-oscillatore (quadra un'ottava sotto) e rumore.
// Solo interi, stesso codice su PC e Pico.
// Impulso e sega come nel Juno-60 (misurati sulle registrazioni, 18/12/2026): al salto della sega anche
// l'impulso scende, e risale alla fine della parte stretta. Cosi' le due onde insieme si sommano (armoniche
// dispari rinforzate) invece di annullarsi. Il rumore passa per due passa-basso a un polo a 6450 Hz, come
// il colore misurato del rumore del Juno-60 (RUMORE_K in tabelle.h).
// Triangolo e seno non hanno salti: il triangolo ha solo spigoli (armoniche che calano di 12 dB per ottava,
// aliasing basso, senza correzione), il seno nessuna armonica (tabella da 1024 punti interpolata).
//
// Anti-aliasing: PolyBLEP. Un'onda "ingenua" (dente di sega calcolato dalla fase) ha salti netti che
// contengono armoniche sopra i 24 kHz; campionate, queste si ripiegano nella banda udibile (aliasing: fischi
// che scendono quando la nota sale). PolyBLEP smussa ogni salto con un polinomio di 2° grado nei due
// campioni a cavallo del salto: costa poco e toglie gran parte dell'aliasing. Tecnica pubblica (Valimaki,
// 2007), scritta qui da zero a interi.
//
// Segnali in Q28: 1,0 = 2^28 (dente di sega, impulso e sub vanno da -1 a +1). Il margine fino a 2^31
// permette di sommare le quattro sorgenti senza traboccare.

#pragma once
#include <stdint.h>
#include "tabelle.h"

constexpr int32_t OSC_UNO = 1 << 28;

// altezza (1/256 di semitono, nota MIDI n = n * 256) -> incremento di fase a 32 bit
inline uint32_t incremento_fase(int32_t passo)
{
	if (passo < 0) passo = 0;
	if (passo > PASSO_MAX) passo = PASSO_MAX;
	return fase_ottava[passo % 3072] >> (10 - passo / 3072);
}

struct Oscillatore {
	uint32_t fase = 0;			// un giro = 2^32
	uint32_t inc = 0;			// incremento per campione
	uint32_t reciproco = 0;		// 2^48 / inc: serve a PolyBLEP per dividere per inc con una moltiplicazione
	uint32_t sub = 0;			// stato del sub-oscillatore: 0 = basso, 1 = alto (cambia a ogni giro)
	uint32_t rumore = 0x12345678;	// generatore di rumore (xorshift a 32 bit, mai 0)
	int32_t rumore_1 = 0, rumore_2 = 0;	// stati dei due passa-basso del rumore (Q28)
};

// Quanto valgono le sorgenti nella miscela dell'oscillatore. Livelli 0-128 (128 = pieno).
struct OscParametri {
	int32_t sega = 128;			// dente di sega
	int32_t impulso = 0;		// impulso
	uint32_t larghezza = 1u << 31;	// larghezza della parte stretta (bassa) come fase: 2^31 = 50% (quadra)
	int32_t triangolo = 0;		// triangolo
	int32_t seno = 0;			// seno
	int32_t sub = 0;			// sub-oscillatore
	int32_t rumore = 0;			// rumore bianco
};

// Da chiamare quando cambia l'altezza (al massimo una volta per blocco: contiene una divisione a 64 bit).
inline void osc_altezza(Oscillatore& o, int32_t passo)
{
	o.inc = incremento_fase(passo);
	o.reciproco = (uint32_t)((1ull << 48) / o.inc);		// inc >= 731 550 -> reciproco < 2^29
}

// Correzione PolyBLEP per un salto di +2 (da -1 a +1) che cade a fase 0, in Q28.
// "dopo": il campione subito dopo il salto (t < inc),  x = t / inc,       vale -(1 - x)^2
// "prima": il campione subito prima (t > 2^32 - inc),  y = (2^32 - t)/inc, vale +(1 - y)^2
// Per un salto di -2 la correzione si sottrae.
inline int32_t blep_dopo(uint32_t t, const Oscillatore& o)
{
	if (t >= o.inc) return 0;
	int32_t u = 65536 - (int32_t)(((uint64_t)t * o.reciproco) >> 32);		// 1 - x in Q16
	return -(int32_t)(((int64_t)u * u) >> 4);								// Q32 >> 4 = Q28
}

inline int32_t blep_prima(uint32_t t, const Oscillatore& o)
{
	uint32_t resto = 0u - t;												// 2^32 - t
	if (t == 0 || resto >= o.inc) return 0;
	int32_t u = 65536 - (int32_t)(((uint64_t)resto * o.reciproco) >> 32);	// 1 - y in Q16
	return (int32_t)(((int64_t)u * u) >> 4);
}

inline int32_t blep(uint32_t t, const Oscillatore& o) { return blep_dopo(t, o) + blep_prima(t, o); }

// Un campione della miscela dell'oscillatore, in Q28 (al massimo circa +-4,4 con tutto al massimo: sega 1,
// impulso 1, sub 0,95, rumore filtrato fino a 1,46).
inline int32_t osc_campione(Oscillatore& o, const OscParametri& p)
{
	uint32_t t = o.fase;
	int32_t uscita = 0;

	if (p.sega) {
		int32_t s = (int32_t)(t >> 3) - OSC_UNO;		// 2t - 1: da -1 a +1, poi salto di -2
		s -= blep(t, o);
		uscita += (int32_t)(((int64_t)s * p.sega) >> 7);
	}
	if (p.impulso) {
		int32_t s = t < p.larghezza ? -OSC_UNO : OSC_UNO;	// basso all'inizio del giro (come il Juno-60)
		s -= blep(t, o);								// salto di -2 a fase 0, insieme a quello della sega
		s += blep(t - p.larghezza, o);					// salto di +2 alla fine della parte stretta
		uscita += (int32_t)(((int64_t)s * p.impulso) >> 7);
	}
	if (p.triangolo) {
		int32_t a = (int32_t)(t - 0x80000000u);			// -2^31 ... 2^31: distanza dal mezzo del giro
		uint32_t m = a < 0 ? 0u - (uint32_t)a : (uint32_t)a;
		int32_t s = OSC_UNO - (int32_t)(m >> 2);		// -1 a fase 0, +1 a meta' giro
		uscita += (int32_t)(((int64_t)s * p.triangolo) >> 7);
	}
	if (p.seno) {
		uint32_t i = t >> 22, f = (t >> 6) & 0xFFFF;		// 1024 punti, frazione in Q16
		int32_t s = seno[i] + (int32_t)(((int64_t)(seno[i + 1] - seno[i]) * f) >> 16);	// Q30
		uscita += (int32_t)(((int64_t)(s >> 2) * p.seno) >> 7);
	}
	if (p.sub) {
		// cambia a ogni giro: dopo il salto il segno e' quello del nuovo stato, prima quello del prossimo
		int32_t s = o.sub ? OSC_UNO : -OSC_UNO;
		int32_t d = blep_dopo(t, o), pr = blep_prima(t, o);
		s += o.sub ? d : -d;							// appena salito (+) o appena sceso (-)
		s += o.sub ? -pr : pr;							// sta per scendere (-) o per salire (+)
		uscita += (int32_t)(((int64_t)s * p.sub) >> 7);
	}
	if (p.rumore) {
		uint32_t r = o.rumore;							// xorshift32 (Marsaglia)
		r ^= r << 13; r ^= r >> 17; r ^= r << 5;
		o.rumore = r;
		// bianco uniforme +-1, poi due passa-basso a un polo: y += k (x - y), k Q16
		o.rumore_1 += (int32_t)(((int64_t)(((int32_t)r >> 3) - o.rumore_1) * RUMORE_K) >> 16);
		o.rumore_2 += (int32_t)(((int64_t)(o.rumore_1 - o.rumore_2) * RUMORE_K) >> 16);
		uscita += (int32_t)(((int64_t)o.rumore_2 * p.rumore) >> 7);
	}

	uint32_t nuova = t + o.inc;
	if (nuova < t) o.sub ^= 1;							// la fase ha fatto il giro
	o.fase = nuova;
	return uscita;
}
