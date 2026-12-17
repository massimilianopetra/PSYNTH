// voce.h - una voce: oscillatore -> passa-alto -> passa-basso risonante -> VCA.
// Due ADSR: uno per il filtro (e, se si vuole, per la larghezza dell'impulso), uno per il volume (oppure il
// volume segue il tasto: modo "porta"). Velocity verso taglio e volume, ottava, glide. L'LFO, unico per
// tutto lo strumento, arriva come valore gia' calcolato. Solo interi, stesso codice su PC e Pico.
//
// La voce lavora a blocchi di VOCE_BLOCCO campioni: altezza, taglio e larghezza dell'impulso si
// ricalcolano una volta per blocco (3 000 volte al secondo), il resto a ogni campione.
// Il suono ("Suono") usa valori 0-127 come le manopole del pannello (o pochi valori per i selettori).

#pragma once
#include <stdint.h>
#include "tabelle.h"
#include "oscillatore.h"
#include "filtro.h"
#include "inviluppo.h"
#include "lfo.h"

constexpr int VOCE_BLOCCO = 16;
static_assert(VOCE_BLOCCO == LFO_BLOCCO, "l'LFO e i suoi coefficienti sono calcolati per blocchi di VOCE_BLOCCO campioni");

// forma d'onda dell'oscillatore (un solo selettore); SEGA+IMPULSO = i due pulsanti del Juno accesi insieme,
// NESSUNA = oscillatore spento (restano sub e rumore, per esempio per un suono di solo rumore)
enum FormaOnda { ONDA_SEGA, ONDA_QUADRA, ONDA_IMPULSO, ONDA_TRIANGOLO, ONDA_SENO, ONDA_SEGA_IMPULSO, ONDA_NESSUNA, NUM_FORME_ONDA };
// chi muove la larghezza dell'impulso
enum SorgentePwm { PWM_FISSA, PWM_LFO, PWM_INVILUPPO };

struct Suono {
	// oscillatore
	int forma = ONDA_SEGA;		// FormaOnda
	int larghezza = 0;			// impulso: 0 = 50% ... 127 = 5% (IMPULSO e SEGA+IMPULSO)
	int pwm = PWM_FISSA;		// SorgentePwm: la larghezza va da 50% a "larghezza" con l'LFO o l'inviluppo
	int sub = 0;				// livello del sub-oscillatore 0-127
	int rumore = 0;				// livello del rumore 0-127
	int ottava = 1;				// 0 = un'ottava sotto (16'), 1 = normale (8'), 2 = un'ottava sopra (4')
	int glide = 0;				// 0 = spento, 1-127 = 10 ms - 4 s
	int livello = 100;			// livello della voce 0-127 (-20 dB ... 0 dB)
	// filtri
	int passa_alto = 0;			// 0 = spento, 1-3 = tagli crescenti
	int taglio = 127;			// taglio del passa-basso 0-127 (7,8 Hz x 2^(200/12 ottave); oltre ~88 tutto aperto)
	int risonanza = 0;			// 0-127 (127 = oscilla da solo)
	int inviluppo_filtro = 0;	// quanto l'inviluppo del filtro lo apre 0-127 (lineare, fino a 12 ottave)
	int inviluppo_inverso = 0;	// 0/1: l'inviluppo chiude il filtro invece di aprirlo
	int lfo_filtro = 0;			// profondita' LFO -> taglio 0-127 (lineare, fino a +-3 ottave)
	int tastiera = 0;			// il taglio segue la nota: 0 = no, 127 = come la nota
	int velocita_filtro = 0;	// velocity -> taglio 0-127 (fino a +-4 ottave attorno alla velocity 64)
	// inviluppo del filtro
	int f_attacco = 0, f_decadimento = 64, f_sostegno = 100, f_rilascio = 40;
	// inviluppo del volume
	int attacco = 0, decadimento = 64, sostegno = 100, rilascio = 40;
	int velocita_volume = 0;	// 0 = il volume non dipende dalla velocity, 127 = volume proporzionale
	// ENV LINK: 1 = un solo inviluppo (quello del volume) muove anche il filtro e la PWM, come il Juno-60
	// (che ha un ADSR solo); 0 = due inviluppi separati (il "plus" di PSYNTH-60). Valore di partenza 1.
	int inviluppo_unico = 1;
	int vca_porta = 0;			// 0 = volume dall'ADSR, 1 = volume acceso finche' il tasto e' premuto
	// LFO (unico, lo usa lo strumento)
	int lfo_forma = LFO_TRIANGOLO, lfo_velocita = 60, lfo_ritardo = 0;
	int vibrato = 0;			// profondita' LFO -> altezza 0-127 (lineare, fino a +-3 semitoni)
	// modo (li usa lo strumento)
	int unisono = 0;			// voci per nota: 0-3 = 1, 2, 4, 8
	int desintonia = 0;			// quanto si allontanano le voci dell'unisono 0-127 (fino a +-50 centesimi)
	int chorus = 0;				// 0 = spento, 1 = I, 2 = II, 3 = I+II
};

struct Voce {
	int nota = 60;
	int velocita = 100;			// velocity della nota 1-127
	int32_t altezza = 60 << 16;	// altezza della nota con il glide, in 1/256 di semitono * 256
	int32_t scarto = 0;			// spostamento comune (pitch bend) in 1/256 di semitono
	int32_t scarto_unisono = 0;	// spostamento di questa voce nell'unisono, in 1/256 di semitono
	int32_t guadagno = 32768;	// Q15: l'unisono abbassa ogni voce perche' la somma non cresca troppo
	int32_t passo_osc = -1;		// ultima altezza impostata (per non ricalcolare il reciproco)
	Oscillatore osc;
	PassaAlto pa;
	PassaBasso pb;
	Inviluppo env;				// volume
	Inviluppo env_f;			// filtro
	Inviluppo porta;			// modo "porta": 1 ms di salita, 2 ms di discesa, per non avere scatti
};

// tagli del passa-alto: note 42, 54, 66 (~92, 185, 370 Hz) - valori provvisori, da scegliere a orecchio
static const int32_t PASSA_ALTO_PASSO[4] = { 0, 42 * 256, 54 * 256, 66 * 256 };

// Profondita' dei cursori come Hera (fase 2, 17/12/2026; numeri in genera_tabelle.py), in 1/256 di semitono:
constexpr int32_t VIBRATO_MAX   = 3 * 256;		// DCO LFO: +-1/4 d'ottava, lineare
constexpr int32_t INV_FILTRO_MAX = 144 * 256;	// VCF ENV: +-12 ottave, lineare
constexpr int32_t LFO_FILTRO_MAX = 36 * 256;	// VCF LFO: +-3 ottave, lineare, per l'inviluppo del volume
constexpr int32_t FREQ_CORSA    = 200 * 256;	// VCF FREQ: 200 semitoni sopra 7,8 Hz (TAGLIO_ZERO)
constexpr int32_t RES_TAGLIO    = 6 * 256;		// VCF RES: alza il taglio di mezza ottava al massimo

// taglio del cursore FREQ (con lo spostamento della risonanza), prima di inviluppo, LFO e tastiera;
// lo usa anche la grafica
inline int32_t taglio_base(const Suono& s)
{
	return TAGLIO_ZERO + (s.taglio & 127) * FREQ_CORSA / 127 + (s.risonanza & 127) * RES_TAGLIO / 127;
}

// profondita' "quadratica": 0-127 -> 0-massimo, fine vicino a 0 dove l'orecchio e' piu' sensibile
inline int32_t profondita(int v, int32_t massimo)
{
	return (int32_t)((int64_t)massimo * v * v / (127 * 127));
}

inline bool voce_attiva(const Voce& v) { return v.env.stato != ENV_FERMO || v.porta.stato != ENV_FERMO; }

// da = altezza da cui parte il glide (1/256 di semitono), -1 = nessun glide (si parte dalla nota)
inline void voce_premi(Voce& v, int nota, int velocita = 100, int32_t da = -1)
{
	v.nota = nota;
	v.velocita = velocita < 1 ? 1 : velocita > 127 ? 127 : velocita;
	v.altezza = (da >= 0 ? da : nota * 256) << 8;
	inviluppo_premi(v.env);
	inviluppo_premi(v.env_f);
	inviluppo_premi(v.porta);
}

inline void voce_rilascia(Voce& v)
{
	inviluppo_rilascia(v.env);
	inviluppo_rilascia(v.env_f);
	inviluppo_rilascia(v.porta);
}

// la forma d'onda scelta -> quanto vale ogni sorgente dell'oscillatore
inline void voce_forma(OscParametri& op, int forma)
{
	op.sega = forma == ONDA_SEGA || forma == ONDA_SEGA_IMPULSO ? 128 : 0;
	op.impulso = forma == ONDA_QUADRA || forma == ONDA_IMPULSO || forma == ONDA_SEGA_IMPULSO ? 128 : 0;
	op.triangolo = forma == ONDA_TRIANGOLO ? 128 : 0;
	op.seno = forma == ONDA_SENO ? 128 : 0;
}

// Calcola VOCE_BLOCCO campioni e li SOMMA in mix (Q28). lfo = valore dell'LFO per questo blocco (Q28).
inline void voce_blocco(Voce& v, const Suono& s, int32_t lfo, int32_t* mix)
{
	if (!voce_attiva(v)) return;

	// --- una volta per blocco
	// glide: l'altezza si avvicina alla nota di una frazione fissa per blocco, ARROTONDATA (troncando, la
	// salita perdeva fino a 47/256 di semitono per strada); quando il passo diventa 0 la raggiunge
	int32_t meta = v.nota << 16;
	int32_t d = meta - v.altezza;
	int32_t passo_glide = s.glide ? (int32_t)(((int64_t)d * glide_k[s.glide & 127] + (1ll << 30)) >> 31) : d;
	v.altezza = passo_glide ? v.altezza + passo_glide : meta;
	int32_t passo = (v.altezza >> 8) + ((s.ottava < 0 ? 0 : s.ottava > 2 ? 2 : s.ottava) - 1) * 12 * 256
				  + v.scarto + v.scarto_unisono + (int32_t)(((int64_t)lfo * ((s.vibrato & 127) * VIBRATO_MAX / 127)) >> 28);
	if (passo != v.passo_osc) { osc_altezza(v.osc, passo); v.passo_osc = passo; }

	OscParametri op;
	voce_forma(op, s.forma);
	op.sub = (s.sub & 127) + ((s.sub & 127) == 127);		// 0-127 -> 0-128
	op.rumore = (s.rumore & 127) + ((s.rumore & 127) == 127);
	int32_t ef = v.env_f.livello;							// Q30
	if (s.forma == ONDA_IMPULSO || s.forma == ONDA_SEGA_IMPULSO) {
		const uint32_t STRETTO = (uint32_t)(0.45 * 4294967296.0);	// da 50% a 5%
		uint32_t riduzione = (uint32_t)((uint64_t)STRETTO * (s.larghezza & 127) / 127);
		if (s.pwm == PWM_LFO)									// l'LFO va da 0 alla riduzione scelta
			riduzione = (uint32_t)(((uint64_t)riduzione * (uint32_t)(lfo + (1 << 28))) >> 29);
		else if (s.pwm == PWM_INVILUPPO)						// l'inviluppo del filtro, da 0 alla riduzione
			riduzione = (uint32_t)(((uint64_t)riduzione * (uint32_t)(ef < 0 ? 0 : ef)) >> 30);
		op.larghezza = (1u << 31) - riduzione;
	}

	// inviluppo -> taglio lineare (+-12 ottave); LFO -> taglio lineare (+-3 ottave) moltiplicato per
	// l'inviluppo del volume (o la porta), come in Hera
	int32_t apertura = (int32_t)(((int64_t)ef * ((s.inviluppo_filtro & 127) * INV_FILTRO_MAX / 127)) >> 30);
	int32_t g_vca = s.vca_porta ? v.porta.livello : v.env.livello;		// Q30
	int32_t lfo_t = (int32_t)(((int64_t)lfo * ((s.lfo_filtro & 127) * LFO_FILTRO_MAX / 127)) >> 28);
	int32_t taglio = taglio_base(s)
				   + (s.inviluppo_inverso ? -apertura : apertura)
				   + (int32_t)(((int64_t)lfo_t * g_vca) >> 30)
				   + (v.nota - 60) * 256 * (s.tastiera & 127) / 127
				   + profondita(s.velocita_filtro, 48 * 256) * (v.velocita - 64) / 64;
	filtro_imposta(v.pb, taglio, (int32_t)((int64_t)RISONANZA_MAX * (s.risonanza & 127) / 127));
	passa_alto_imposta(v.pa, PASSA_ALTO_PASSO[s.passa_alto & 3]);
	// livello della voce (LEVEL del VCA come Hera: da -20 dB a 0 dB) x velocity x unisono, in Q15
	int32_t livello = livello_guadagno[s.livello & 127];
	int32_t gv = 32768 - (int32_t)((int64_t)(s.velocita_volume & 127) * (127 - v.velocita) * 32768 / (127 * 127));
	int32_t fattore = (int32_t)(((int64_t)livello * gv >> 15) * v.guadagno >> 15);

	// --- a ogni campione
	for (int i = 0; i < VOCE_BLOCCO; i++) {
		int32_t x = osc_campione(v.osc, op) >> 1;			// /2: margine per il passa-alto (fino a +-4)
		x = passa_alto_campione(v.pa, x);
		int32_t y = filtro_campione(v.pb, x);
		int32_t ge = inviluppo_campione(v.env);
		int32_t gp = inviluppo_campione(v.porta);
		inviluppo_campione(v.env_f);
		int32_t g = s.vca_porta ? gp : ge;
		int32_t out = (int32_t)(((int64_t)y * g) >> 30);
		mix[i] += (int32_t)(((int64_t)out * fattore) >> 15);
	}
}

// impostazioni che dipendono dal suono ma non cambiano a ogni blocco (chiamare quando il suono cambia)
inline void voce_imposta(Voce& v, const Suono& s)
{
	inviluppo_imposta(v.env, s.attacco, s.decadimento, s.sostegno, s.rilascio);
	if (s.inviluppo_unico) inviluppo_imposta(v.env_f, s.attacco, s.decadimento, s.sostegno, s.rilascio);
	else inviluppo_imposta(v.env_f, s.f_attacco, s.f_decadimento, s.f_sostegno, s.f_rilascio);
	inviluppo_imposta(v.porta, 0, 0, 127, 0);
}
