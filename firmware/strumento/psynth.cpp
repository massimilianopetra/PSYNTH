// psynth.cpp - vedi psynth.h

#include "psynth.h"

void psynth_inizia(Psynth& p)
{
	memorie_fabbrica(p.memorie);
	p.suono = SUONO_INIZIALE;
	p.buffer_calcolati = 0;
	strumento_inizia(p.strumento, p.memorie.m[SUONO_INIZIALE].s);
	seq_inizia(p.seq);
}

bool psynth_messaggio(Psynth& p, uint8_t stato, uint8_t d1, uint8_t d2)
{
	return p.coda.metti({ stato, d1, d2, 0 });
}

static void applica(Psynth& p, const MessaggioMidi& m)
{
	auto suona = [&](uint8_t st, uint8_t d1, uint8_t d2) { strumento_midi(p.strumento, st, d1, d2); };
	if (m.stato == 0xF4) { seq_comando(p.seq, m.d1, m.d2, suona); return; }
	if (m.stato >= 0xF8) { seq_tempo_reale(p.seq, m.stato, suona); return; }
	if (m.stato >= 0xF0) return;
	if ((m.stato & 0xE0) == 0x80) seq_tasto(p.seq, m.d1, m.d2, (m.stato & 0xF0) == 0x90);
	if ((m.stato & 0xF0) == 0xC0) {					// cambio di programma: una delle 64 memorie
		p.suono = m.d1 % NUM_SUONI;
		strumento_cambia_suono(p.strumento, p.memorie.m[p.suono].s);
		return;
	}
	strumento_midi(p.strumento, m.stato, m.d1, m.d2);
}

void psynth_riempi(Psynth& p, int16_t* uscita, int campioni)
{
	// i messaggi arrivati si applicano all'inizio del blocco di voce (1/3 di ms): l'audio e' l'orologio
	MessaggioMidi m;
	for (int i = 0; i < campioni; i += VOCE_BLOCCO) {
		while (p.coda.prendi(m)) applica(p, m);
		seq_blocco(p.seq, VOCE_BLOCCO, [&](uint8_t st, uint8_t d1, uint8_t d2) { strumento_midi(p.strumento, st, d1, d2); });
		strumento_blocco(p.strumento, uscita + 2 * i);
	}
	p.buffer_calcolati++;
}
