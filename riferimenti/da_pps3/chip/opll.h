/*
 * opll.h
 *
 * Generatore FM Yamaha YM2413 (OPLL, il chip di MSX-Music / FM-PAC) della scheda video PPS3.
 * Yamaha ha pubblicato solo il manuale applicativo; i dettagli interni (tabelle logaritmiche,
 * inviluppi, strumenti in ROM, rumore delle percussioni) sono quelli ricavati dalla comunita' sul
 * chip vero e riprodotti da emu2413 di M. Okazaki (licenza MIT, copia in datasheet/YM2413_emu2413_*).
 * Il codice qui e' scritto per la scheda; segue le stesse regole.
 *
 *   9 canali FM a 2 operatori (modulatore + portante), oppure 6 canali + 5 percussioni
 *   15 strumenti fissi in ROM + 1 strumento definito dall'utente (registri $00-$07)
 *   un campione ogni 72 colpi di clock: 3 579 545 / 72 = 49 716 Hz
 *   frequenza della nota: f = F-NUM x 49 716 x 2^(BLOCCO - 1) / 2^18
 *
 * Registri del chip (si scrivono con la coppia indirizzo/dato, sulla scheda $E0/$E1):
 *   $00-$07 strumento utente   $0E percussioni   $0F prova
 *   $10-$18 F-NUM bassi        $20-$28 bit 8 di F-NUM, BLOCCO (3 bit), KEY (bit 4), SUS (bit 5)
 *   $30-$38 strumento (4 bit alti) e volume (4 bit bassi, 0 = massimo)
 */

#ifndef __OPLL_H
#define __OPLL_H

#include <stdint.h>
#include <vector>

class Opll
{
public:
	static const uint32_t CLOCK = 3579545;
	static const uint32_t CAMPIONI = 44100;

	Opll();
	void reset();
	void scrivi(int r, uint8_t v);		// r = registro del chip ($00-$3F)
	void allinea(uint64_t c, uint32_t hz);
	// Somma ai campioni gia' in out (dall'indice da) quelli dell'OPLL fino al ciclo c
	void avanza(uint64_t c, uint32_t hz, std::vector<int16_t> &out, size_t da);
	int32_t campione_chip() { return calcola(); }	// per le prove: un campione a 49 716 Hz

private:
	struct Voce			// parametri di un operatore
	{
		uint8_t am, pm, eg, kr, ml, kl, tl, ws, fb, ar, dr, sl, rr;
	};
	// Campi a 32 bit (non uint8_t): sul Pico 2 il compilatore non deve rileggerli a ogni scrittura (un
	// uint8_t puo' sovrapporsi a qualsiasi dato). Ottimizzato il 14/12/2026 con campioni identici
	// (test/prova_opll_veloce.cpp contro la copia congelata in test/opll_rif/).
	struct Operatore
	{
		int tipo;				// bit 0: si comporta da portante, bit 1: percussione a un solo operatore
		int meta;				// meta' dello strumento: 0 modulatore, 1 portante (fissa: indice pari/dispari)
		int strumento;			// 0 = utente, 1-15 ROM, 16-18 percussioni
		int tieni_fase;			// la fase non riparte al KEY ON (charleston, piatto)
		const Voce *v;			// voci[strumento][meta]
		int32_t uscita[2];		// ultima e penultima uscita (retroazione)
		uint32_t fase;			// 19 bit
		uint32_t pg;			// fase in 10 bit (indice della sinusoide)
		int blk_fnum;			// BLOCCO << 9 | F-NUM
		int blocco;
		int fnum;
		int volume;				// 6 bit (volume del registro x 4)
		int key, sus;
		int stato;				// fase dell'inviluppo
		int eg;					// attenuazione dell'inviluppo, 7 bit (0,375 dB)
		int tll;				// attenuazione fissa: livello + scala di tastiera
		int rks;
		int rate_h, rate_l, shift;
		uint32_t maschera;		// (1 << shift) - 1
		const uint8_t *passi;	// PASSI_EG[rate_l]
		int richieste;			// ricalcoli da fare al prossimo campione
		// copie dalla voce e dalla frequenza, rifatte da applica() (che gira a ogni modifica)
		const uint16_t *onda;	// seno[ws]
		int am_on, fb, sl;
		int pm_on;				// vibrato: incremento da calcolare a ogni campione
		int fnum2, mult;		// (F-NUM & $1FF) x 2, MULT[ml]
		const int8_t *vib;		// vibrato[(F-NUM >> 6) & 7]
		int inc0;				// incremento della fase senza vibrato
	};

	Voce voci[19][2];		// [strumento][0 modulatore, 1 portante]
	Operatore op[18];		// canale n: modulatore 2n, portante 2n + 1
	uint8_t reg[0x40];
	uint8_t prova;
	uint8_t percussioni;
	uint32_t tasti;			// operatori con KEY ON (bit = operatore)
	uint32_t eg_conta;
	uint32_t pm_fase, am_fase;
	int am;
	uint32_t am_passo;		// am_fase >> 6 dell'ultimo calcolo di am
	uint32_t rumore;		// LFSR a 23 bit
	uint8_t rumore_corto;
	int32_t prec, ora;		// ultimi due campioni del chip (per l'interpolazione)
	uint64_t campione;		// campioni d'uscita gia' prodotti
	uint64_t tick;			// campioni del chip gia' calcolati

	// Parametri dell'operatore: la meta' dello strumento dipende dalla sua posizione, non dal tipo
	// (come emu2413, set_patch: charleston e tom usano la meta' del modulatore)
	const Voce &voce(const Operatore &o) const { return voci[o.strumento][o.meta]; }
	void voce_da_rom(int n, const uint8_t *d);
	int rate_parametro(const Operatore &o) const;
	void applica(Operatore &o);
	void inizia_inviluppo(Operatore &o);
	void inviluppo(Operatore &o, int i);
	void passo_fase(Operatore &o);
	static int lineare(uint16_t h, const Operatore &o, int am_op);
	int portante(int ch, int fm);
	int modulatore(int ch);
	void imposta_strumento(int ch, int n);
	void aggiorna_tasti();
	void aggiorna_percussioni();
	void avanza_rumore(int n);
	int32_t calcola();		// un campione del chip
};

#endif
