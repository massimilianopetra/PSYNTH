// suona_sequencer.cpp - prova d'ascolto del mini sequencer: il firmware intero (psynth: coda, sequencer,
// strumento, chorus) suona i quattro pattern di fabbrica nostri a 112 BPM, cambiando pattern a fine giro e
// suono insieme, poi registra in tempo reale una melodia suonata "da umano" (un po' prima e un po' dopo il
// tempo) e la risuona sul passo giusto.
//   cd strumenti && ./build/suona_sequencer.exe     -> wav/sequencer/psynth_sequencer_demo.wav
// I comandi arrivano dalla coda come dal pannello; il tempo lo conta il sequencer: qui si sa in anticipo in
// quale blocco cade ogni tick (stesso conto del sequencer) per mandare i cambi di suono sul blocco giusto.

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
static long campione_del_passo(double passo)				// passo anche frazionario (per suonare "a mano")
{
	return blocco_del_tick((long)floor(passo * SEQ_TICK_PASSO)) * VOCE_BLOCCO + (long)((passo * SEQ_TICK_PASSO - floor(passo * SEQ_TICK_PASSO)) * 120000.0 / BPM);
}

struct Azione { long campione; uint8_t st, d1, d2; };

int main()
{
	std::vector<Azione> az;
	auto passo = [](int p) { return blocco_del_tick((long)p * SEQ_TICK_PASSO) * VOCE_BLOCCO; };
	auto cmd = [&](long t, uint8_t c, uint8_t v) { az.push_back({ t, 0xF4, c, v }); };
	auto suono = [&](long t, int indice) { az.push_back({ t, 0xC0, (uint8_t)indice, 0 }); };
	// il pattern 5 (indice 4) a 112 BPM e 16 passi, per registrarci sopra
	cmd(0, SC_SCEGLI, 4); cmd(0, SC_BPM, BPM); cmd(0, SC_LUNGHEZZA, 16);
	suono(0, 57);  cmd(0, SC_LANCIA, 1);				// 82 STAB: accordi (32 passi), due giri
	cmd(passo(56), SC_LANCIA, 2);  suono(passo(64), 8);	// 21 PIANO 1: arpeggio (16 passi), tre giri
	cmd(passo(104), SC_LANCIA, 0); suono(passo(112), 16);	// 31 BASS 1: basso, tre giri
	cmd(passo(152), SC_LANCIA, 3); suono(passo(160), 0);	// 11 STRINGS 1: accordi lunghi, un giro
	cmd(passo(184), SC_REGISTRA, 4); suono(passo(192), 6);	// 17 BRASS: un giro di registrazione
	// la melodia "a mano": passo, nota, durata in passi, scarto in campioni (un passo = 6429 campioni)
	struct M { int passo, nota; double durata; int scarto; };
	const M melodia[] = {
		{ 0, 76, 2, 700 }, { 2, 74, 1, -900 }, { 3, 72, 1, 300 }, { 4, 71, 2, -500 }, { 6, 69, 2, 1100 },
		{ 8, 72, 1, -200 }, { 9, 71, 1, 600 }, { 10, 69, 2, -1000 }, { 12, 67, 1, 400 }, { 13, 69, 3, -300 },
	};
	for (const M& m : melodia) {
		long da = campione_del_passo(192 + m.passo) + m.scarto, a = da + (long)(m.durata * 0.85 * 6 * 120000.0 / BPM);
		az.push_back({ da < passo(192) ? passo(192) : da, 0x90, (uint8_t)m.nota, 96 });
		az.push_back({ a, 0x80, (uint8_t)m.nota, 0 });
	}
	cmd(passo(240), SC_FERMA, 0);						// dopo due giri della melodia registrata
	long totale = passo(240) + 3 * FREQ_CAMPIONAMENTO;
	totale -= totale % VOCE_BLOCCO;
	std::stable_sort(az.begin(), az.end(), [](const Azione& x, const Azione& y) { return x.campione < y.campione; });

	std::vector<int16_t> out;
	int volume = 100;
	uint32_t saturazioni = 0;
	static Psynth p;
	for (; volume > 10; volume -= 10) {
		psynth_inizia(p);
		p.strumento.volume = volume;
		out.assign(2 * totale, 0);
		size_t e = 0;
		for (long n = 0; n < totale; n += VOCE_BLOCCO) {
			for (; e < az.size() && az[e].campione < n + VOCE_BLOCCO; e++) psynth_messaggio(p, az[e].st, az[e].d1, az[e].d2);
			psynth_riempi(p, &out[2 * n], VOCE_BLOCCO);
		}
		saturazioni = p.strumento.saturazioni;
		if (saturazioni == 0) break;
	}
	// la melodia registrata: sul passo giusto?
	printf("melodia registrata (passo: nota durata in tick):");
	for (int k = 0; k < 16; k++)
		for (const NotaSeq& n : p.seq.pattern[4].passo[k]) if (n.velocity) printf(" %d:%d/%d", k, n.nota, n.durata);
	printf("\nnote perse %u, coda persa %u\n", p.seq.note_perse, p.coda.persi.load());
	int picco = 1;
	for (int16_t v : out) if (abs(v) > picco) picco = abs(v);
	double g = 0.891 * 32767.0 / picco;
	for (int16_t& v : out) v = (int16_t)lround(v * g);
	const char* nome = "wav/sequencer/psynth_sequencer_demo.wav";
	if (!scrivi_wav(nome, out, 2, FREQ_CAMPIONAMENTO)) { printf("non riesco a scrivere %s\n", nome); return 1; }
	printf("scritto %s (%.1f s, stereo), volume %d, picco %d%s\n", nome, totale / (double)FREQ_CAMPIONAMENTO, volume, picco, saturazioni ? " - SATURA ANCORA" : "");
	return 0;
}
