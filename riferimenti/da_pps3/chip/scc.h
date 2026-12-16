/*
 * scc.h
 *
 * Generatore Konami SCC (K051649 / SCC+ K052539) della scheda video PPS3. Konami non ha mai
 * pubblicato un datasheet: il comportamento e' quello documentato dalla comunita' MSX e
 * riprodotto da MAME (src/devices/sound/k051649.cpp, copia in datasheet/K051649_mame.cpp).
 *
 *   5 canali, forma d'onda di 32 campioni a 8 bit con segno (sulla scheda 5 forme indipendenti,
 *   come l'SCC+; per l'SCC originale la forma del canale 4 vale anche per il 5)
 *   periodo P a 12 bit: un passo nella forma d'onda ogni P + 1 colpi di clock,
 *   f = 3 579 545 / (32 x (P + 1)); con P < 9 il canale e' fermo
 *   volume a 4 bit, lineare; un bit per canale accende o spegne l'uscita
 *
 * Registri della scheda (selezione in +0, dato in +1, vedi scheda_video.h):
 *   $20-$29 periodi (canale n: $20 + 2(n-1) byte basso, + 1 i 4 bit alti)
 *   $2A-$2E volumi, $2F canali accesi (bit 0-4), $40-$DF forme d'onda (canale n da $40 + 32(n-1))
 */

#ifndef __SCC_H
#define __SCC_H

#include <stdint.h>
#include <vector>
#include "ricampiona.h"

class Scc
{
public:
	static const uint32_t CLOCK = 3579545;
	static const uint32_t CAMPIONI = 44100;

	Scc();
	void reset();
	void scrivi(int sel, uint8_t v);		// sel = registro della scheda ($20-$2F, $40-$DF)
	// Un campione a 49 716 Hz (72 colpi di clock), soli interi (ricampiona.h); un canale al
	// massimo (127 x 15) vale ~4760, come nell'uscita della scheda
	int32_t campione_chip();
	void allinea(uint64_t c, uint32_t hz) { rc.allinea(c, hz); }
	// Somma ai campioni gia' in out (dall'indice da) quelli dell'SCC fino al ciclo c (emulatore)
	void avanza(uint64_t c, uint32_t hz, std::vector<int16_t> &out, size_t da)
	{
		rc.avanza(c, hz, out, da, [this] { return campione_chip(); });
	}

private:
	int8_t onda[5][32];
	uint16_t periodo[5];
	uint8_t volume[5];
	uint8_t accesi;
	uint32_t conta[5];		// colpi di clock dall'ultimo passo
	uint8_t pos[5];			// posizione nella forma d'onda
	Ricampiona rc;			// solo per l'emulatore (44 100 Hz)
};

#endif
