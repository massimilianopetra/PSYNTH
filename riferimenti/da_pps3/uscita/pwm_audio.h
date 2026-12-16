/*
 * pwm_audio.h
 *
 * Parte PORTABILE dell'uscita audio (compila anche sul PC): dai campioni a 16 bit con segno ai
 * valori del registro di confronto del PWM su GP21.
 *
 * Il PWM conta da 0 a TOP: il pin sta alto per CC colpi su TOP + 1, quindi ci sono TOP + 2 livelli
 * (0 .. TOP + 1). A 252 MHz, con 4 periodi PWM per campione a ~49 716 campioni/s, TOP + 1 = 1267:
 * poco piu' di 10 bit. Gli altri bit non si perdono: il resto della quantizzazione di ogni periodo
 * passa al periodo dopo (modulazione sigma-delta del primo ordine), e la media dei 4 periodi segue
 * il campione con una precisione di 1/4 di livello; l'errore che resta e' spinto verso
 * frequenze alte, che il filtro LM358 toglie insieme alla portante del PWM (~199 kHz).
 *
 * Campione 0 = meta' scala (50%); -32768 = 10%, +32767 = 90% del periodo (fase V1, prototipo.md):
 * dopo il filtro il segnale resta tra ~0,3 e ~2,7 V, dentro i limiti dell'LM358 a 5 V (ingresso fino
 * a V+ - 2 V sull'intervallo di temperatura, uscita che vicino a 0 V assorbe pochi uA).
 */

#ifndef __PWM_AUDIO_H
#define __PWM_AUDIO_H

#include <stdint.h>

const int AUDIO_RIPETI = 4;				// periodi PWM per campione

struct SigmaDelta
{
	int32_t resto;						// frazione di livello rimasta (16 bit dopo la virgola)
	SigmaDelta() : resto(0) {}

	// n campioni -> n x AUDIO_RIPETI parole; livelli = TOP + 1; ogni valore spostato di 'shift'
	// bit (16 per il canale B del PWM: bit 31-16 del registro CC)
	void converti(const int16_t *in, int n, uint32_t *out, uint32_t livelli, int shift);
};

#endif
