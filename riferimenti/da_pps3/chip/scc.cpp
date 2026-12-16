/*
 * scc.cpp
 *
 * Konami SCC (vedi scc.h). Ogni campione (49 716 Hz, 72 colpi di clock) e' la media esatta dei
 * valori della forma d'onda nei colpi che cadono nel campione (meno aliasing sulle note acute).
 * Soli interi: lo stesso codice gira nel Pico 2.
 */

#include <string.h>
#include "scc.h"

Scc::Scc()
{
	reset();
}

void Scc::reset()
{
	memset(onda, 0, sizeof(onda));
	memset(periodo, 0, sizeof(periodo));
	memset(volume, 0, sizeof(volume));
	memset(conta, 0, sizeof(conta));
	memset(pos, 0, sizeof(pos));
	accesi = 0;
}

void Scc::scrivi(int sel, uint8_t v)
{
	if (sel >= 0x20 && sel <= 0x29)
	{
		int ch = (sel - 0x20) >> 1;
		if (sel & 1)
			periodo[ch] = (periodo[ch] & 0x0FF) | (v & 0x0F) << 8;
		else
			periodo[ch] = (periodo[ch] & 0xF00) | v;
	}
	else if (sel >= 0x2A && sel <= 0x2E)
		volume[sel - 0x2A] = v & 0x0F;
	else if (sel == 0x2F)
		accesi = v & 0x1F;
	else if (sel >= 0x40 && sel <= 0xDF)
		onda[(sel - 0x40) >> 5][(sel - 0x40) & 31] = (int8_t)v;
}

int32_t Scc::campione_chip()
{
	const uint32_t n = 72;			// colpi di clock in un campione
	int32_t somma = 0;
	for (int ch = 0; ch < 5; ch++)
	{
		uint32_t p = periodo[ch];
		if (p < 9)		// canale fermo: tiene la posizione
			continue;
		int32_t acc = 0;
		uint32_t resto = n;
		while (resto)
		{
			uint32_t passo = p + 1 - conta[ch];
			if (passo > resto)
				passo = resto;
			acc += onda[ch][pos[ch]] * (int32_t)passo;
			conta[ch] += passo;
			resto -= passo;
			if (conta[ch] > p)
			{
				conta[ch] = 0;
				pos[ch] = (pos[ch] + 1) & 31;
			}
		}
		if (accesi & (1 << ch))
			somma += acc * volume[ch];
	}
	// media sui 72 colpi, x 2,5: un canale al massimo (127 x 15) vale come un canale dell'AY al massimo
	return somma * 5 / (int32_t)(2 * n);
}
