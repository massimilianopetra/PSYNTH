// suona_brano.cpp - suona un brano scritto in un file di testo (formato in brani/*.txt) con lo strumento
// vero (16 voci, unisono, chorus stereo, come nell'emulatore) e scrive un WAV stereo per ogni suono scelto.
//
//   suona_brano brani/bach_preludio_bwv846.txt bach 11 31 62
//      -> wav/bach_11_archi_1.wav, wav/bach_31_piano_el.wav, wav/bach_62_arpa.wav (suoni di fabbrica, suoni.h)
//   senza numeri: un suono adatto al brano per ogni banco che ne ha uno (11 15 23 31 33 36 62 81)
//   suona_brano brani/bach_preludio_bwv846.txt juno --json ../resource/juno60_all_presets_0_127.json 11 14 21
//      -> i suoni presi da un banco JSON (banchi_json.h), per confrontarli e capire come vengono generati
//
// Provvisorio, fino al lettore di file MIDI. Le note arrivano come messaggi MIDI (velocity 96) all'inizio
// del blocco di VOCE_BLOCCO campioni (1/3 di ms) piu' vicino.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "strumento.h"
#include "suoni.h"
#include "banchi_json.h"
#include "wav.h"

struct Evento { long campione; int voce; int nota; bool premi; };

static int nota_da_nome(const std::string& s)
{
	static const int base[7] = { 9, 11, 0, 2, 4, 5, 7 };	// A B C D E F G
	if (s.empty() || s[0] < 'A' || s[0] > 'G') return -1;
	int n = base[s[0] - 'A'];
	size_t i = 1;
	if (i < s.size() && s[i] == '#') { n++; i++; }
	else if (i < s.size() && s[i] == 'b') { n--; i++; }
	if (i >= s.size()) return -1;
	int ottava = atoi(s.c_str() + i);
	return (ottava + 1) * 12 + n;
}

static const int MAX_VOCI = 8;

static bool leggi_brano(const char* nome, std::vector<Evento>& ev, long& fine)
{
	FILE* f = fopen(nome, "r");
	if (!f) { printf("non trovo %s\n", nome); return false; }
	char riga[512];
	double tempo = 60;
	long t = 0;									// in campioni
	int numero = 0;
	while (fgets(riga, sizeof riga, f)) {
		numero++;
		std::vector<std::string> p;
		for (char* tok = strtok(riga, " \t\r\n"); tok; tok = strtok(nullptr, " \t\r\n")) p.push_back(tok);
		if (p.empty() || p[0][0] == '#') continue;
		long sedicesimo = (long)floor(FREQ_CAMPIONAMENTO * 60.0 / tempo / 4 + 0.5);
		long pausa = sedicesimo / 8;			// stacco tra una nota e la successiva sulla stessa voce
		if (p[0] == "tempo" && p.size() == 2) { tempo = atof(p[1].c_str()); continue; }
		if (p[0] == "arpeggio" && p.size() == 6) {
			int n[5];
			for (int k = 0; k < 5; k++) if ((n[k] = nota_da_nome(p[k + 1])) < 0) { printf("riga %d: nota %s?\n", numero, p[k + 1].c_str()); return false; }
			for (int meta = 0; meta < 2; meta++) {
				long T = t + meta * 8 * sedicesimo;
				const int schema[8] = { 0, 1, 2, 3, 4, 2, 3, 4 };	// posizione suonata in ogni sedicesimo
				for (int s = 0; s < 8; s++) {
					int v = schema[s];
					// fine: prossima volta che la stessa voce suona in questa mezza battuta, o fine mezza battuta
					int prossimo = 8;
					for (int q = s + 1; q < 8; q++) if (schema[q] == v) { prossimo = q; break; }
					ev.push_back({ T + s * sedicesimo, v, n[v], true });
					ev.push_back({ T + prossimo * sedicesimo - pausa, v, n[v], false });
				}
			}
			t += 16 * sedicesimo;
			continue;
		}
		if (p[0] == "accordo" && p.size() >= 3) {
			long durata = atol(p.back().c_str()) * 16 * sedicesimo;
			for (size_t k = 1; k + 1 < p.size() && k <= MAX_VOCI; k++) {
				int n = nota_da_nome(p[k]);
				if (n < 0) { printf("riga %d: nota %s?\n", numero, p[k].c_str()); return false; }
				ev.push_back({ t, (int)k - 1, n, true });
				ev.push_back({ t + durata - pausa, (int)k - 1, n, false });
			}
			t += durata;
			continue;
		}
		if (p[0] == "nota" && p.size() >= 4) {		// nota INIZIO FINE n1 n2 ...: secondi assoluti (brani del Juno-60)
			long da = lround(atof(p[1].c_str()) * FREQ_CAMPIONAMENTO), a = lround(atof(p[2].c_str()) * FREQ_CAMPIONAMENTO);
			if (a <= da) { printf("riga %d: fine prima dell'inizio\n", numero); return false; }
			for (size_t k = 3; k < p.size(); k++) {
				int n = nota_da_nome(p[k]);
				if (n < 0) { printf("riga %d: nota %s?\n", numero, p[k].c_str()); return false; }
				ev.push_back({ da, (int)k - 3, n, true });
				ev.push_back({ a, (int)k - 3, n, false });
			}
			if (a > t) t = a;
			continue;
		}
		if (p[0] == "durata" && p.size() == 2) {		// durata S: il brano dura almeno S secondi (piu' i 3 di coda)
			long d = lround(atof(p[1].c_str()) * FREQ_CAMPIONAMENTO);
			if (d > t) t = d;
			continue;
		}
		printf("riga %d non capita\n", numero);
		return false;
	}
	fclose(f);
	fine = t;
	// in ordine di tempo; a parita', prima i rilasci (la voce si libera prima di essere ripresa)
	std::stable_sort(ev.begin(), ev.end(), [](const Evento& a, const Evento& b) {
		return a.campione != b.campione ? a.campione < b.campione : (!a.premi && b.premi);
	});
	return true;
}

int main(int argc, char** argv)
{
	if (argc < 3) { printf("uso: suona_brano brano.txt prefisso [numeri dei suoni 11-88]\n"); return 1; }
	static Memorie mm;
	memorie_fabbrica(mm);
	int primo = 3;
	if (argc > 4 && !strcmp(argv[3], "--json")) {
		FILE* f = fopen(argv[4], "rb");
		if (!f) { printf("non trovo %s\n", argv[4]); return 1; }
		std::string t;
		char b[4096];
		for (size_t n; (n = fread(b, 1, sizeof b, f)) > 0;) t.append(b, n);
		fclose(f);
		std::string e;
		if (banco_json_importa(t, mm, e) < 0) { printf("%s: %s\n", argv[4], e.c_str()); return 1; }
		primo = 5;
	}
	std::vector<int> scelti;
	for (int a = primo; a < argc; a++) {
		int b = argv[a][0] - '1', k = argv[a][1] - '1';
		if (b < 0 || b >= NUM_BANCHI || k < 0 || k >= SUONI_PER_BANCO || argv[a][2]) { printf("suono %s? (11-88)\n", argv[a]); return 1; }
		scelti.push_back(b * SUONI_PER_BANCO + k);
	}
	if (scelti.empty()) scelti = { 0, 4, 10, 16, 18, 21, 41, 56 };
	std::vector<Evento> ev;
	long fine;
	if (!leggi_brano(argv[1], ev, fine)) return 1;
	long totale = fine + 3 * FREQ_CAMPIONAMENTO;			// 3 s di coda per i rilasci
	totale -= totale % VOCE_BLOCCO;

	for (int q : scelti) {
		SuonoFabbrica sf = { mm.m[q].nome, mm.m[q].s };
		// volume: si parte da 100 e si abbassa finche' non c'e' nessuna saturazione
		std::vector<int16_t> out;
		int volume = 100;
		uint32_t saturazioni = 0;
		for (; volume > 10; volume -= 10) {
			static Strumento st;
			strumento_inizia(st, sf.s);
			st.volume = volume;
			out.assign(2 * totale, 0);
			size_t e = 0;
			for (long n = 0; n < totale; n += VOCE_BLOCCO) {
				for (; e < ev.size() && ev[e].campione < n + VOCE_BLOCCO / 2; e++)
					strumento_midi(st, ev[e].premi ? 0x90 : 0x80, (uint8_t)ev[e].nota, ev[e].premi ? 96 : 0);
				strumento_blocco(st, &out[2 * n]);
			}
			saturazioni = st.saturazioni;
			if (saturazioni == 0) break;
		}
		// per l'ascolto: il picco a -1 dB (solo qui sul PC)
		int picco = 1;
		for (int16_t v : out) if (abs(v) > picco) picco = abs(v);
		double g = 0.891 * 32767.0 / picco;
		for (int16_t& v : out) v = (int16_t)lround(v * g);
		char nome[256];
		char minuscolo[32] = {};
		for (int k = 0; sf.nome[k] && k < 31; k++) minuscolo[k] = sf.nome[k] == ' ' || sf.nome[k] == '\'' ? '_' : (char)tolower((unsigned char)sf.nome[k]);
		char num[4]; numero_suono_testo(q, num);
		snprintf(nome, sizeof nome, "wav/%s_%s_%s.wav", argv[2], num, minuscolo);
		if (scrivi_wav(nome, out, 2, FREQ_CAMPIONAMENTO))
			printf("scritto %s (%.1f s, stereo), volume %d, picco %d su 32767%s\n", nome, totale / (double)FREQ_CAMPIONAMENTO,
				   volume, picco, saturazioni ? " - SATURA ANCORA" : "");
	}
	return 0;
}
