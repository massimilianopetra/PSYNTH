/*
 * tradu2413.h
 *
 * Modo FM 0 della scheda video: il programma scrive i registri del YM2413 (OPLL), il suono lo fa il
 * generatore del YM3812 (opl2.h), l'unico chip FM della scheda. Il YM2413 e' nato come YM3812
 * ridotto (stesso motore a due operatori, stessa frequenza di calcolo), quindi ogni suo registro ha
 * un corrispondente:
 *
 *   strumento (ROM o utente $00-$07)  -> $20/$40/$60/$80/$E0 dei due operatori e $C0 del canale
 *     AM VIB EG KSR MULT, AR DR, SL RR: stessi bit
 *     KSL: stessi valori, ma i codici di 1,5 e 3 dB/ottava sono scambiati (1 <-> 2)
 *     mezza sinusoide del modulatore / della portante -> forma d'onda 1 ($01 bit 5 acceso)
 *     retroazione -> FB di $C0; collegamento sempre FM (CON = 0)
 *   volume (16 livelli da 3 dB)       -> livello della portante: volume x 4 (passi da 0,75 dB)
 *   F-NUM (9 bit), blocco             -> F-NUM x 2 (10 bit), stesso blocco: stessa frequenza
 *   KEY ($20-$28 bit 4)               -> KEY ($B0-$B8 bit 5)
 *   percussioni ($0E)                 -> $BD (stessi bit); strumenti 16-18 della ROM sui canali 6-8,
 *     volumi di charleston, rullante, tom e piatto -> livelli dei rispettivi operatori
 *   tremolo e vibrato                 -> profondita' "forti" del YM3812 ($BD bit 7 e 6): le stesse
 *
 * Il rilascio del YM2413 e' diverso: a nota spenta la portante scende con il passo 7 se lo strumento
 * e' "a percussione" (EG = 0), con il passo 5 se il canale ha il sostegno (bit 5 di $20-$28), con RR
 * solo se lo strumento e' "tenuto"; il modulatore invece si ferma. La traduzione lo ottiene cambiando
 * RR nell'istante del KEY OFF (e rimettendolo al KEY ON).
 *
 * Restano diversi: il breve smorzamento che il YM2413 fa prima di ogni nota, il convertitore d'uscita
 * (il YM2413 ha 9 bit, il YM3014 del YM3812 una virgola mobile) e i registri di prova ($0F).
 *
 * Funzionamento: la classe tiene la copia dei registri del YM2413 e, a ogni scrittura, ricava
 * l'immagine completa dei registri del YM3812 e scrive al generatore solo quelli cambiati.
 * Solo interi, tabelle costanti: la stessa nell'emulatore e nel firmware del Pico 2.
 */

#ifndef __TRADU2413_H
#define __TRADU2413_H

#include <stdint.h>
#include "opl2.h"

// Strumenti in ROM del YM2413 nel formato dei registri $00-$07 (0 = quello del programma; 16-18 le
// percussioni: cassa; charleston + rullante; tom + piatto)
extern const uint8_t YM2413_ROM[19][8];

class Tradu2413
{
public:
	uint8_t reg[64];			// registri del YM2413 (dopo le copie: $19-$1F = $10-$16 ecc.)

	Tradu2413() : fm(0) { memset_reg(); }
	// Registri del YM2413 a zero; con o != 0 azzera il YM3812 e lo prepara per il modo YM2413
	// (o = 0: traduzione spenta, ad esempio nel modo YM3812)
	void reset(Opl2 *o);
	// Registri del YM2413 dati (64 byte, gia' senza copie), poi come reset (stato salvato)
	void carica(const uint8_t *r, Opl2 *o);
	void scrivi(int r, uint8_t v);		// r = registro del YM2413 ($00-$3F)
	Opl2 *collegato() const { return fm; }

	// Immagine dei registri del YM3812 che corrisponde ai registri del YM2413 (per le prove)
	void immagine(uint8_t *opl) const;

private:
	Opl2 *fm;
	uint8_t ombra[256];			// registri gia' scritti nel YM3812
	void memset_reg();
	void aggiorna();
};

#endif
