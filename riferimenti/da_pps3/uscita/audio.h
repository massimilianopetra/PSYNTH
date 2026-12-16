/*
 * audio.h
 *
 * Uscita audio sul Pico 2 (parte HARDWARE): PWM su GP21 caricato dal DMA.
 *
 * GP21 e' il canale B di una slice PWM; il canale A della stessa slice sarebbe GP20 (VSYNC), che
 * pero' ha la funzione PIO: scrivere il registro CC intero non lo tocca. Il DMA scrive CC al ritmo
 * dei giri del contatore (DREQ della slice): AUDIO_RIPETI giri per campione (pwm_audio.h).
 * Due blocchi da AUDIO_BLOCCO campioni a ping-pong: mentre il DMA ne suona uno, il core 0 riempie
 * l'altro. Il ritardo del suono e' quindi tra 1 e 2 blocchi (5-10 ms).
 */

#ifndef __AUDIO_H
#define __AUDIO_H

#include <stdint.h>

const int AUDIO_PIN = 21;
const int AUDIO_BLOCCO = 256;				// campioni per blocco

// Avvia il PWM; ritorna la frequenza di campionamento vera (Hz), vicina a 49 716
uint32_t audio_avvia(uint32_t sys_hz);

// Blocco libero da riempire (AUDIO_BLOCCO campioni), oppure 0 se entrambi sono in coda
int16_t *audio_libero();
// Il blocco dato da audio_libero() e' pieno: convertilo e mettilo in coda
void audio_pronto();

uint32_t audio_buchi();					// blocchi suonati senza essere stati riempiti in tempo

#endif
