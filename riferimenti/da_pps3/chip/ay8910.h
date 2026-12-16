/*
 * ay8910.h
 *
 * Suono dell'AY-3-8910 (General Instrument, datasheet in datasheet/AY-3-8910.pdf; nel datasheet i
 * registri sono numerati in ottale: R10 = 8 ... R17 = 15). Clock 1,7897725 MHz come l'MSX.
 *
 *   tono      f = clock / (16 x TP)        TP 12 bit (R0-R5), 0 vale come 1
 *   rumore    f = clock / (16 x NP)        NP 5 bit (R6), registro a scorrimento a 17 bit
 *   inviluppo una rampa di 16 gradini dura 256 x EP / clock, EP 16 bit (R11-R12), forma R13
 *   mixer     R7: bit 0-2 tono A-C spento, bit 3-5 rumore A-C spento (1 = spento)
 *   volume    R8-R10: bit 4 = segue l'inviluppo, bit 0-3 livello fisso; D/A logaritmico 0-1 V,
 *             gradini di sqrt(2) (3 dB), livello 0 = silenzio (datasheet Fig. 3)
 *
 * Uscita: un campione alla volta a 49 716 Hz con soli interi (campione_chip, ricampiona.h): mono
 * (A + B + C, come la scheda), media dei 4 o 5 tick di ogni campione (meno aliasing) e taglio della
 * continua (~5 Hz, come il condensatore d'uscita della scheda). Il Pico 2 usa campione_chip;
 * l'emulatore avanza(c), che porta i campioni a 44 100 Hz fino al ciclo c della CPU.
 */

#ifndef __AY8910_H
#define __AY8910_H

#include <stdint.h>
#include <vector>
#include "ricampiona.h"

class Ay8910
{
public:
	static const uint32_t CLOCK_X2 = 3579545;		// due volte 1,7897725 MHz (resta intero)
	static const uint32_t CAMPIONI = 44100;

	Ay8910();
	void reset();						// registri a zero, silenzio
	void scrivi(int reg, uint8_t v);	// R13 riavvia l'inviluppo, come il chip
	int32_t campione_chip();			// un campione a 49 716 Hz (un canale al massimo ~10 000)
	void allinea(uint64_t c, uint32_t hz) { rc.allinea(c, hz); }	// il prossimo campione e' quello del ciclo c
	void avanza(uint64_t c, uint32_t hz, std::vector<int16_t> &out);	// aggiunge in fondo a out
	uint64_t prossimo() const { return rc.campione; }	// indice del prossimo campione (dal ciclo 0)

private:
	uint8_t r[16];
	uint32_t conta[3];		// divisori dei toni (tick a clock / 8)
	uint8_t onda[3];		// uscita dei toni
	uint32_t conta_rum;
	uint32_t lfsr;			// rumore, 17 bit
	uint32_t conta_inv;
	int passo;				// 0-15 nella rampa
	bool sale, alterna, continua, tiene, fermo;
	int livello_fermo;
	uint32_t n_chip;		// campioni del chip calcolati (pari: 4 tick, dispari: 5)
	int32_t hp_x, hp_y;		// filtro passa-alto (taglio della continua), 16 bit dopo la virgola
	Ricampiona rc;			// solo per l'emulatore (44 100 Hz)

	void passo_tick();
	int livello_inviluppo() const;
};

#endif
