/*
 * tradu2413.cpp
 *
 * Registri del YM2413 tradotti nei registri del YM3812 (vedi tradu2413.h).
 */

#include <string.h>
#include "tradu2413.h"

// Letti dal chip vero dalla comunita'; le tre percussioni sono le stesse del VRC7
const uint8_t YM2413_ROM[19][8] = {
	{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 },	// 0 utente
	{ 0x71, 0x61, 0x1E, 0x17, 0xD0, 0x78, 0x00, 0x17 },	// 1 violino
	{ 0x13, 0x41, 0x1A, 0x0D, 0xD8, 0xF7, 0x23, 0x13 },	// 2 chitarra
	{ 0x13, 0x01, 0x99, 0x00, 0xF2, 0xC4, 0x21, 0x23 },	// 3 pianoforte
	{ 0x11, 0x61, 0x0E, 0x07, 0x8D, 0x64, 0x70, 0x27 },	// 4 flauto
	{ 0x32, 0x21, 0x1E, 0x06, 0xE1, 0x76, 0x01, 0x28 },	// 5 clarinetto
	{ 0x31, 0x22, 0x16, 0x05, 0xE0, 0x71, 0x00, 0x18 },	// 6 oboe
	{ 0x21, 0x61, 0x1D, 0x07, 0x82, 0x81, 0x11, 0x07 },	// 7 tromba
	{ 0x33, 0x21, 0x2D, 0x13, 0xB0, 0x70, 0x00, 0x07 },	// 8 organo
	{ 0x61, 0x61, 0x1B, 0x06, 0x64, 0x65, 0x10, 0x17 },	// 9 corno
	{ 0x41, 0x61, 0x0B, 0x18, 0x85, 0xF0, 0x81, 0x07 },	// A sintetizzatore
	{ 0x33, 0x01, 0x83, 0x11, 0xEA, 0xEF, 0x10, 0x04 },	// B clavicembalo
	{ 0x17, 0xC1, 0x24, 0x07, 0xF8, 0xF8, 0x22, 0x12 },	// C vibrafono
	{ 0x61, 0x50, 0x0C, 0x05, 0xD2, 0xF5, 0x40, 0x42 },	// D basso sintetico
	{ 0x01, 0x01, 0x55, 0x03, 0xE9, 0x90, 0x03, 0x02 },	// E contrabbasso
	{ 0x41, 0x41, 0x89, 0x03, 0xF1, 0xE4, 0xC0, 0x13 },	// F chitarra elettrica
	{ 0x01, 0x01, 0x18, 0x0F, 0xDF, 0xF8, 0x6A, 0x6D },	// cassa
	{ 0x01, 0x01, 0x00, 0x00, 0xC8, 0xD8, 0xA7, 0x68 },	// charleston (mod.) / rullante (port.)
	{ 0x05, 0x01, 0x00, 0x00, 0xF8, 0xAA, 0x59, 0x55 },	// tom (mod.) / piatto (port.)
};

void Tradu2413::memset_reg()
{
	memset(reg, 0, sizeof(reg));
}

void Tradu2413::reset(Opl2 *o)
{
	memset_reg();
	carica(reg, o);
}

void Tradu2413::carica(const uint8_t *r, Opl2 *o)
{
	if (r != reg)
		memcpy(reg, r, sizeof(reg));
	fm = o;
	if (!fm)
		return;
	fm->reset();
	memset(ombra, 0, sizeof(ombra));		// il YM3812 appena azzerato ha tutti i registri a 0
	aggiorna();
}

void Tradu2413::scrivi(int r, uint8_t v)
{
	r &= 0x3F;
	if ((r >= 0x19 && r <= 0x1F) || (r >= 0x29 && r <= 0x2F) || r >= 0x39)
		r -= 9;			// copie dei registri dei canali
	reg[r] = v;
	aggiorna();
}

// KSL: 0 = niente, 1 = 1,5 dB/ottava, 2 = 3, 3 = 6 nel YM2413; nel YM3812 1 = 3 e 2 = 1,5
static inline uint8_t ksl(uint8_t k)
{
	return (uint8_t)((k & 1) << 1 | k >> 1);
}

// Passo di rilascio (RR) di un operatore: con il tasto acceso quello dello strumento; spento, il
// modulatore si ferma (0), la portante scende con 5 (sostegno del canale), con RR (strumento tenuto,
// EG = 1) o con 7 (strumento a percussione)
static inline uint8_t rilascio(bool tasto, bool portante, bool sostegno, uint8_t r20, uint8_t rr)
{
	if (tasto)
		return rr;
	if (!portante)
		return 0;
	if (sostegno)
		return 5;
	return (r20 & 0x20) ? rr : 7;
}

void Tradu2413::immagine(uint8_t *o) const
{
	memset(o, 0, 256);
	bool ritmo = reg[0x0E] & 0x20;
	o[0x01] = 0x20;									// forme d'onda abilitate (mezza sinusoide)
	o[0xBD] = (uint8_t)(0xC0 | (ritmo ? 0x20 | (reg[0x0E] & 0x1F) : 0));	// tremolo e vibrato forti

	for (int ch = 0; ch < 9; ch++)
	{
		uint8_t r20 = reg[0x20 + ch], r30 = reg[0x30 + ch];
		bool perc = ritmo && ch >= 6;
		const uint8_t *s = perc ? YM2413_ROM[16 + ch - 6] : (r30 >> 4) ? YM2413_ROM[r30 >> 4] : reg;
		int m = ch / 3 * 8 + ch % 3, p = m + 3;		// scostamenti del modulatore e della portante

		// tasti dei due operatori: quello del canale, piu' le percussioni
		bool k = r20 & 0x10, km = k, kp = k;
		uint8_t b = reg[0x0E];
		if (perc && ch == 6) { km = km || (b & 0x10); kp = kp || (b & 0x10); }		// cassa
		if (perc && ch == 7) { km = km || (b & 0x01); kp = kp || (b & 0x08); }		// charleston, rullante
		if (perc && ch == 8) { km = km || (b & 0x04); kp = kp || (b & 0x02); }		// tom, piatto
		bool sus = r20 & 0x20;

		o[0x20 + m] = s[0];
		o[0x20 + p] = s[1];
		// livelli: modulatore dallo strumento; portante dal volume. Nelle percussioni charleston e tom
		// (modulatori dei canali 7 e 8) hanno il volume nei 4 bit alti di $37 e $38
		uint8_t tl_m = s[2] & 63;
		if (perc && ch >= 7)
			tl_m = (uint8_t)((r30 >> 4) << 2);
		o[0x40 + m] = (uint8_t)(ksl(s[2] >> 6) << 6 | tl_m);
		o[0x40 + p] = (uint8_t)(ksl(s[3] >> 6) << 6 | (r30 & 15) << 2);
		o[0x60 + m] = s[4];
		o[0x60 + p] = s[5];
		// i modulatori di charleston e tom si comportano come portanti (non si fermano)
		bool m_come_portante = perc && ch >= 7;
		o[0x80 + m] = (uint8_t)((s[6] & 0xF0) | rilascio(km, m_come_portante, sus, s[0], s[6] & 15));
		o[0x80 + p] = (uint8_t)((s[7] & 0xF0) | rilascio(kp, true, sus, s[1], s[7] & 15));
		o[0xE0 + m] = s[3] >> 3 & 1;
		o[0xE0 + p] = s[3] >> 4 & 1;
		o[0xC0 + ch] = (uint8_t)((s[3] & 7) << 1);

		uint16_t f = (uint16_t)((reg[0x10 + ch] | (r20 & 1) << 8) << 1);	// F-NUM x 2
		o[0xA0 + ch] = (uint8_t)f;
		o[0xB0 + ch] = (uint8_t)((k ? 0x20 : 0) | (r20 >> 1 & 7) << 2 | (f >> 8 & 3));
	}
}

// Scrive nel YM3812 i registri cambiati; i suoni prima dei tasti, come farebbe un programma
void Tradu2413::aggiorna()
{
	if (!fm)
		return;
	uint8_t o[256];
	immagine(o);
	for (int r = 0; r < 256; r++)
		if (o[r] != ombra[r] && !(r >= 0xB0 && r <= 0xB8) && r != 0xBD)
		{
			ombra[r] = o[r];
			fm->scrivi(r, o[r]);
		}
	for (int r = 0xB0; r <= 0xBD; r++)
		if (o[r] != ombra[r] && (r <= 0xB8 || r == 0xBD))
		{
			ombra[r] = o[r];
			fm->scrivi(r, o[r]);
		}
}
