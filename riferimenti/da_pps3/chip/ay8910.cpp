/*
 * ay8910.cpp
 *
 * AY-3-8910 (vedi ay8910.h). Base dei tempi: un tick ogni 8 periodi del clock.
 *   tono:      l'onda cambia ogni TP tick (periodo completo 16 x TP clock)
 *   rumore:    il registro scorre ogni 2 x NP tick (clock / 16 / NP)
 *   inviluppo: un gradino ogni 2 x EP tick (16 x EP clock): 16 gradini = 256 x EP clock
 */

#include <string.h>
#include "ay8910.h"

// D/A: 3 dB per gradino, 15 = 1 V = 65536 (2^((i - 15) / 2) x 65536, arrotondato); 0 = silenzio
static const int32_t VOLUME[16] = { 0, 512, 724, 1024, 1448, 2048, 2896, 4096, 5793, 8192, 11585,
	16384, 23170, 32768, 46341, 65536 };

// Passa-alto a circa 5 Hz: y = 0,99937 x (y + x - x_prec) a 49 716 Hz, in 1/65536
static const int64_t HP = 65495;

Ay8910::Ay8910()
{
	n_chip = 0;
	hp_x = hp_y = 0;
	reset();
}

void Ay8910::reset()
{
	memset(r, 0, sizeof(r));
	memset(conta, 0, sizeof(conta));
	memset(onda, 0, sizeof(onda));
	conta_rum = 0;
	lfsr = 1;
	conta_inv = 0;
	passo = 0;
	sale = alterna = continua = tiene = false;
	fermo = true;			// dopo il reset l'inviluppo sta a 0
	livello_fermo = 0;
}

void Ay8910::scrivi(int reg, uint8_t v)
{
	if (reg < 0 || reg > 15)
		return;
	r[reg] = v;
	if (reg == 13)		// nuova forma: la rampa riparte dall'inizio
	{
		continua = v & 8;
		sale = v & 4;
		alterna = v & 2;
		tiene = v & 1;
		passo = 0;
		conta_inv = 0;
		fermo = false;
	}
}

int Ay8910::livello_inviluppo() const
{
	if (fermo)
		return livello_fermo;
	return sale ? passo : 15 - passo;
}

void Ay8910::passo_tick()
{
	for (int ch = 0; ch < 3; ch++)
	{
		uint32_t tp = r[ch * 2] | (r[ch * 2 + 1] & 0x0F) << 8;
		if (tp == 0)
			tp = 1;
		if (++conta[ch] >= tp)
		{
			conta[ch] = 0;
			onda[ch] ^= 1;
		}
	}

	uint32_t np = r[6] & 0x1F;
	if (np == 0)
		np = 1;
	if (++conta_rum >= 2 * np)
	{
		conta_rum = 0;
		uint32_t b = (lfsr ^ (lfsr >> 3)) & 1;		// 17 bit, prese 0 e 3
		lfsr = (lfsr >> 1) | (b << 16);
	}

	uint32_t ep = r[11] | r[12] << 8;
	if (ep == 0)
		ep = 1;
	if (!fermo && ++conta_inv >= 2 * ep)
	{
		conta_inv = 0;
		if (++passo == 16)		// fine della rampa
		{
			if (!continua)
			{
				fermo = true;		// forme 00xx e 01xx: poi silenzio
				livello_fermo = 0;
			}
			else if (tiene)
			{
				fermo = true;		// resta sull'ultimo valore, o sul suo opposto se alterna
				livello_fermo = (sale != alterna) ? 15 : 0;
			}
			else
			{
				passo = 0;
				if (alterna)
					sale = !sale;
			}
		}
	}
}

// Un campione a 49 716 Hz = 72 colpi a 3 579 545 Hz = 36 colpi del clock dell'AY = 4,5 tick
// (clock / 8): 4 e 5 tick alternati
int32_t Ay8910::campione_chip()
{
	int n = (n_chip++ & 1) ? 5 : 4;
	int32_t somma = 0;
	for (int k = 0; k < n; k++)
	{
		passo_tick();
		int rum = lfsr & 1;
		for (int ch = 0; ch < 3; ch++)
		{
			bool t = onda[ch] || (r[7] & (1 << ch));
			bool z = rum || (r[7] & (8 << ch));
			if (t && z)
			{
				uint8_t a = r[8 + ch];
				somma += VOLUME[(a & 0x10) ? livello_inviluppo() : (a & 0x0F)];
			}
		}
	}
	int32_t x = somma / (3 * n);					// 0 - 65536: media dei tre canali
	// divisione (tronca verso lo zero), non >> 16 (verso meno infinito): con >> il filtro si
	// fermerebbe su un valore negativo e il silenzio non tornerebbe a zero
	hp_y = (int32_t)((int64_t)(hp_y + x - hp_x) * HP / 65536);
	hp_x = x;
	return (int32_t)((int64_t)hp_y * 30000 / 65536);
}

void Ay8910::avanza(uint64_t c, uint32_t hz, std::vector<int16_t> &out)
{
	rc.avanza(c, hz, out, out.size(), [this] { return campione_chip(); });
}
