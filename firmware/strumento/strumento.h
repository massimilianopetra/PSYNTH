// strumento.h - lo strumento MULTITIMBRICO: 16 voci in comune fra 8 parti (le tracce del sequencer), ognuna
// con il suo suono, il suo LFO, pitch bend, modulazione, pedale, glide e volume. Assegnazione delle note
// (anche in unisono: 1, 2, 4 o 8 voci per nota, un po' scordate tra loro), messaggi MIDI, miscela e chorus
// stereo su 3 "bus" (I, II, I+II: ogni parte manda le sue voci a quello del suo suono).
// Codice portabile (PC e Pico), solo interi. Lo usa il "core audio" (core 0 del Pico, thread audio
// dell'emulatore): i messaggi MIDI arrivano da un altro core/thread attraverso la coda (coda.h) e si
// applicano all'inizio del blocco, cosi' l'audio resta l'orologio di tutto.
//
// Canale MIDI -> parte: canali 1-8 = parti 1-8 (dentro: canale & 7; i canali 9-16 ripetono le parti 1-8).
// Con una parte sola (tutto sul canale 1) i campioni sono identici allo strumento di prima (prova contro la
// copia congelata strumenti/congelato/strumento_v1). Le voci sono di tutti: oltre 16 note si ruba la piu'
// vecchia, di qualunque parte (utente, 18/12/2026: "sta a me non esagerare").

#pragma once
#include <stdint.h>
#include "voce.h"
#include "chorus.h"

constexpr int NUM_VOCI = 16;
constexpr int NUM_PARTI = 8;
constexpr int BEND_SEMITONI = 2;			// escursione del pitch bend
constexpr uint8_t CC_VOLUME_PARTE = 11;		// volume della parte (Expression): 100 = 0 dB, legge quadratica
constexpr int VOLUME_PARTE_UNO = 100;

struct Parte {
	Suono suono;
	Lfo lfo;
	int ultima_nota = -1;			// da dove parte il glide (-1 = nessuna nota ancora)
	bool pedale = false;
	int32_t bend = 0;				// in unita' di altezza (1/256 di semitono)
	int modulazione = 0;			// rotella / joystick di modulazione 0-127: aggiunge vibrato
	int volume = VOLUME_PARTE_UNO;	// volume della parte 0-127 (CC 11)
};

struct Strumento {
	Parte parti[NUM_PARTI];
	Voce voci[NUM_VOCI];
	Chorus chorus[NUM_MODI_CHORUS - 1];	// un chorus per modo (I, II, I+II); il modo spento va diritto
	uint32_t chorus_zeri[NUM_MODI_CHORUS - 1];	// campioni nulli di fila entrati in ogni chorus
	uint8_t parte[NUM_VOCI];		// la parte a cui appartiene la voce (il suo suono)
	uint8_t unisono_n[NUM_VOCI];	// quante voci suonano la stessa nota con questa (1, 2, 4, 8)
	uint8_t unisono_k[NUM_VOCI];	// posizione della voce nel gruppo (0 ... n-1): decide la desintonia
	uint32_t eta[NUM_VOCI];			// "orologio" dell'ultima pressione / rilascio, per scegliere chi rubare
	bool premuta[NUM_VOCI];			// il tasto della voce e' giu'
	bool tenuta[NUM_VOCI];			// rilasciata col pedale abbassato: si rilascera' quando sale il pedale
	uint32_t orologio = 0;
	int volume = 100;				// volume generale 0-127 (CC 7, da qualunque canale)
	// contatori (si vedono nella finestra tecnica / dal tasto 'i' del firmware)
	uint32_t note_rubate = 0;
	uint32_t saturazioni = 0;		// campioni d'uscita tagliati perche' troppo forti
};

// tutte le parti con lo stesso suono
void strumento_inizia(Strumento& s, const Suono& suono);
void strumento_cambia_suono(Strumento& s, int parte, const Suono& suono);
// un messaggio MIDI completo (stato + 2 dati); il canale sceglie la parte
void strumento_midi(Strumento& s, uint8_t stato, uint8_t d1, uint8_t d2);
// VOCE_BLOCCO campioni stereo a 16 bit (sinistro, destro alternati)
void strumento_blocco(Strumento& s, int16_t* uscita);
// spostamento (1/256 di semitono) della voce k di n nell'unisono: simmetrico, fino a +-50 centesimi
int32_t unisono_scarto(int k, int n, int desintonia);
constexpr int32_t UNISONO_GUADAGNO[4] = { 32768, 23170, 16384, 11585 };	// 1 / radice di n, Q15
int strumento_voci_attive(const Strumento& s);
// guadagno Q15 del volume di una parte: (v / 100)^2 (100 -> 32768 esatto)
inline int32_t volume_parte_guadagno(int v) { v &= 127; return (int32_t)(32768 * v * v / (VOLUME_PARTE_UNO * VOLUME_PARTE_UNO)); }
