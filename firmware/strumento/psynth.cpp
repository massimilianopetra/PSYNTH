// psynth.cpp - vedi psynth.h

#include "psynth.h"

static void dal_sequencer(Psynth& p, uint8_t st, uint8_t d1, uint8_t d2);

void psynth_inizia(Psynth& p)
{
	memorie_fabbrica(p.memorie);
	p.suono = SUONO_INIZIALE;
	p.buffer_calcolati = 0;
	strumento_inizia(p.strumento, p.memorie.m[SUONO_INIZIALE].s);
	seq_inizia(p.seq);
	p.click = Click();
	for (uint8_t& x : p.parte_nota) x = 0;
	// i suoni e i volumi delle tracce alle parti dello strumento (anche senza un file delle song)
	seq_annuncia(p.seq, [&](uint8_t st, uint8_t d1, uint8_t d2) { dal_sequencer(p, st, d1, d2); });
}

// quello che il sequencer fa suonare: note e controlli alla parte della traccia, cambio di programma = suono
// della traccia, 0xF5 = click
static void dal_sequencer(Psynth& p, uint8_t st, uint8_t d1, uint8_t d2)
{
	if (st == SEQ_CLICK) { click_suona(p.click, d1 != 0, d2); return; }
	if ((st & 0xF0) == 0xC0) {
		int parte = st & (NUM_PARTI - 1), n = d1 % NUM_SUONI;
		if (parte == p.seq.scelta) p.suono = n;
		strumento_cambia_suono(p.strumento, parte, p.memorie.m[n].s);
		return;
	}
	strumento_midi(p.strumento, st, d1, d2);
}

bool psynth_messaggio(Psynth& p, uint8_t stato, uint8_t d1, uint8_t d2)
{
	return p.coda.metti({ stato, d1, d2, 0 });
}

static void applica(Psynth& p, const MessaggioMidi& m)
{
	auto suona = [&](uint8_t st, uint8_t d1, uint8_t d2) { dal_sequencer(p, st, d1, d2); };
	if (m.stato == 0xF4) { seq_comando(p.seq, m.d1, m.d2, suona); return; }
	if (m.stato >= 0xF8) { seq_tempo_reale(p.seq, m.stato, suona); return; }
	if (m.stato >= 0xF0) return;
	const uint8_t tipo = m.stato & 0xF0;
	if (tipo == 0xC0) { seq_comando(p.seq, SC_SUONO, (uint8_t)(m.d1 % NUM_SUONI), suona); return; }	// suono della traccia scelta
	if (tipo == 0xB0 && m.d1 == CC_VOLUME_PARTE) { seq_comando(p.seq, SC_VOLUME, m.d2, suona); return; }
	uint8_t parte = (uint8_t)p.seq.scelta;
	if (tipo == 0x80 || tipo == 0x90) {
		seq_tasto(p.seq, m.d1, m.d2, tipo == 0x90);
		bool giu = tipo == 0x90 && m.d2;
		if (giu) p.parte_nota[m.d1 & 127] = parte;
		else parte = p.parte_nota[m.d1 & 127];			// rilasciata: alla parte in cui era stata premuta
	}
	strumento_midi(p.strumento, (uint8_t)(tipo | parte), m.d1, m.d2);
}

void psynth_riempi(Psynth& p, int16_t* uscita, int campioni)
{
	// i messaggi arrivati si applicano all'inizio del blocco di voce (1/3 di ms): l'audio e' l'orologio
	MessaggioMidi m;
	for (int i = 0; i < campioni; i += VOCE_BLOCCO) {
		while (p.coda.prendi(m)) applica(p, m);
		seq_blocco(p.seq, VOCE_BLOCCO, [&](uint8_t st, uint8_t d1, uint8_t d2) { dal_sequencer(p, st, d1, d2); });
		strumento_blocco(p.strumento, uscita + 2 * i);
		click_blocco(p.click, uscita + 2 * i, VOCE_BLOCCO);
	}
	p.buffer_calcolati++;
}
