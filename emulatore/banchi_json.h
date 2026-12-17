// banchi_json.h - importa ed esporta le 64 memorie in un file JSON nel formato "Juno-60 0-127" (lato PC:
// emulatore e strumenti; il firmware non legge JSON).
//
// Formato (quello del file dell'utente resource/juno60_all_presets_0_127.json):
//   { "bank_name": "...", "presets": [ { "id": "11", "name": "Strings 1",
//       "DCO": { "range": "16'|8'|4'", "lfo_mod", "pwm", "pwm_mode": "LFO|MAN|ENV", "pulse": bool, "saw": bool,
//                "sub", "noise" },
//       "LFO": { "rate", "delay", "trig": "AUTO" }, "HPF": 0-3,
//       "VCF": { "freq", "res", "env", "polarity": "+|-", "lfo", "kybd" },
//       "VCA": { "mode": "ENV|GATE", "level" }, "ENV": { "attack", "decay", "sustain", "release" },
//       "CHORUS": "OFF|I|II|I+II",
//       "PSYNTH": { ... } }, ... ] }                    (numeri 0-127, come i nostri parametri)
// Corrispondenze: DCO.pwm = larghezza, lfo_mod = vibrato, ENV = inviluppo del volume (e anche del filtro se
// manca PSYNTH), pulse/saw -> forma (entrambi = SEGA+IMPULSO, nessuno = NO).
// La sezione "PSYNTH" porta quello che il Juno-60 non ha (i "plus" di questo strumento):
//   "wave": "SAW|SQUARE|PULSE|TRI|SINE|SAW+PULSE|OFF", "lfo_wave": "TRI|SQUARE|SAW|RANDOM",
//   "filter_env": { "attack", "decay", "sustain", "release" }, "velocity_filter", "velocity_amp", "glide",
//   "unison": 1|2|4|8, "detune".
// Un file senza "PSYNTH" (un banco Juno puro) si legge lo stesso: i valori in piu' restano quelli di un suono
// nuovo (inviluppo del filtro = quello del volume, niente velocity, glide, unisono). Le forme che il Juno non
// ha (triangolo, seno) si esportano come "pulse" (la cosa piu' vicina) e in PSYNTH.wave esatte.
// Ogni "id" 11-88 va nella sua memoria; le memorie senza id nel file restano com'erano.

#pragma once
#include <string>
#include "memorie.h"

// legge il file e scrive nelle memorie; restituisce quante memorie ha scritto, -1 se errore (in "errore")
int banco_json_importa(const std::string& testo, Memorie& mm, std::string& errore);
// le 64 memorie in JSON (stesso formato, con la sezione PSYNTH)
std::string banco_json_esporta(const Memorie& mm, const char* nome_banco);
// il nome di un suono del file nei nostri 10 caratteri: maiuscole, via le parti tra parentesi; se e' troppo
// lungo e finisce con un numero, il numero resta ("Effect Sound 1" -> "EFFECT S 1")
void banco_json_nome(const std::string& da, char* a);
