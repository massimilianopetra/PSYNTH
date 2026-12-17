// prova_json.cpp - import/export dei banchi JSON (formato Juno-60 0-127 + sezione PSYNTH).
//   prova_json [file.json]  -> uscita 0 = bene (con le copie mutate di prova_json.sh deve fallire)
// Con un file (es. resource/juno60_all_presets_0_127.json) lo importa anche e stampa i suoni letti.

#include <cstdio>
#include <cstring>
#include <string>
#include "banchi_json.h"

static int errori = 0;
#define CONTROLLA(cond, ...) do { if (!(cond)) { if (errori < 8) { printf("  ERRORE: "); printf(__VA_ARGS__); printf("\n"); } errori++; } } while (0)

static bool uguali(const Suono& a, const Suono& b)
{
	for (const Parametro& p : PARAMETRI) if (a.*p.campo != b.*p.campo) return false;
	return true;
}

static uint32_t caso = 99;
static int a_caso(int n) { caso = caso * 1664525u + 1013904223u; return (int)((caso >> 8) % (uint32_t)n); }

// due suoni scritti come nel file dell'utente (senza PSYNTH) e uno con la sezione PSYNTH
static const char* PROVA = R"J({ "bank_name": "prova", "presets": [
 { "id": "11", "name": "Strings 1",
   "DCO": { "range": "8'", "lfo_mod": 3, "pwm": 64, "pwm_mode": "LFO", "pulse": true, "saw": true, "sub": 38, "noise": 0 },
   "LFO": { "rate": 57, "delay": 38, "trig": "AUTO" }, "HPF": 1,
   "VCF": { "freq": 83, "res": 19, "env": 38, "polarity": "+", "lfo": 5, "kybd": 64 },
   "VCA": { "mode": "ENV", "level": 89 }, "ENV": { "attack": 57, "decay": 76, "sustain": 102, "release": 64 }, "CHORUS": "I" },
 { "id": "26", "name": "Axel F Lead (Harold Faltermeyer)",
   "DCO": { "range": "16'", "lfo_mod": 0, "pwm": 0, "pwm_mode": "MAN", "pulse": true, "saw": false, "sub": 200, "noise": -4 },
   "LFO": { "rate": 13, "delay": 0 }, "HPF": 9,
   "VCF": { "freq": 40.6, "res": 125, "env": 0, "polarity": "-", "lfo": 0, "kybd": 127 },
   "VCA": { "mode": "GATE", "level": 108 }, "ENV": { "attack": 0, "decay": 0, "sustain": 127, "release": 13 }, "CHORUS": "I+II" },
 { "id": "88", "name": "x", "DCO": { "pulse": false, "saw": false },
   "PSYNTH": { "wave": "SINE", "lfo_wave": "RANDOM", "filter_env": { "attack": 1, "decay": 2, "sustain": 3, "release": 4 },
               "velocity_filter": 5, "velocity_amp": 6, "glide": 7, "unison": 4, "detune": 8 } } ] })J";

int main(int argc, char** argv)
{
	static Memorie mm, mm2;
	std::string e;
	// lettura di un banco "Juno puro"
	memorie_fabbrica(mm);
	CONTROLLA(banco_json_importa(PROVA, mm, e) == 3, "import: %s", e.c_str());
	const Suono& a = mm.m[0].s;
	CONTROLLA(a.forma == ONDA_SEGA_IMPULSO && a.larghezza == 64 && a.pwm == PWM_LFO && a.sub == 38 && a.vibrato == 3 && a.ottava == 1, "11: oscillatore");
	CONTROLLA(a.lfo_velocita == 57 && a.lfo_ritardo == 38 && a.passa_alto == 1 && a.taglio == 83 && a.risonanza == 19, "11: LFO e filtri");
	CONTROLLA(a.inviluppo_filtro == 38 && a.inviluppo_inverso == 0 && a.lfo_filtro == 5 && a.tastiera == 64 && a.livello == 89 && a.vca_porta == 0, "11: filtro e VCA");
	CONTROLLA(a.attacco == 57 && a.decadimento == 76 && a.sostegno == 102 && a.rilascio == 64 && a.f_attacco == 57 && a.f_rilascio == 64, "11: inviluppi");
	CONTROLLA(a.chorus == 1 && a.glide == 0 && a.unisono == 0 && a.velocita_volume == 0 && !strcmp(mm.m[0].nome, "STRINGS 1"), "11: chorus, plus, nome '%s'", mm.m[0].nome);
	const Suono& b = mm.m[13].s;
	CONTROLLA(b.forma == ONDA_IMPULSO && b.pwm == PWM_FISSA && b.ottava == 0 && b.sub == 127 && b.rumore == 0 && b.passa_alto == 3, "26: oscillatore e limiti");
	CONTROLLA(b.taglio == 41 && b.inviluppo_inverso == 1 && b.vca_porta == 1 && b.chorus == 3 && b.lfo_velocita == 13, "26: filtro, VCA, chorus");
	CONTROLLA(!strcmp(mm.m[13].nome, "AXEL F LEA"), "26: nome '%s'", mm.m[13].nome);
	char nome[LUNGO_NOME + 1];
	banco_json_nome("Percussive Sound 12", nome); CONTROLLA(!strcmp(nome, "PERCUSS 12"), "nome con numero: '%s'", nome);
	banco_json_nome("  (solo parentesi) ", nome); CONTROLLA(!strcmp(nome, "NO NAME"), "nome vuoto: '%s'", nome);
	const Suono& c = mm.m[63].s;
	CONTROLLA(c.forma == ONDA_SENO && c.lfo_forma == LFO_CASUALE && c.f_attacco == 1 && c.f_decadimento == 2 && c.f_sostegno == 3 && c.f_rilascio == 4, "88: PSYNTH forma e inviluppo filtro");
	CONTROLLA(c.inviluppo_unico == 0, "88: PSYNTH senza env_link e inviluppi diversi -> ENV LINK deve essere spento");
	CONTROLLA(mm.m[0].s.inviluppo_unico == 1, "11: banco Juno -> ENV LINK deve essere acceso");
	{	// env_link scritto nel file vince; senza, acceso se i due inviluppi sono uguali
		Memorie m3; memorie_fabbrica(m3); std::string e3;
		const char* t = R"({ "presets": [ { "id": "11", "name": "A", "ENV": { "attack": 5, "decay": 6, "sustain": 7, "release": 8 },
			"PSYNTH": { "env_link": false, "filter_env": { "attack": 5, "decay": 6, "sustain": 7, "release": 8 } } },
			{ "id": "12", "name": "B", "ENV": { "attack": 5, "decay": 6, "sustain": 7, "release": 8 },
			"PSYNTH": { "filter_env": { "attack": 5, "decay": 6, "sustain": 7, "release": 8 } } } ] })";
		CONTROLLA(banco_json_importa(t, m3, e3) == 2 && m3.m[0].s.inviluppo_unico == 0 && m3.m[1].s.inviluppo_unico == 1, "env_link: %d %d", m3.m[0].s.inviluppo_unico, m3.m[1].s.inviluppo_unico);
	}
	CONTROLLA(c.velocita_filtro == 5 && c.velocita_volume == 6 && c.glide == 7 && c.unisono == 2 && c.desintonia == 8 && !strcmp(mm.m[63].nome, "X"), "88: PSYNTH plus");
	CONTROLLA(uguali(mm.m[1].s, suono_fabbrica(1).s) && !strcmp(mm.m[1].nome, suono_fabbrica(1).nome), "12 (non nel file) cambiato");
	// file guasti: errore e memorie non toccate
	memorie_fabbrica(mm2);
	for (const char* t : { "{ \"presets\": [ { \"id\": \"11\", \"name\": \"A\" } ", "{ \"bank\": 1 }", "{ \"presets\": [ { \"id\": \"19\" } ] }",
						   "{ \"presets\": [ { \"id\": \"11\" }, { \"name\": \"senza id\" } ] }" }) {
		CONTROLLA(banco_json_importa(t, mm2, e) < 0, "file guasto accettato: %s", t);
		CONTROLLA(uguali(mm2.m[0].s, suono_fabbrica(0).s) && !strcmp(mm2.m[0].nome, suono_fabbrica(0).nome), "file guasto ha cambiato le memorie: %s", t);
	}
	// andata e ritorno: 64 suoni a caso con nomi diversi -> JSON -> uguali
	for (int n = 0; n < NUM_SUONI; n++) {
		for (const Parametro& p : PARAMETRI) mm.m[n].s.*p.campo = a_caso(p.max + 1);
		snprintf(mm.m[n].nome, sizeof mm.m[n].nome, "P%d-X.'/+%d", n, a_caso(10));
	}
	memorie_fabbrica(mm2);
	std::string j = banco_json_esporta(mm, "prova");
	CONTROLLA(banco_json_importa(j, mm2, e) == NUM_SUONI, "export -> import: %s", e.c_str());
	for (int n = 0; n < NUM_SUONI; n++)
		CONTROLLA(uguali(mm.m[n].s, mm2.m[n].s) && !strcmp(mm.m[n].nome, mm2.m[n].nome), "memoria %d diversa dopo export e import ('%s' / '%s')", n, mm.m[n].nome, mm2.m[n].nome);
	// la sola parte Juno (senza PSYNTH) deve bastare per i suoni che un Juno sa fare
	for (int n = 0; n < NUM_SUONI; n++) {
		Suono& q = mm.m[n].s;
		const int forme[4] = { ONDA_SEGA, ONDA_IMPULSO, ONDA_SEGA_IMPULSO, ONDA_NESSUNA };
		q.forma = forme[n % 4];
		q.lfo_forma = LFO_TRIANGOLO; q.velocita_filtro = q.velocita_volume = q.glide = q.unisono = q.desintonia = 0;
		q.f_attacco = q.attacco; q.f_decadimento = q.decadimento; q.f_sostegno = q.sostegno; q.f_rilascio = q.rilascio;
		q.inviluppo_unico = 1;											// il Juno ha un ADSR solo
	}
	std::string juno = banco_json_esporta(mm, "prova");
	for (size_t i; (i = juno.find(",\n      \"PSYNTH\"")) != std::string::npos;) juno.erase(i, juno.find("\n    }", i) - i);
	CONTROLLA(juno.find("PSYNTH\"") == std::string::npos && juno.find("velocity") == std::string::npos, "sezioni PSYNTH non tolte");
	memorie_fabbrica(mm2);
	CONTROLLA(banco_json_importa(juno, mm2, e) == NUM_SUONI, "parte Juno: %s", e.c_str());
	for (int n = 0; n < NUM_SUONI; n++) CONTROLLA(uguali(mm.m[n].s, mm2.m[n].s), "memoria %d: la sola parte Juno non basta", n);
	printf("JSON: banco Juno (corrispondenze, limiti, nomi), sezione PSYNTH, file guasti, andata e ritorno di 64 suoni\n");
	// un file vero (facoltativo)
	if (argc > 1) {
		FILE* f = fopen(argv[1], "rb");
		std::string t;
		char buf[4096];
		for (size_t n; f && (n = fread(buf, 1, sizeof buf, f)) > 0;) t.append(buf, n);
		if (f) fclose(f);
		memorie_fabbrica(mm);
		e.clear();
		int n = banco_json_importa(t, mm, e);
		printf("%s: %d suoni letti %s\n", argv[1], n, e.c_str());
		for (int k = 0; k < NUM_SUONI && n > 0; k++) { char id[4]; numero_suono_testo(k, id); printf("%s %-10s%s", id, mm.m[k].nome, k % 8 == 7 ? "\n" : "  "); }
	}
	if (errori) { printf("FALLITA: %d errori\n", errori); return 1; }
	printf("TUTTO BENE\n");
	return 0;
}
