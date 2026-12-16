// voce.h - una voce "stile Juno": oscillatore -> passa-alto -> passa-basso risonante -> VCA.
// Un solo ADSR comanda filtro e volume (oppure il volume segue il tasto: modo "porta"); l'LFO, unico per
// tutto lo strumento, arriva come valore gia' calcolato. Solo interi, stesso codice su PC e Pico.
//
// La voce lavora a blocchi di VOCE_BLOCCO campioni: altezza, taglio e larghezza dell'impulso si
// ricalcolano una volta per blocco (3 000 volte al secondo), il resto a ogni campione.
// Il suono ("Suono") usa valori 0-127 come le manopole del pannello.

#pragma once
#include <stdint.h>
#include "tabelle.h"
#include "oscillatore.h"
#include "filtro.h"
#include "inviluppo.h"
#include "lfo.h"

constexpr int VOCE_BLOCCO = 16;

struct Suono {
	// oscillatore
	int sega = 1;				// 0/1
	int impulso = 0;			// 0/1
	int sub = 0;				// livello del sub-oscillatore 0-127
	int rumore = 0;				// livello del rumore 0-127
	int larghezza = 0;			// 0 = quadra (50%) ... 127 = impulso stretto (5%)
	int larghezza_lfo = 0;		// 0 = larghezza fissa, 1 = l'LFO la fa variare (PWM) fino a "larghezza"
	int vibrato = 0;			// profondita' LFO -> altezza 0-127 (fino a +-12 semitoni)
	// filtri
	int passa_alto = 0;			// 0 = spento, 1-3 = tagli crescenti
	int taglio = 127;			// taglio del passa-basso 0-127 (8 Hz - 21 kHz)
	int risonanza = 0;			// 0-127 (127 = oscilla da solo)
	int inviluppo_filtro = 0;	// quanto l'inviluppo apre il filtro 0-127 (fino a 8 ottave)
	int inviluppo_inverso = 0;	// 0/1: l'inviluppo chiude il filtro invece di aprirlo
	int lfo_filtro = 0;			// profondita' LFO -> taglio 0-127 (fino a +-2 ottave)
	int tastiera = 0;			// il taglio segue la nota: 0 = no, 127 = come la nota
	// volume
	int vca_porta = 0;			// 0 = volume dall'ADSR, 1 = volume acceso finche' il tasto e' premuto
	int livello = 100;			// 0-127
	// inviluppo
	int attacco = 0, decadimento = 64, sostegno = 100, rilascio = 40;
	// LFO (unico, lo usa chi lo calcola)
	int lfo_velocita = 60, lfo_ritardo = 0;
};

struct Voce {
	int nota = 60;
	int32_t scarto = 0;			// spostamento dell'altezza (pitch bend) in 1/256 di semitono
	int32_t passo_osc = -1;		// ultima altezza impostata (per non ricalcolare il reciproco)
	Oscillatore osc;
	PassaAlto pa;
	PassaBasso pb;
	Inviluppo env;
	Inviluppo porta;			// modo "porta": 1 ms di salita, 2 ms di discesa, per non avere scatti
};

// tagli del passa-alto: note 42, 54, 66 (~92, 185, 370 Hz) - valori provvisori, da scegliere a orecchio
static const int32_t PASSA_ALTO_PASSO[4] = { 0, 42 * 256, 54 * 256, 66 * 256 };

// profondita' "quadratica": 0-127 -> 0-massimo, fine vicino a 0 dove l'orecchio e' piu' sensibile
inline int32_t profondita(int v, int32_t massimo)
{
	return (int32_t)((int64_t)massimo * v * v / (127 * 127));
}

inline bool voce_attiva(const Voce& v) { return v.env.stato != ENV_FERMO || v.porta.stato != ENV_FERMO; }

inline void voce_premi(Voce& v, int nota)
{
	v.nota = nota;
	inviluppo_premi(v.env);
	inviluppo_premi(v.porta);
}

inline void voce_rilascia(Voce& v)
{
	inviluppo_rilascia(v.env);
	inviluppo_rilascia(v.porta);
}

// Calcola VOCE_BLOCCO campioni e li SOMMA in mix (Q28). lfo = valore dell'LFO per questo blocco (Q28).
inline void voce_blocco(Voce& v, const Suono& s, int32_t lfo, int32_t* mix)
{
	if (!voce_attiva(v)) return;

	// --- una volta per blocco
	int32_t passo = v.nota * 256 + v.scarto + (int32_t)(((int64_t)lfo * profondita(s.vibrato, 12 * 256)) >> 28);
	if (passo != v.passo_osc) { osc_altezza(v.osc, passo); v.passo_osc = passo; }

	OscParametri op;
	op.sega = s.sega ? 128 : 0;
	op.impulso = s.impulso ? 128 : 0;
	op.sub = (s.sub & 127) + ((s.sub & 127) == 127);		// 0-127 -> 0-128
	op.rumore = (s.rumore & 127) + ((s.rumore & 127) == 127);
	const uint32_t STRETTO = (uint32_t)(0.45 * 4294967296.0);	// da 50% a 5%
	uint32_t riduzione = (uint32_t)((uint64_t)STRETTO * (s.larghezza & 127) / 127);
	if (s.larghezza_lfo)										// l'LFO va da 0 alla riduzione scelta
		riduzione = (uint32_t)(((uint64_t)riduzione * (uint32_t)(lfo + (1 << 28))) >> 29);
	op.larghezza = (1u << 31) - riduzione;

	int32_t e = v.env.livello;								// Q30
	int32_t apertura = (int32_t)(((int64_t)e * profondita(s.inviluppo_filtro, 96 * 256)) >> 30);
	int32_t taglio = (s.taglio & 127) * FILTRO_PASSO_MAX / 127
				   + (s.inviluppo_inverso ? -apertura : apertura)
				   + (int32_t)(((int64_t)lfo * profondita(s.lfo_filtro, 24 * 256)) >> 28)
				   + (v.nota - 60) * 256 * (s.tastiera & 127) / 127;
	filtro_imposta(v.pb, taglio, (int32_t)((int64_t)RISONANZA_MAX * (s.risonanza & 127) / 127));
	passa_alto_imposta(v.pa, PASSA_ALTO_PASSO[s.passa_alto & 3]);
	int32_t livello = (s.livello & 127) + ((s.livello & 127) == 127);	// 0-128

	// --- a ogni campione
	for (int i = 0; i < VOCE_BLOCCO; i++) {
		int32_t x = osc_campione(v.osc, op) >> 1;			// /2: margine per il passa-alto (fino a +-4)
		x = passa_alto_campione(v.pa, x);
		int32_t y = filtro_campione(v.pb, x);
		int32_t ge = inviluppo_campione(v.env);
		int32_t gp = inviluppo_campione(v.porta);
		int32_t g = s.vca_porta ? gp : ge;
		int32_t out = (int32_t)(((int64_t)y * g) >> 30);
		mix[i] += (int32_t)(((int64_t)out * livello) >> 7);
	}
}

// impostazioni che dipendono dal suono ma non cambiano a ogni blocco (chiamare quando il suono cambia)
inline void voce_imposta(Voce& v, const Suono& s)
{
	inviluppo_imposta(v.env, s.attacco, s.decadimento, s.sostegno, s.rilascio);
	inviluppo_imposta(v.porta, 0, 0, 127, 0);
}
