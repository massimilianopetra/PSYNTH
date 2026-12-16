/*
 * opl2.h
 *
 * Generatore FM Yamaha YM3812 (OPL2, il chip dell'AdLib e della Sound Blaster) della scheda video
 * PPS3. E' l'unico chip FM della scheda: con il modo FM a 0 suona anche le scritture del YM2413
 * (scheda_video.h). Regole del chip (tabelle logaritmiche, inviluppi, LFO, percussioni) dal
 * sorgente di ymfm di A. Giles, usato da MAME (licenza BSD-3, copia in datasheet/YM3812_ymfm_*).
 * Il codice qui e' scritto per la scheda; segue le stesse regole.
 *
 *   9 canali FM a 2 operatori (modulatore + portante), oppure 6 canali + 5 percussioni
 *   ogni operatore ha i suoi parametri; 4 forme d'onda (se il bit 5 del registro $01 e' a 1)
 *   un campione ogni 72 colpi di clock: 3 579 545 / 72 = 49 716 Hz
 *   frequenza della nota: f = F-NUM x 49 716 x 2^BLOCCO / 2^20
 *
 * Registri del chip (coppia indirizzo/dato, sulla scheda $E0/$E1 con il modo FM a 1):
 *   $01 bit 5 forme d'onda   $02 timer 1 (80 us)   $03 timer 2 (320 us)   $04 controllo dei timer
 *   $08 bit 6 NOTE-SEL       $BD profondita' di tremolo e vibrato, percussioni
 *   $20-$35 AM VIB EG KSR MULT   $40-$55 KSL TL   $60-$75 AR DR   $80-$95 SL RR   $E0-$F5 forma d'onda
 *   $A0-$A8 F-NUM bassi   $B0-$B8 KEY (bit 5), BLOCCO (3 bit), F-NUM alti (2 bit)   $C0-$C8 FB CON
 * I timer e il registro di stato li tiene la logica della scheda (scheda_video.cpp): qui solo il suono.
 */

#ifndef __OPL2_H
#define __OPL2_H

#include <stdint.h>
#include <vector>
#include "ricampiona.h"

class Opl2
{
public:
	static const uint32_t CLOCK = 3579545;
	static const uint32_t CAMPIONI = 44100;

	Opl2();
	void reset();
	void scrivi(int r, uint8_t v);		// r = registro del chip ($00-$FF)
	void allinea(uint64_t c, uint32_t hz) { rc.allinea(c, hz); }
	// Somma ai campioni gia' in out (dall'indice da) quelli del YM3812 fino al ciclo c (emulatore)
	void avanza(uint64_t c, uint32_t hz, std::vector<int16_t> &out, size_t da)
	{
		rc.avanza(c, hz, out, da, [this] { return calcola(); });
	}
	int32_t campione_chip() { return calcola(); }	// un campione a 49 716 Hz (Pico 2 e prove)

private:
	struct Operatore
	{
		uint32_t fase;			// 10.10: i 10 bit alti indicano la sinusoide
		uint16_t att;			// attenuazione dell'inviluppo, 10 bit (0,09375 dB)
		uint8_t stato;			// fase dell'inviluppo
		uint8_t tasto;			// KEY che l'inviluppo ha gia' visto
		uint8_t tasti;			// bit 0 = KEY del canale ($B0), bit 1 = KEY delle percussioni ($BD)
		// valori ricavati dai registri (ricalcolati al campione dopo ogni scrittura)
		uint32_t passo;			// passo di fase senza vibrato
		uint16_t livello;		// TL + scala di tastiera, in unita' dell'inviluppo
		uint16_t sostegno;		// livello di sostegno, in unita' dell'inviluppo
		uint8_t rate[4];		// rate a 6 bit di attacco, decadimento, sostegno, rilascio
		uint8_t forma, mult, am, pm;
		uint16_t blk_fnum;		// BLOCCO << 10 | F-NUM
	};
	struct Canale
	{
		int32_t ritorno[2];		// ultime due uscite del modulatore (retroazione e ritardo)
		int32_t ultimo;			// uscita del modulatore di questo campione
	};

	uint8_t reg[256];
	Operatore op[18];		// canale n: modulatore mod(n), portante mod(n) + 3
	Canale can[9];
	bool da_preparare;
	uint32_t eg_conta;
	uint16_t am_conta, pm_conta;
	uint8_t am;
	uint32_t rumore;		// LFSR a 23 bit delle percussioni
	Ricampiona rc;			// solo per l'emulatore (44 100 Hz)

	static int modulatore(int ch) { return ch / 3 * 6 + ch % 3; }
	int registro_op(int n) const { return n + 2 * (n / 6); }	// scostamento nei registri $20-$F5
	void prepara();
	void prepara_op(Operatore &o, int n, int ch);
	uint32_t passo_fase(const Operatore &o, int pm_lfo) const;
	void inviluppo(Operatore &o);
	void inizia_attacco(Operatore &o);
	int32_t volume(const Operatore &o, uint32_t fase) const;
	int32_t canale_normale(int ch);
	int32_t calcola();		// un campione del chip
};

#endif
