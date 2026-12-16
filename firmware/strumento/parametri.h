// parametri.h - i parametri del suono come li vede il pannello e come viaggiano in MIDI. Portabile.
//
// Ogni parametro ha un controllo MIDI (CC) suo: il pannello (core 1) li manda allo strumento (core 0)
// attraverso la coda, e cosi' il suono si puo' comandare anche da un programma sul PC.
// Valori: 0 ... max (max 1 = interruttore, 3 = commutatore a 4 posizioni, 127 = manopola);
// in MIDI sempre 0-127: cc = v * 127 / max, e al ritorno v = (cc * max + 63) / 127 (andata e ritorno esatti).
// I CC scelti (20-31, 102-111) sono liberi nello standard MIDI e diversi da quelli delle manopole della
// MPK mini mk3 (70-77), che nell'emulatore fanno da encoder.

#pragma once
#include <stdint.h>
#include <string.h>
#include "voce.h"

enum TipoValore : uint8_t { VAL_NUMERO, VAL_SI_NO, VAL_PWM, VAL_POLARITA, VAL_VCA };

struct Parametro {
	const char* corto;		// al massimo 5 caratteri (casella del display)
	const char* nome;		// nome intero (per la finestra tecnica e la documentazione)
	int Suono::* campo;
	uint8_t max;
	uint8_t cc;
	TipoValore tipo;
};

static const Parametro PARAMETRI[] = {
	// pagina 1: oscillatore
	{ "SEGA",  "dente di sega",              &Suono::sega,              1,   20, VAL_SI_NO },
	{ "IMPUL", "impulso",                    &Suono::impulso,           1,   21, VAL_SI_NO },
	{ "LARGH", "larghezza dell'impulso",     &Suono::larghezza,         127, 22, VAL_NUMERO },
	{ "PWM",   "larghezza mossa dall'LFO",   &Suono::larghezza_lfo,     1,   23, VAL_PWM },
	{ "SUB",   "sub-oscillatore",            &Suono::sub,               127, 24, VAL_NUMERO },
	{ "RUMOR", "rumore",                     &Suono::rumore,            127, 25, VAL_NUMERO },
	{ "VIBR",  "vibrato (LFO -> altezza)",   &Suono::vibrato,           127, 26, VAL_NUMERO },
	{ "LFO V", "velocita' dell'LFO",         &Suono::lfo_velocita,      127, 27, VAL_NUMERO },
	// pagina 2: filtri
	{ "P.ALT", "passa-alto",                 &Suono::passa_alto,        3,   28, VAL_NUMERO },
	{ "TAGLI", "taglio del passa-basso",     &Suono::taglio,            127, 29, VAL_NUMERO },
	{ "RISON", "risonanza",                  &Suono::risonanza,         127, 30, VAL_NUMERO },
	{ "INVIL", "inviluppo -> taglio",        &Suono::inviluppo_filtro,  127, 31, VAL_NUMERO },
	{ "POLAR", "polarita' dell'inviluppo",   &Suono::inviluppo_inverso, 1,  102, VAL_POLARITA },
	{ "LFO",   "LFO -> taglio",              &Suono::lfo_filtro,        127, 103, VAL_NUMERO },
	{ "TAST",  "taglio che segue la nota",   &Suono::tastiera,          127, 104, VAL_NUMERO },
	{ "LFO R", "ritardo dell'LFO",           &Suono::lfo_ritardo,       127, 105, VAL_NUMERO },
	// pagina 3: inviluppo e volume (le ultime due caselle sono suono e volume generale, vedi pannello)
	{ "ATT",   "attacco",                    &Suono::attacco,           127, 106, VAL_NUMERO },
	{ "DEC",   "decadimento",                &Suono::decadimento,       127, 107, VAL_NUMERO },
	{ "SOST",  "sostegno",                   &Suono::sostegno,          127, 108, VAL_NUMERO },
	{ "RIL",   "rilascio",                   &Suono::rilascio,          127, 109, VAL_NUMERO },
	{ "VCA",   "volume da ADSR o porta",     &Suono::vca_porta,         1,  110, VAL_VCA },
	{ "LIVEL", "livello della voce",         &Suono::livello,           127, 111, VAL_NUMERO },
};
constexpr int NUM_PARAMETRI = (int)(sizeof PARAMETRI / sizeof PARAMETRI[0]);
constexpr uint8_t CC_VOLUME = 7;			// volume generale (standard MIDI)

inline uint8_t parametro_a_cc(const Parametro& p, int v) { return (uint8_t)(v * 127 / p.max); }
inline int parametro_da_cc(const Parametro& p, int cc) { return (cc * p.max + 63) / 127; }

inline int parametro_per_cc(int cc)
{
	for (int i = 0; i < NUM_PARAMETRI; i++) if (PARAMETRI[i].cc == cc) return i;
	return -1;
}

// numero 0-999 in testo, scritto a mano (niente printf sul Pico)
inline void numero_testo(int v, char* t)
{
	int n = v < 0 ? 0 : v > 999 ? 999 : v;
	int k = 0;
	if (n >= 100) t[k++] = (char)('0' + n / 100);
	if (n >= 10) t[k++] = (char)('0' + n / 10 % 10);
	t[k++] = (char)('0' + n % 10);
	t[k] = 0;
}

// testo del valore per il display (al massimo 5 caratteri)
inline void parametro_testo(const Parametro& p, int v, char* t)
{
	static const char* pwm[2] = { "FISSA", "LFO" }, *pol[2] = { "+", "-" }, *vca[2] = { "ADSR", "PORTA" };
	switch (p.tipo) {
	case VAL_SI_NO:    strcpy(t, v ? "SI" : "NO"); break;
	case VAL_PWM:      strcpy(t, pwm[v & 1]); break;
	case VAL_POLARITA: strcpy(t, pol[v & 1]); break;
	case VAL_VCA:      strcpy(t, vca[v & 1]); break;
	default:           numero_testo(v, t); break;
	}
}
