// parametri.h - i parametri del suono come li vede il pannello e come viaggiano in MIDI. Portabile.
//
// Ogni parametro ha un controllo MIDI (CC) suo: il pannello (core 1) li manda allo strumento (core 0)
// attraverso la coda, e cosi' il suono si puo' comandare anche da un programma sul PC.
// Valori: 0 ... max (manopola 0-127 oppure selettore con pochi valori, ognuno col suo nome);
// i cursori che il Juno-60 ha sul pannello (VAL_SCALA10) si leggono sul display da 0.0 a 10.0, come la
// scala stampata sul Juno (11 tacche), ma dentro e in MIDI restano 0-127;
// in MIDI sempre 0-127: cc = v * 127 / max, e al ritorno v = (cc * max + 63) / 127 (andata e ritorno esatti).
// I CC scelti (3, 9, 14, 15, 20-31, 85-90, 102-119) sono quelli lasciati liberi dallo standard MIDI, diversi da
// quelli delle manopole della MPK mini mk3 (70-77), che nell'emulatore fanno da encoder.
// Ogni parametro sta in una pagina del pannello (1-6; la 0 e' l'elenco dei suoni) e in una casella (0-7,
// come gli encoder: 0-3 sopra, 4-7 sotto).

#pragma once
#include <stdint.h>
#include <string.h>
#include "voce.h"

enum TipoValore : uint8_t { VAL_NUMERO, VAL_SCALA10, VAL_FORMA, VAL_PWM, VAL_OTTAVA, VAL_POLARITA, VAL_VCA, VAL_LFO, VAL_UNISONO, VAL_CHORUS, VAL_LINK, VAL_TRIG };

struct Parametro {
	const char* corto;		// al massimo 5 caratteri (casella del display)
	const char* nome;		// nome intero (per la finestra tecnica e la documentazione)
	int Suono::* campo;
	uint8_t max;
	uint8_t cc;
	TipoValore tipo;
	uint8_t pagina, casella;
};

static const Parametro PARAMETRI[] = {
	// pagina 1: oscillatore
	{ "WAVE",  "forma d'onda",               &Suono::forma,             6,   20, VAL_FORMA,    1, 0 },
	{ "WIDTH", "larghezza dell'impulso",     &Suono::larghezza,         127, 21, VAL_SCALA10,   1, 1 },
	{ "PWM",   "chi muove la larghezza",     &Suono::pwm,               2,   22, VAL_PWM,      1, 2 },
	{ "SUB",   "sub-oscillatore",            &Suono::sub,               127, 23, VAL_SCALA10,   1, 3 },
	{ "NOISE", "rumore",                     &Suono::rumore,            127, 24, VAL_SCALA10,   1, 4 },
	{ "OCT",   "ottava",                     &Suono::ottava,            2,   25, VAL_OTTAVA,   1, 5 },
	{ "GLIDE", "glide (portamento)",         &Suono::glide,             127, 26, VAL_NUMERO,   1, 6 },
	{ "LEVEL", "livello della voce",         &Suono::livello,           127, 27, VAL_SCALA10,   1, 7 },
	// pagina 2: filtri
	{ "HPF",   "passa-alto",                 &Suono::passa_alto,        3,   28, VAL_NUMERO,   2, 0 },
	{ "CUTOF", "taglio del passa-basso",     &Suono::taglio,            127, 29, VAL_SCALA10,   2, 1 },
	{ "RESO",  "risonanza",                  &Suono::risonanza,         127, 30, VAL_SCALA10,   2, 2 },
	{ "ENV",   "inviluppo -> taglio",        &Suono::inviluppo_filtro,  127, 31, VAL_SCALA10,   2, 3 },
	{ "POL",   "polarita' dell'inviluppo",   &Suono::inviluppo_inverso, 1,  102, VAL_POLARITA, 2, 4 },
	{ "LFO",   "LFO -> taglio",              &Suono::lfo_filtro,        127, 103, VAL_SCALA10,  2, 5 },
	{ "KEYTR", "taglio che segue la nota",   &Suono::tastiera,          127, 104, VAL_SCALA10,  2, 6 },
	{ "VEL",   "velocity -> taglio",         &Suono::velocita_filtro,   127, 105, VAL_NUMERO,  2, 7 },
	// pagina 3: inviluppo del filtro
	{ "ATT",   "attacco (filtro)",           &Suono::f_attacco,         127, 106, VAL_SCALA10,  3, 0 },
	{ "DEC",   "decadimento (filtro)",       &Suono::f_decadimento,     127, 107, VAL_SCALA10,  3, 1 },
	{ "SUS",   "sostegno (filtro)",          &Suono::f_sostegno,        127, 108, VAL_SCALA10,  3, 2 },
	{ "REL",   "rilascio (filtro)",          &Suono::f_rilascio,        127, 109, VAL_SCALA10,  3, 3 },
	// pagina 4: inviluppo del volume
	{ "ATT",   "attacco (volume)",           &Suono::attacco,           127, 110, VAL_SCALA10,  4, 0 },
	{ "DEC",   "decadimento (volume)",       &Suono::decadimento,       127, 111, VAL_SCALA10,  4, 1 },
	{ "SUS",   "sostegno (volume)",          &Suono::sostegno,          127, 112, VAL_SCALA10,  4, 2 },
	{ "REL",   "rilascio (volume)",          &Suono::rilascio,          127, 113, VAL_SCALA10,  4, 3 },
	{ "VEL",   "velocity -> volume",         &Suono::velocita_volume,   127, 114, VAL_NUMERO,  4, 4 },
	{ "VCA",   "volume da ADSR o porta",     &Suono::vca_porta,         1,  115, VAL_VCA,      4, 5 },
	// pagina 5: LFO
	{ "WAVE",  "forma dell'LFO",             &Suono::lfo_forma,         3,  116, VAL_LFO,      5, 0 },
	{ "RATE",  "velocita' dell'LFO",         &Suono::lfo_velocita,      127, 117, VAL_SCALA10,  5, 1 },
	{ "DELAY", "ritardo dell'LFO",           &Suono::lfo_ritardo,       127, 118, VAL_SCALA10,  5, 2 },
	{ "VIBR",  "vibrato (LFO -> altezza)",   &Suono::vibrato,           127, 119, VAL_SCALA10,  5, 3 },
	// pagina 6: modo (la casella 3 e' il volume generale, vedi pannello)
	{ "UNISN", "voci per nota (unisono)",    &Suono::unisono,           3,   85, VAL_UNISONO,  6, 0 },
	{ "DETUN", "desintonia dell'unisono",    &Suono::desintonia,        127,  86, VAL_NUMERO,  6, 1 },
	{ "CHORU", "chorus",                     &Suono::chorus,            3,   87, VAL_CHORUS,   6, 2 },
	// in fondo alla tabella (le memorie salvate prima restano leggibili): pagina 3, casella 4
	{ "LINK",  "un solo inviluppo (ENV LINK)", &Suono::inviluppo_unico, 1,   88, VAL_LINK,     3, 4 },
	{ "TRIG",  "LFO TRIG (AUTO / MAN)",      &Suono::lfo_manuale,       1,   89, VAL_TRIG,     5, 4 },
};
constexpr int NUM_PARAMETRI = (int)(sizeof PARAMETRI / sizeof PARAMETRI[0]);
constexpr uint8_t CC_VOLUME = 7;			// volume generale (standard MIDI)
constexpr int PAGINA_MODO = 6, CASELLA_DEL_VOLUME = 3;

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

// 0-127 -> "0.0" ... "10.0" (decimi arrotondati: 0 -> 0.0, 64 -> 5.0, 127 -> 10.0)
inline void scala10_testo(int v, char* t)
{
	int d = ((v < 0 ? 0 : v > 127 ? 127 : v) * 100 + 63) / 127;
	int k = 0;
	if (d >= 100) t[k++] = '1';
	t[k++] = (char)('0' + d / 10 % 10);
	t[k++] = '.';
	t[k++] = (char)('0' + d % 10);
	t[k] = 0;
}

// testo del valore per il display (al massimo 5 caratteri; le scritte del display sono in inglese)
inline void parametro_testo(const Parametro& p, int v, char* t)
{
	static const char* forma[7] = { "SAW", "SQUAR", "PULSE", "TRI", "SINE", "S+PUL", "OFF" };
	static const char* pwm[3] = { "MAN", "LFO", "ENV" }, *ottava[3] = { "16'", "8'", "4'" };
	static const char* pol[2] = { "+", "-" }, *vca[2] = { "ADSR", "GATE" };
	static const char* lfo[4] = { "TRI", "SQUAR", "SAW", "RAND" }, *uni[4] = { "1", "2", "4", "8" };
	static const char* cho[4] = { "OFF", "I", "II", "I+II" }, *link[2] = { "OFF", "ON" };
	static const char* trig[2] = { "AUTO", "MAN" };
	int i = v < 0 ? 0 : v;
	switch (p.tipo) {
	case VAL_FORMA:    strcpy(t, forma[i > 6 ? 6 : i]); break;
	case VAL_PWM:      strcpy(t, pwm[i > 2 ? 2 : i]); break;
	case VAL_OTTAVA:   strcpy(t, ottava[i > 2 ? 2 : i]); break;
	case VAL_POLARITA: strcpy(t, pol[i & 1]); break;
	case VAL_VCA:      strcpy(t, vca[i & 1]); break;
	case VAL_LFO:      strcpy(t, lfo[i & 3]); break;
	case VAL_UNISONO:  strcpy(t, uni[i & 3]); break;
	case VAL_CHORUS:   strcpy(t, cho[i & 3]); break;
	case VAL_LINK:     strcpy(t, link[i & 1]); break;
	case VAL_TRIG:     strcpy(t, trig[i & 1]); break;
	case VAL_SCALA10:  scala10_testo(v, t); break;
	default:           numero_testo(v, t); break;
	}
}
