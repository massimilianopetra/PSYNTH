// suona_sequencer.cpp - prova d'ascolto del sequencer MULTITRACCIA: il firmware intero (psynth: coda,
// sequencer, strumento multitimbrico, chorus) suona la song 1 di fabbrica (La minore, 112 BPM, 32 passi) come
// la suonerebbe una persona dal pannello: le tracce si accendono una alla volta (entrano alla battuta dopo),
// poi sulla traccia 5 (17 BRASS) si chiede la registrazione (una battuta di attesa col click) e si registra
// dal vivo una melodia suonata "da umano" (un po' prima e un po'
// dopo il tempo), che il sequencer aggiunge e risuona sul passo giusto insieme alle altre; alla fine le
// tracce escono a gruppi e il sequencer si ferma da solo.
//   cd strumenti && ./build/suona_sequencer.exe     -> wav/sequencer/psynth_song.wav
// I comandi arrivano dalla coda come dal pannello; qui si sa in anticipo in quale blocco cade ogni tick
// (stesso conto del sequencer) per suonare la melodia al momento giusto.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "psynth.h"
#include "wav.h"

static const int BPM = 112;

// blocco (da 0) in cui cade il tick j dopo la partenza (la partenza e' nel blocco 0 con il tick 0)
static long blocco_del_tick(long j)
{
	uint64_t per = seq_periodo(BPM);
	uint64_t serve = (uint64_t)j * per;					// Q16 campioni dalla partenza
	uint64_t b16 = (uint64_t)VOCE_BLOCCO << 16;
	return (long)((serve + b16 - 1) / b16);
}

struct Azione { long campione; uint8_t st, d1, d2; };

int main()
{
	std::vector<Azione> az;
	auto passo = [](double p) { return blocco_del_tick(lround(p * SEQ_TICK_PASSO)) * VOCE_BLOCCO; };
	auto battuta = [&](double b) { return passo(b * SEQ_PASSI_BATTUTA); };
	auto cmd = [&](long t, uint8_t c, uint8_t v) { az.push_back({ t, 0xF4, c, v }); };
	// tracce della song 1: 1 archi (11 STRINGS 1), 2 arpeggio (21 PIANO 1), 3 accordi (82 STAB), 4 basso
	// (31 BASS 1), 5 melodia (17 BRASS, vuota). Il volume di ogni traccia come dalla pagina MIX
	const int VOLUME[5] = { 85, 88, 80, 100, 92 };
	for (int t = 0; t < 5; t++) { cmd(0, SC_SCEGLI, (uint8_t)t); cmd(0, SC_VOLUME, (uint8_t)VOLUME[t]); }
	cmd(0, SC_TRACCIA, 3);								// a fermo: il basso parte subito
	cmd(battuta(1.5), SC_TRACCIA, 1);					// l'arpeggio entra alla battuta 3
	cmd(battuta(3.5), SC_TRACCIA, 2);					// gli accordi alla 5
	cmd(battuta(5.5), SC_TRACCIA, 0);					// gli archi alla 7
	cmd(battuta(6.5), SC_SCEGLI, 4);					// la tastiera sulla traccia 5
	cmd(battuta(6.5), SC_REGISTRA, 1);					// finisce la battuta 7, la 8 e' l'attesa (col click),
														// registra dalla battuta 9 (un giro = 2 battute)
	// la melodia "a mano" sul giro delle battute 9-10: passo, nota, durata in passi, scarto in campioni
	// (un passo = 6429 campioni); gli accordi sotto: La- Fa Do Sol, 8 passi ciascuno
	struct M { double passo; int nota; double durata; int scarto; };
	const M melodia[] = {
		{ 0, 76, 3.5, 600 }, { 4, 72, 1.5, -800 }, { 6, 74, 1.5, 300 }, { 8, 72, 3.5, -500 }, { 12, 69, 3, 900 },
		{ 16, 67, 2.5, -300 }, { 20, 72, 1.5, 500 }, { 22, 76, 1.5, -700 }, { 24, 74, 6, 200 },
	};
	const double giro = 8 * SEQ_PASSI_BATTUTA;
	for (const M& m : melodia) {
		long da = passo(giro + m.passo) + m.scarto, a = passo(giro + m.passo + m.durata);
		az.push_back({ da, 0x90, (uint8_t)m.nota, 100 });
		az.push_back({ a, 0x80, (uint8_t)m.nota, 0 });
	}
	cmd(battuta(10.5), SC_REGISTRA, 0);					// basta un giro: la traccia 5 continua a suonare
	cmd(battuta(13.5), SC_TRACCIA, 1);					// escono arpeggio e accordi alla battuta 15
	cmd(battuta(13.5), SC_TRACCIA, 2);
	cmd(battuta(15.5), SC_TRACCIA, 0);					// e il resto alla 17: il sequencer si ferma da solo
	cmd(battuta(15.5), SC_TRACCIA, 3);
	cmd(battuta(15.5), SC_TRACCIA, 4);
	long totale = battuta(16) + 4 * FREQ_CAMPIONAMENTO;
	totale -= totale % VOCE_BLOCCO;
	std::stable_sort(az.begin(), az.end(), [](const Azione& x, const Azione& y) { return x.campione < y.campione; });

	std::vector<int16_t> out;
	int volume = 100;
	uint32_t saturazioni = 0;
	long fermo = -1;
	static Psynth p;
	for (; volume > 10; volume -= 5) {
		psynth_inizia(p);
		p.strumento.volume = volume;
		out.assign(2 * totale, 0);
		size_t e = 0;
		fermo = -1;
		for (long n = 0; n < totale; n += VOCE_BLOCCO) {
			for (; e < az.size() && az[e].campione < n + VOCE_BLOCCO; e++) psynth_messaggio(p, az[e].st, az[e].d1, az[e].d2);
			psynth_riempi(p, &out[2 * n], VOCE_BLOCCO);
			if (fermo < 0 && n > 0 && p.seq.stato == SEQ_FERMO) fermo = n;
		}
		saturazioni = p.strumento.saturazioni;
		if (saturazioni == 0) break;
	}
	printf("melodia registrata sulla traccia 5 (passo: nota durata in tick):");
	for (int k = 0; k < SEQ_PASSI; k++)
		for (const NotaSeq& n : seq_song(p.seq).traccia[4].passo[k]) if (n.velocity) printf(" %d:%d/%d", k + 1, n.nota, n.durata);
	printf("\nsequencer fermo da solo a %.2f s (battuta 17 = %.2f s); note perse %u, rubate %u, coda persa %u\n",
		   fermo / (double)FREQ_CAMPIONAMENTO, battuta(16) / (double)FREQ_CAMPIONAMENTO, p.seq.note_perse, p.strumento.note_rubate, p.coda.persi.load());
	int picco = 1;
	for (int16_t v : out) if (abs(v) > picco) picco = abs(v);
	double g = 0.891 * 32767.0 / picco;
	for (int16_t& v : out) v = (int16_t)lround(v * g);
	const char* nome = "wav/sequencer/psynth_song.wav";
	if (!scrivi_wav(nome, out, 2, FREQ_CAMPIONAMENTO)) { printf("non riesco a scrivere %s\n", nome); return 1; }
	printf("scritto %s (%.1f s, stereo), volume %d, picco %d%s\n", nome, totale / (double)FREQ_CAMPIONAMENTO, volume, picco, saturazioni ? " - SATURA ANCORA" : "");
	return 0;
}
