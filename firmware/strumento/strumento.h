// strumento.h - lo strumento: 16 voci, assegnazione delle note (anche in unisono: 1, 2, 4 o 8 voci per nota,
// un po' scordate tra loro), glide dall'ultima nota, messaggi MIDI, LFO comune, miscela e chorus stereo.
// Codice portabile (PC e Pico), solo interi. Lo usa il "core audio" (core 0 del Pico, thread audio
// dell'emulatore): i messaggi MIDI arrivano da un altro core/thread attraverso la coda (coda.h) e si
// applicano all'inizio del blocco, cosi' l'audio resta l'orologio di tutto.

#pragma once
#include <stdint.h>
#include "voce.h"
#include "chorus.h"

constexpr int NUM_VOCI = 16;
constexpr int BEND_SEMITONI = 2;			// escursione del pitch bend

struct Strumento {
	Suono suono;
	Voce voci[NUM_VOCI];
	Lfo lfo;
	Chorus chorus;
	uint8_t unisono_n[NUM_VOCI];	// quante voci suonano la stessa nota con questa (1, 2, 4, 8)
	uint8_t unisono_k[NUM_VOCI];	// posizione della voce nel gruppo (0 ... n-1): decide la desintonia
	int ultima_nota = -1;			// da dove parte il glide (-1 = nessuna nota ancora)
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
// spostamento (1/256 di semitono) della voce k di n nell'unisono: simmetrico, fino a +-50 centesimi
int32_t unisono_scarto(int k, int n, int desintonia);
constexpr int32_t UNISONO_GUADAGNO[4] = { 32768, 23170, 16384, 11585 };	// 1 / radice di n, Q15
int strumento_voci_attive(const Strumento& s);
