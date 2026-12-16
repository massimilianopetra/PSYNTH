// suona_brano.cpp - suona un brano scritto in un file di testo (formato in brani/*.txt) con le voci del
// motore e scrive un WAV per ognuno dei suoni di prova.
//
//   suona_brano brani/bach_preludio_bwv846.txt bach
//      -> wav/bach_1_pluck.wav, wav/bach_2_archi.wav, wav/bach_3_clavi.wav (suoni di fabbrica, suoni.h)
//
// Provvisorio, fino al lettore di file MIDI e all'assegnazione delle 16 voci: ogni posizione
// dell'arpeggio ha la sua voce (cosi' le note tenute continuano a suonare mentre le altre cambiano).
// Gli eventi cadono all'inizio del blocco di VOCE_BLOCCO campioni (1/3 di ms) piu' vicino.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "voce.h"
#include "suoni.h"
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
	if (argc < 3) { printf("uso: suona_brano brano.txt prefisso\n"); return 1; }
	std::vector<Evento> ev;
	long fine;
	if (!leggi_brano(argv[1], ev, fine)) return 1;
	long totale = fine + 3 * FREQ_CAMPIONAMENTO;			// 3 s di coda per i rilasci
	totale -= totale % VOCE_BLOCCO;

	for (int q = 0; q < NUM_SUONI; q++) {
		SuonoFabbrica sf = suono_fabbrica(q);
		const Suono& s = sf.s;
		Voce voci[MAX_VOCI];
		for (auto& v : voci) voce_imposta(v, s);
		Lfo lfo; lfo_imposta(lfo, s.lfo_velocita, s.lfo_ritardo); lfo_riparti(lfo);
		std::vector<int32_t> mix(totale, 0);
		size_t e = 0;
		for (long n = 0; n < totale; n += VOCE_BLOCCO) {
			for (; e < ev.size() && ev[e].campione < n + VOCE_BLOCCO / 2; e++) {
				if (ev[e].premi) voce_premi(voci[ev[e].voce], ev[e].nota);
				else voce_rilascia(voci[ev[e].voce]);
			}
			int32_t l = lfo_blocco(lfo, VOCE_BLOCCO);
			for (auto& v : voci) voce_blocco(v, s, l, &mix[n]);
		}
		// volume per l'ascolto: il picco a -1 dB (solo qui sul PC; il guadagno dello strumento verra' dopo)
		char nome[256];
		char minuscolo[32] = {};
		for (int k = 0; sf.nome[k] && k < 31; k++) minuscolo[k] = (char)tolower((unsigned char)sf.nome[k]);
		snprintf(nome, sizeof nome, "wav/%s_%d_%s.wav", argv[2], q + 1, minuscolo);
		int32_t picco = scrivi_wav_normalizzato(nome, mix, FREQ_CAMPIONAMENTO);
		if (picco)
			printf("scritto %s (%.1f s), picco della miscela %.2f (Q28 = 1,0)\n", nome,
				   totale / (double)FREQ_CAMPIONAMENTO, picco / (double)(1 << 28));
	}
	return 0;
}
