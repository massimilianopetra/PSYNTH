// strumento.h - lo strumento: 16 voci, assegnazione delle note, messaggi MIDI, LFO comune, miscela.
// Codice portabile (PC e Pico), solo interi. Lo usa il "core audio" (core 0 del Pico, thread audio
// dell'emulatore): i messaggi MIDI arrivano da un altro core/thread attraverso la coda (coda.h) e si
// applicano all'inizio del blocco, cosi' l'audio resta l'orologio di tutto.

#pragma once
#include <stdint.h>
#include "voce.h"

constexpr int NUM_VOCI = 16;
constexpr int BEND_SEMITONI = 2;			// escursione del pitch bend

struct Strumento {
	Suono suono;
	Voce voci[NUM_VOCI];
	Lfo lfo;
	uint32_t eta[NUM_VOCI];			// "orologio" dell'ultima pressione / rilascio, per scegliere chi rubare
	bool premuta[NUM_VOCI];			// il tasto della voce e' giu'
	bool tenuta[NUM_VOCI];			// rilasciata col pedale abbassato: si rilascera' quando sale il pedale
	uint32_t orologio = 0;
	bool pedale = false;
	int32_t bend = 0;				// in unita' di altezza (1/256 di semitono)
	int modulazione = 0;			// rotella / joystick di modulazione 0-127: aggiunge vibrato
	int volume = 100;				// volume generale 0-127
	// contatori (si vedono nella finestra tecnica / dal tasto 'i' del firmware)
	uint32_t note_rubate = 0;
	uint32_t saturazioni = 0;		// campioni d'uscita tagliati perche' troppo forti
};

void strumento_inizia(Strumento& s, const Suono& suono);
void strumento_cambia_suono(Strumento& s, const Suono& suono);
// un messaggio MIDI completo (stato + 2 dati); il canale e' ignorato: lo strumento ascolta tutti i canali
void strumento_midi(Strumento& s, uint8_t stato, uint8_t d1, uint8_t d2);
// VOCE_BLOCCO campioni stereo a 16 bit (sinistro, destro alternati)
void strumento_blocco(Strumento& s, int16_t* uscita);
int strumento_voci_attive(const Strumento& s);
