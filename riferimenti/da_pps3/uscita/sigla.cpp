/*
 * sigla.cpp
 *
 * Sigla d'avvio (vedi sigla.h). Solo interi e tabelle costanti, come i chip.
 */
#include "sigla.h"

namespace {

const uint32_t BATTITO = 6463;			// 0,13 s a 49 716 Hz
const int GUADAGNO = 2;					// tre-quattro canali insieme restano sotto 32767

// Note: F-NUMBER | BLOCCO << 10 (F-NUMBER = f x 2^(20 - blocco) / 49 716, errore sotto 1 cent)
enum : uint16_t {
	DO3 = 690 | 2 << 10, DO4 = 690 | 3 << 10,
	SOL4 = 517 | 4 << 10, DO5 = 690 | 4 << 10, MI5 = 869 | 4 << 10,
	SOL5 = 517 | 5 << 10, DO6 = 690 | 5 << 10,
	SPENTA = 0
};

struct Evento { uint16_t battito8; uint8_t canale; uint16_t nota; };	// battito8 = ottavi di battito

// Canale 0 melodia, 1 basso, 2 e 3 armonia dell'accordo finale
const Evento PARTITURA[] = {
	{  0, 1, DO3 },
	{  0, 0, SOL4 }, {  7, 0, SPENTA },
	{  8, 0, DO5 },  { 15, 0, SPENTA },
	{ 16, 0, MI5 },  { 23, 0, SPENTA },
	{ 24, 0, SOL5 }, { 31, 0, SPENTA }, { 31, 1, SPENTA },
	{ 32, 0, DO6 }, { 32, 2, MI5 }, { 32, 3, SOL5 }, { 32, 1, DO4 },
	{ 80, 0, SPENTA }, { 80, 2, SPENTA }, { 80, 3, SPENTA }, { 80, 1, SPENTA },
};
const int EVENTI = sizeof(PARTITURA) / sizeof(PARTITURA[0]);
const uint32_t FINE = 120 * BATTITO / 8;		// fine della coda di rilascio

// Operatori (modulatore, portante) dei canali 0-3: posizioni dei registri $20-$95, $E0
const uint8_t OP_MOD[4] = { 0x00, 0x01, 0x02, 0x08 };

// Timbri: $20 (AM VIB EGT KSR MULT), $40 (KSL TL), $60 (AR DR), $80 (SL RR), $E0 forma, per modulatore e portante;
// poi $C0 (retroazione, connessione)
struct Timbro { uint8_t m20, m40, m60, m80, mE0, p20, p40, p60, p80, pE0, c0; };
const Timbro CAMPANA = { 0x22, 0x1E, 0xF3, 0x35, 0, 0x21, 0x00, 0xF2, 0x26, 0, 0x0A };	// melodia e armonia
const Timbro BASSO   = { 0x21, 0x22, 0xF4, 0x55, 0, 0x21, 0x04, 0xF3, 0x46, 0, 0x04 };

void prepara(Opl2 &fm, int canale, const Timbro &t)
{
	int m = OP_MOD[canale], p = m + 3;
	fm.scrivi(0x20 + m, t.m20); fm.scrivi(0x40 + m, t.m40); fm.scrivi(0x60 + m, t.m60);
	fm.scrivi(0x80 + m, t.m80); fm.scrivi(0xE0 + m, t.mE0);
	fm.scrivi(0x20 + p, t.p20); fm.scrivi(0x40 + p, t.p40); fm.scrivi(0x60 + p, t.p60);
	fm.scrivi(0x80 + p, t.p80); fm.scrivi(0xE0 + p, t.pE0);
	fm.scrivi(0xC0 + canale, t.c0);
}

}

void Sigla::avvia()
{
	fm.reset();
	fm.scrivi(0x01, 0x20);					// forme d'onda abilitate
	prepara(fm, 0, CAMPANA);
	prepara(fm, 1, BASSO);
	prepara(fm, 2, CAMPANA);
	prepara(fm, 3, CAMPANA);
	fm.scrivi(0x40 + OP_MOD[2] + 3, 0x08);	// armonia (portanti dei canali 2 e 3) un po' piu' piano
	fm.scrivi(0x40 + OP_MOD[3] + 3, 0x08);
	t = 0;
	prossimo = 0;
	attiva_ = true;
}

int32_t Sigla::campione()
{
	if (!attiva_)
		return 0;
	while (prossimo < EVENTI && PARTITURA[prossimo].battito8 * BATTITO / 8 <= t)
	{
		const Evento &e = PARTITURA[prossimo++];
		fm.scrivi(0xB0 + e.canale, 0);		// rilascio (o nota ribattuta)
		if (e.nota != SPENTA)
		{
			fm.scrivi(0xA0 + e.canale, (uint8_t)(e.nota & 0xFF));
			fm.scrivi(0xB0 + e.canale, (uint8_t)(0x20 | (e.nota >> 10) << 2 | (e.nota >> 8 & 3)));
		}
	}
	int32_t s = fm.campione_chip() * GUADAGNO;
	if (++t >= FINE)
		attiva_ = false;
	return s;
}
