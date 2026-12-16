// psynth.h - il firmware di PSYNTH, la parte comune a Pico ed emulatore.
//
// Due lati, come i due core del Pico:
//  - lato "core 1" (MIDI, encoder, display; nell'emulatore il thread MIDI e la finestra):
//      psynth_messaggio() mette un messaggio nella coda.
//  - lato "core 0" (audio; nell'emulatore il thread audio):
//      psynth_riempi() svuota la coda e calcola un buffer d'uscita (stereo, 16 bit).
// Lo strumento appartiene al core 0: il core 1 lo legge solo per mostrarlo (contatori, voci accese).
//
// Messaggi: quelli MIDI (nota, controlli, pitch bend) piu' il cambio di programma 0xC0 = suono di fabbrica.

#pragma once
#include <stdint.h>
#include "strumento.h"
#include "coda.h"
#include "suoni.h"

struct Psynth {
	Strumento strumento;
	Coda<256> coda;
	int suono = 0;					// numero del suono di fabbrica in uso
	uint32_t buffer_calcolati = 0;
};

void psynth_inizia(Psynth& p);
// lato core 1: un messaggio MIDI (stato, d1, d2) verso l'audio; false se la coda era piena
bool psynth_messaggio(Psynth& p, uint8_t stato, uint8_t d1, uint8_t d2);
// lato core 0: riempie "campioni" campioni stereo (multiplo di VOCE_BLOCCO), sinistro e destro alternati
void psynth_riempi(Psynth& p, int16_t* uscita, int campioni);
