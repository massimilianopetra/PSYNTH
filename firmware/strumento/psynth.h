// psynth.h - il firmware di PSYNTH, la parte comune a Pico ed emulatore.
//
// Due lati, come i due core del Pico:
//  - lato "core 1" (MIDI, encoder, display; nell'emulatore il thread MIDI e la finestra):
//      psynth_messaggio() mette un messaggio nella coda.
//  - lato "core 0" (audio; nell'emulatore il thread audio):
//      psynth_riempi() svuota la coda e calcola un buffer d'uscita (stereo, 16 bit).
// Lo strumento appartiene al core 0: il core 1 lo legge solo per mostrarlo (contatori, voci accese).
// Le 64 memorie sono di tutti e due (vedi memorie.h).
//
// Messaggi: quelli MIDI (nota, controlli, pitch bend) piu' il cambio di programma 0xC0 n = memoria n
// (0-63 = 11-88; i numeri piu' alti ricominciano da capo), il clock MIDI (0xF8, 0xFA, 0xFB, 0xFC) e i
// comandi del sequencer 0xF4 comando valore (sequencer.h). Le note della tastiera vanno allo strumento e
// anche al sequencer (che le registra); le note del sequencer vanno allo strumento.

#pragma once
#include <stdint.h>
#include "strumento.h"
#include "coda.h"
#include "memorie.h"
#include "sequencer.h"

struct Psynth {
	Strumento strumento;
	Coda<256> coda;
	Memorie memorie;
	Sequencer seq;					// i pattern li scrive il core 0 (registrazione, comandi); il core 1 li legge
	int suono = 0;					// numero della memoria in uso (0-63)
	uint32_t buffer_calcolati = 0;
};

void psynth_inizia(Psynth& p);
// lato core 1: un messaggio MIDI (stato, d1, d2) verso l'audio; false se la coda era piena
bool psynth_messaggio(Psynth& p, uint8_t stato, uint8_t d1, uint8_t d2);
// lato core 1: un comando del sequencer (ComandoSeq, valore 0-255)
inline bool psynth_comando_seq(Psynth& p, uint8_t comando, uint8_t valore) { return psynth_messaggio(p, 0xF4, comando, valore); }
// lato core 0: riempie "campioni" campioni stereo (multiplo di VOCE_BLOCCO), sinistro e destro alternati
void psynth_riempi(Psynth& p, int16_t* uscita, int campioni);
