// prova_sequencer.cpp - prove del mini sequencer (firmware/strumento/sequencer.h) e del suo aggancio a psynth.
//   cd strumenti && sh prova_sequencer.sh      (poi le stesse prove su copie guastate apposta: devono fallire)
// Il sequencer si fa girare a blocchi di VOCE_BLOCCO campioni come nel firmware; le note che suona si
// segnano con il campione in cui escono.

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "psynth.h"

static int errori = 0;
#define CONTROLLA(c, ...) do { if (!(c)) { errori++; printf("ERRORE riga %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

struct Ev { long t; uint8_t st, nota, vel; };

struct Banco {
	Sequencer s;
	std::vector<Ev> ev;
	long ora = 0;
	Banco() { seq_inizia(s); }
	void suona(uint8_t st, uint8_t n, uint8_t v) { ev.push_back({ ora, st, n, v }); }
	void comando(uint8_t c, uint8_t v) { seq_comando(s, c, v, [&](uint8_t a, uint8_t b, uint8_t d) { suona(a, b, d); }); }
	void reale(uint8_t st) { seq_tempo_reale(s, st, [&](uint8_t a, uint8_t b, uint8_t d) { suona(a, b, d); }); }
	void tasto(int n, int v, bool giu) { seq_tasto(s, n, v, giu); }
	void blocco() { seq_blocco(s, VOCE_BLOCCO, [&](uint8_t a, uint8_t b, uint8_t d) { suona(a, b, d); }); ora += VOCE_BLOCCO; }
	void fino_a(long t) { while (ora < t) blocco(); }			// t multiplo di VOCE_BLOCCO
	std::vector<Ev> accese() const { std::vector<Ev> r; for (const Ev& e : ev) if (e.st == 0x90) r.push_back(e); return r; }
	std::vector<Ev> spente() const { std::vector<Ev> r; for (const Ev& e : ev) if (e.st == 0x80) r.push_back(e); return r; }
	void metti(int pat, int passo, int nota, int vel, int durata)
	{
		NotaSeq* p = s.pattern[pat].passo[passo];
		for (int k = 0; k < SEQ_NOTE; k++) if (!p[k].velocity) { p[k] = { (uint8_t)nota, (uint8_t)vel, (uint8_t)durata }; return; }
	}
	int note_passo(int pat, int passo) const { int n = 0; for (int k = 0; k < SEQ_NOTE; k++) n += s.pattern[pat].passo[passo][k].velocity != 0; return n; }
	const NotaSeq* cerca(int pat, int passo, int nota) const
	{
		for (int k = 0; k < SEQ_NOTE; k++) if (s.pattern[pat].passo[passo][k].velocity && s.pattern[pat].passo[passo][k].nota == nota) return &s.pattern[pat].passo[passo][k];
		return nullptr;
	}
};

// a 120 BPM: tick = 1000 campioni, passo = 6000, giro di 16 passi = 96000
static void prova_tempo()
{
	{	// una nota per passo, durata 3 tick: accese ogni 6000 campioni esatti, spente 3000 dopo
		Banco b;
		seq_svuota(b.s.pattern[4]);
		b.s.pattern[4].bpm = 120; b.s.pattern[4].lunghezza = 16;
		for (int k = 0; k < 16; k++) b.metti(4, k, 60 + k, 100, 3);
		b.comando(SC_LANCIA, 4);
		b.fino_a(4 * 96000);
		auto a = b.accese(), sp = b.spente();
		CONTROLLA(a.size() == 64, "120 BPM: %zu note in 4 giri (attese 64)", a.size());
		for (size_t i = 0; i < a.size() && i < 64; i++) {
			CONTROLLA(a[i].t == (long)i * 6000 && a[i].nota == 60 + (int)(i % 16) && a[i].vel == 100, "nota %zu: t %ld nota %d", i, a[i].t, a[i].nota);
			if (i < sp.size()) CONTROLLA(sp[i].t == (long)i * 6000 + 3008 && sp[i].nota == a[i].nota, "spenta %zu: t %ld", i, sp[i].t);	// 3000 = inizio del blocco dopo
		}
		CONTROLLA(b.s.stato == SEQ_SUONA && b.s.corrente == 4 && b.s.scelto == 4, "stato dopo il lancio");
	}
	{	// 97 BPM: tick di 1237,11 campioni; dopo 300 giri nessuna deriva (sempre entro un blocco)
		Banco b;
		seq_svuota(b.s.pattern[0]);
		b.s.pattern[0].bpm = 97; b.s.pattern[0].lunghezza = 1;
		b.metti(0, 0, 50, 90, 2);
		b.comando(SC_LANCIA, 0);
		double passo = 6 * 120000.0 / 97;
		b.fino_a((long)(300 * passo) / 16 * 16);
		auto a = b.accese();
		CONTROLLA(a.size() >= 299, "97 BPM: %zu note", a.size());
		double peggio = 0;
		for (size_t i = 0; i < a.size(); i++) peggio = std::max(peggio, std::fabs(a[i].t - i * passo));
		CONTROLLA(peggio < VOCE_BLOCCO, "97 BPM: scarto massimo %.1f campioni (deriva?)", peggio);
	}
	{	// lunghezza 5: il passo 0 torna ogni 5 passi; accordo di 4 note insieme
		Banco b;
		seq_svuota(b.s.pattern[1]);
		b.s.pattern[1].bpm = 120; b.s.pattern[1].lunghezza = 5;
		for (int n : { 48, 52, 55, 59 }) b.metti(1, 0, n, 80, 2);
		b.comando(SC_LANCIA, 1);
		b.fino_a(3 * 30000);
		auto a = b.accese();
		CONTROLLA(a.size() == 12, "lunghezza 5: %zu note (attese 12)", a.size());
		for (size_t i = 0; i < a.size(); i++) CONTROLLA(a[i].t == (long)(i / 4) * 30000, "lunghezza 5: nota %zu a %ld", i, a[i].t);
	}
	{	// la stessa nota ancora accesa: prima si spegne, poi si riaccende; fermare spegne tutto
		Banco b;
		seq_svuota(b.s.pattern[2]);
		b.s.pattern[2].bpm = 120; b.s.pattern[2].lunghezza = 8;
		b.metti(2, 0, 60, 100, 200);
		b.metti(2, 4, 60, 100, 200);
		b.metti(2, 4, 64, 100, 200);
		b.comando(SC_LANCIA, 2);
		b.fino_a(24000 + 16);
		CONTROLLA(b.ev.size() == 4 && b.ev[1].st == 0x80 && b.ev[1].nota == 60 && b.ev[1].t == 24000 && b.ev[2].st == 0x90 && b.ev[2].nota == 60,
				  "nota ripetuta: prima spenta poi riaccesa (%zu eventi)", b.ev.size());
		b.comando(SC_FERMA, 0);
		CONTROLLA(b.accese().size() == b.spente().size() && b.s.n_accese == 0 && b.s.stato == SEQ_FERMO, "ferma: tutte spente");
		long t = b.ora;
		b.fino_a(t + 100000);
		CONTROLLA(b.ev.back().t == t, "da fermo non suona");
		// 0xFB riprende da dove era, lancio riparte dal passo 0
		CONTROLLA(b.s.passo == 4, "fermo al passo 4 (%d)", b.s.passo);
	}
}

static void prova_troppe()
{	// 9 passi da 4 note lunghissime: oltre le 32 accese le altre si perdono e si contano
	Banco b;
	seq_svuota(b.s.pattern[0]);
	b.s.pattern[0].bpm = 120; b.s.pattern[0].lunghezza = 16;
	for (int k = 0; k < 9; k++) for (int j = 0; j < 4; j++) b.metti(0, k, 30 + 4 * k + j, 100, 255);
	b.comando(SC_LANCIA, 0);
	b.fino_a(9 * 6000);
	CONTROLLA(b.s.n_accese == SEQ_ACCESE && b.s.note_perse == 4 && b.accese().size() == SEQ_ACCESE, "troppe note: %d accese, %u perse", b.s.n_accese, b.s.note_perse);
}

static void prova_lanci()
{
	Banco b;
	for (int p : { 0, 1 }) { seq_svuota(b.s.pattern[p]); b.s.pattern[p].bpm = 120; b.s.pattern[p].lunghezza = 16; }
	for (int k = 0; k < 16; k += 2) b.metti(0, k, 40, 100, 2);
	for (int k = 0; k < 16; k += 4) b.metti(1, k, 70, 100, 2);
	b.s.pattern[1].bpm = 60;				// il tempo del pattern nuovo vale da quando parte
	b.comando(SC_LANCIA, 0);
	b.fino_a(30000);
	b.comando(SC_LANCIA, 1);				// parte a fine giro
	CONTROLLA(b.s.prossimo == 1 && b.s.corrente == 0 && b.s.scelto == 1, "lancio in coda");
	b.fino_a(96000 + 4 * 12000 + 16);
	bool vecchio_dopo = false, nuovo_prima = false;
	long primo_nuovo = -1;
	for (const Ev& e : b.accese()) {
		if (e.nota == 40 && e.t >= 96000) vecchio_dopo = true;
		if (e.nota == 70 && e.t < 96000) nuovo_prima = true;
		if (e.nota == 70 && primo_nuovo < 0) primo_nuovo = e.t;
	}
	CONTROLLA(!vecchio_dopo && !nuovo_prima && primo_nuovo == 96000, "cambio a fine giro (primo nuovo a %ld)", primo_nuovo);
	std::vector<long> t70;
	for (const Ev& e : b.accese()) if (e.nota == 70) t70.push_back(e.t);
	CONTROLLA(t70.size() >= 2 && t70[1] - t70[0] == 48000, "tempo del pattern nuovo (60 BPM): %ld", t70.size() >= 2 ? t70[1] - t70[0] : 0L);
	b.comando(SC_LANCIA, 1);				// rilanciato quello che suona: si ferma subito
	CONTROLLA(b.s.stato == SEQ_FERMO && b.s.n_accese == 0 && b.accese().size() == b.spente().size(), "rilancio = stop");
	b.comando(SC_LANCIA, 9);				// pattern che non esiste: niente
	CONTROLLA(b.s.stato == SEQ_FERMO, "pattern 9 ignorato");
	// comandi del pannello: limiti
	b.comando(SC_SCEGLI, 3);
	b.comando(SC_BPM, 20);  CONTROLLA(b.s.pattern[3].bpm == SEQ_BPM_MIN, "BPM minimo");
	b.comando(SC_BPM, 250); CONTROLLA(b.s.pattern[3].bpm == SEQ_BPM_MAX, "BPM massimo");
	b.comando(SC_LUNGHEZZA, 0);  CONTROLLA(b.s.pattern[3].lunghezza == 1, "lunghezza minima");
	b.comando(SC_LUNGHEZZA, 40); CONTROLLA(b.s.pattern[3].lunghezza == SEQ_PASSI, "lunghezza massima");
	b.comando(SC_CANCELLA, 3);
	CONTROLLA(b.note_passo(3, 0) == 0 && b.note_passo(3, 16) == 0 && b.s.pattern[3].lunghezza == SEQ_PASSI, "cancella: note via, lunghezza resta");
}

static void prova_registra()
{
	{	// da fermo, 120 BPM: un giro di registrazione, poi suona
		Banco b;
		b.s.pattern[2].bpm = 120; b.s.pattern[2].lunghezza = 16;	// (di fabbrica ha l'arpeggio: si svuota)
		b.comando(SC_REGISTRA, 2);
		CONTROLLA(b.s.stato == SEQ_REGISTRA, "registra");
		auto premi = [&](long t, int n, int v, long tieni) { b.fino_a(t); b.tasto(n, v, true); b.fino_a(t + tieni); b.tasto(n, 0, false); };
		premi(18400, 60, 90, 2896);		// passo 3 in ritardo di 400 campioni, 2,9 tick -> 3
		premi(33504, 64, 70, 4496);		// passo 6 in anticipo di 2500 -> 6; 4,5 tick (dal tick 33,5 al 38,0) -> 4
		premi(89600, 67, 110, 512);		// passo 15 meno 400 -> 15
		premi(95008, 72, 100, 1008);	// fine del giro: va sul passo 0 del giro dopo
		CONTROLLA(b.accese().empty(), "durante la registrazione il sequencer non risuona le note appena suonate (%zu)", b.accese().size());
		b.fino_a(96000 + 16);
		CONTROLLA(b.s.stato == SEQ_SUONA, "dopo un giro suona (%d)", b.s.stato);
		const NotaSeq* n;
		n = b.cerca(2, 3, 60);  CONTROLLA(n && n->velocity == 90 && n->durata == 3, "passo 3: %s durata %d", n ? "c'e'" : "manca", n ? n->durata : -1);
		n = b.cerca(2, 6, 64);  CONTROLLA(n && n->velocity == 70 && n->durata == 4, "passo 6: durata %d", n ? n->durata : -1);
		n = b.cerca(2, 15, 67); CONTROLLA(n && n->durata == 1, "passo 15");
		n = b.cerca(2, 0, 72);  CONTROLLA(n && n->durata == 1, "passo 0 (dalla fine del giro)");
		CONTROLLA(b.note_passo(2, 0) == 1 && b.note_passo(2, 1) == 0 && b.note_passo(2, 4) == 0, "il pattern di prima e' stato svuotato");
		b.fino_a(3 * 96000 + 16);
		std::vector<long> t72, t60;
		for (const Ev& e : b.accese()) { if (e.nota == 72) t72.push_back(e.t); if (e.nota == 60) t60.push_back(e.t); }
		CONTROLLA(t72.size() == 2 && t72[0] == 2 * 96000, "il passo 0 registrato a fine giro si salta una volta sola (%zu, %ld)", t72.size(), t72.empty() ? -1L : t72[0]);
		CONTROLLA(t60.size() == 2 && t60[0] == 96000 + 18000, "passo 3 risuonato a %ld", t60.empty() ? -1L : t60[0]);
	}
	{	// mentre ne suona un altro: la registrazione parte a fine giro; un tasto tenuto si chiude a fine giro
		Banco b;
		for (int p : { 0, 4 }) { b.s.pattern[p].bpm = 120; b.s.pattern[p].lunghezza = 16; }
		b.metti(4, 5, 99, 99, 9);
		b.comando(SC_LANCIA, 0);
		b.fino_a(10000);
		b.comando(SC_REGISTRA, 4);
		CONTROLLA(b.s.stato == SEQ_SUONA && b.s.prossimo == 4 && b.s.prossimo_registra, "registrazione in coda");
		b.fino_a(96000 + 16);
		CONTROLLA(b.s.stato == SEQ_REGISTRA && b.s.corrente == 4 && b.note_passo(4, 5) == 0, "registrazione partita a fine giro, pattern svuotato");
		b.fino_a(96000 + 8 * 6000);
		b.tasto(50, 100, true);			// passo 8, tenuto oltre la fine del giro
		b.fino_a(2 * 96000 + 16);
		const NotaSeq* n = b.cerca(4, 8, 50);
		CONTROLLA(n && n->durata == 48, "tasto tenuto: chiuso a fine giro (%d)", n ? n->durata : -1);
		b.tasto(50, 0, false);
		CONTROLLA(n && n->durata == 48, "rilascio dopo la registrazione ignorato");
	}
	{	// passo pieno: la quinta nota si perde e si conta
		Banco b;
		b.s.pattern[0].bpm = 120;
		b.comando(SC_REGISTRA, 0);
		b.fino_a(12000);
		for (int n = 60; n < 65; n++) b.tasto(n, 100, true);
		CONTROLLA(b.note_passo(0, 2) == 4 && b.s.note_perse == 1, "passo pieno: %d note, perse %u", b.note_passo(0, 2), b.s.note_perse);
	}
	{	// col clock MIDI: la posizione usa il periodo misurato del clock
		Banco b;
		b.s.pattern[1].lunghezza = 16;
		for (int i = 0; i < 4; i++) { b.reale(0xF8); b.fino_a(b.ora + 1008); }
		b.comando(SC_REGISTRA, 1);
		for (int t = 0; t < 16 * 6; t++) {
			b.reale(0xF8);
			if (t == 3 * 6) { b.fino_a(b.ora + 304); b.tasto(62, 80, true); b.fino_a(b.ora + 704); }
			else if (t == 7 * 6 + 3) { b.fino_a(b.ora + 912); b.tasto(62, 0, false); b.fino_a(b.ora + 96); }
			else b.fino_a(b.ora + 1008);
		}
		const NotaSeq* n = b.cerca(1, 3, 62);
		CONTROLLA(n && n->durata == 28, "clock MIDI: passo 3 durata 28 (dal tick 18,3 al 45,9: senza le frazioni 27) (%s %d)", n ? "c'e'" : "manca", n ? n->durata : -1);
	}
}

static void prova_a_passi()
{
	Banco b;
	b.s.pattern[5].lunghezza = 4;
	b.metti(5, 2, 77, 100, 9);					// c'era qualcosa: PAUSA lo toglie
	b.tasto(40, 100, true);						// abbassato prima: il suo rilascio non conta
	b.comando(SC_A_PASSI, 5);
	CONTROLLA(b.s.stato == SEQ_A_PASSI && b.s.passo == 0, "a passi");
	b.tasto(60, 100, true); b.tasto(64, 90, true); b.tasto(67, 80, true);
	b.tasto(60, 0, false); b.tasto(64, 0, false);
	CONTROLLA(b.s.passo == 0, "accordo non finito: il passo non va avanti");
	b.tasto(40, 0, false);
	CONTROLLA(b.s.passo == 0, "rilascio di un tasto di prima: niente");
	b.tasto(67, 0, false);
	CONTROLLA(b.s.passo == 1 && b.note_passo(5, 0) == 3, "accordo di 3 note, avanti di un passo");
	const NotaSeq* n = b.cerca(5, 0, 64);
	CONTROLLA(n && n->velocity == 90 && n->durata == SEQ_DURATA_PASSO, "nota a passi: velocity e durata");
	b.tasto(62, 100, true); b.tasto(62, 0, false);
	b.comando(SC_PAUSA, 0);
	CONTROLLA(b.note_passo(5, 2) == 0 && b.s.passo == 3, "pausa: passo vuoto");
	b.tasto(65, 100, true); b.tasto(65, 0, false);
	CONTROLLA(b.s.passo == 0, "a passi: torna al primo dopo l'ultimo (lunghezza 4)");
	b.tasto(48, 100, true); b.tasto(48, 0, false);
	CONTROLLA(b.note_passo(5, 0) == 1 && b.cerca(5, 0, 48), "riscrivere un passo cancella l'accordo di prima");
	CONTROLLA(b.accese().empty(), "a passi il sequencer non suona");
}

static void prova_clock()
{
	Banco b;
	seq_svuota(b.s.pattern[3]);
	b.s.pattern[3].bpm = 60;				// il tempo interno sarebbe la meta'
	b.s.pattern[3].lunghezza = 4;
	for (int k = 0; k < 4; k++) b.metti(3, k, 50 + k, 100, 2);
	b.comando(SC_SCEGLI, 3);				// lo start fa partire il pattern scelto
	auto clock = [&](int quanti) { for (int i = 0; i < quanti; i++) { b.reale(0xF8); b.fino_a(b.ora + 1008); } };
	clock(3);
	CONTROLLA(seq_esterno(b.s) && b.accese().empty(), "clock senza start: non suona");
	CONTROLLA(b.s.periodo_esterno == (1008u << 16), "periodo del clock %u", b.s.periodo_esterno >> 16);
	b.reale(0xFA);							// start: il primo 0xF8 dopo e' il passo 0
	CONTROLLA(b.accese().empty(), "start: aspetta il clock");
	long t0 = b.ora;
	clock(6 * 6);
	auto a = b.accese();
	CONTROLLA(a.size() == 6 && a[0].t == t0 && a[1].t == t0 + 6 * 1008 && a[4].nota == 50, "col clock MIDI: %zu note", a.size());
	b.reale(0xFC);
	CONTROLLA(b.s.stato == SEQ_FERMO && b.s.n_accese == 0, "stop dal clock");
	clock(12);
	CONTROLLA(b.accese().size() == 6, "fermo: il clock non fa suonare");
	b.reale(0xFB);							// continue: riprende dal passo dov'era (2)
	clock(1);
	CONTROLLA(b.accese().size() == 7 && b.accese().back().nota == 52, "continue dal passo 2");
	b.fino_a(b.ora + SEQ_ESTERNO_SCADE + 16);
	CONTROLLA(!seq_esterno(b.s), "clock perso dopo mezzo secondo");
	size_t prima = b.accese().size();
	b.fino_a(b.ora + 48000);					// a 60 BPM un passo = 12000 campioni: 4 passi
	CONTROLLA(b.accese().size() - prima >= 3 && b.accese().size() - prima <= 5, "senza clock riprende il tempo interno (%zu)", b.accese().size() - prima);
}

static void prova_conserva()
{
	Banco a, b;
	a.s.pattern[6].bpm = 77; a.s.pattern[6].lunghezza = 13;
	a.metti(6, 12, 61, 55, 200);
	static uint8_t blocco[SEQ_BYTE];
	seq_scrivi(a.s, blocco);
	seq_svuota(b.s.pattern[0]);
	CONTROLLA(seq_leggi(b.s, blocco, SEQ_BYTE), "lettura");
	CONTROLLA(memcmp(a.s.pattern, b.s.pattern, sizeof a.s.pattern) == 0, "scritto e riletto uguali");
	uint8_t guasto[SEQ_BYTE];
	memcpy(guasto, blocco, SEQ_BYTE);
	guasto[3] = '2';
	Banco c;
	seq_svuota(c.s.pattern[0]);
	CONTROLLA(!seq_leggi(c.s, guasto, SEQ_BYTE) && c.note_passo(0, 0) == 0, "firma sbagliata: rifiutato, niente toccato");
	CONTROLLA(!seq_leggi(c.s, blocco, SEQ_BYTE - 1), "blocco corto: rifiutato");
	memcpy(guasto, blocco, SEQ_BYTE);
	guasto[SEQ_INTESTAZIONE] = 0; guasto[SEQ_INTESTAZIONE + 1] = 255;
	guasto[SEQ_INTESTAZIONE + 2] = 200; guasto[SEQ_INTESTAZIONE + 3] = 100; guasto[SEQ_INTESTAZIONE + 4] = 0;
	CONTROLLA(seq_leggi(c.s, guasto, SEQ_BYTE) && c.s.pattern[0].lunghezza == 1 && c.s.pattern[0].bpm == SEQ_BPM_MAX
			  && c.s.pattern[0].passo[0][0].nota == 200 - 128 && c.s.pattern[0].passo[0][0].durata == 1, "valori fuori scala riportati dentro");
	// fabbrica
	Banco f;
	CONTROLLA(f.s.pattern[0].lunghezza == 16 && f.s.pattern[1].lunghezza == 32 && f.s.pattern[0].bpm == 112 && f.s.pattern[7].bpm == SEQ_BPM_INIZIO, "fabbrica: lunghezze e tempi");
	CONTROLLA(f.note_passo(1, 0) == 3 && f.note_passo(3, 16) == 4 && f.note_passo(2, 15) == 1 && f.note_passo(7, 0) == 0, "fabbrica: note");
}

static void prova_psynth()
{
	static Psynth p;
	psynth_inizia(p);
	static int16_t buf[2 * VOCE_BLOCCO];
	psynth_comando_seq(p, SC_LANCIA, 0);		// il basso di fabbrica: La1 (33) sul primo passo
	psynth_riempi(p, buf, VOCE_BLOCCO);
	bool c = false;
	for (const Voce& v : p.strumento.voci) if (voce_attiva(v) && v.nota == 33) c = true;
	CONTROLLA(c && p.seq.stato == SEQ_SUONA, "psynth: il sequencer suona lo strumento");
	psynth_comando_seq(p, SC_FERMA, 0);
	psynth_riempi(p, buf, VOCE_BLOCCO);
	CONTROLLA(p.seq.stato == SEQ_FERMO, "psynth: ferma");
	// registrazione dalla tastiera attraverso la coda
	psynth_comando_seq(p, SC_REGISTRA, 6);
	psynth_messaggio(p, 0x90, 70, 100);
	psynth_riempi(p, buf, VOCE_BLOCCO);
	psynth_messaggio(p, 0x80, 70, 0);
	psynth_riempi(p, buf, VOCE_BLOCCO);
	CONTROLLA(p.seq.stato == SEQ_REGISTRA && p.seq.pattern[6].passo[0][0].nota == 70, "psynth: la tastiera arriva al sequencer");
	int voci = strumento_voci_attive(p.strumento);
	CONTROLLA(voci >= 1, "psynth: la tastiera suona anche lo strumento");
	// clock MIDI e start attraverso la coda
	psynth_comando_seq(p, SC_FERMA, 0);
	psynth_comando_seq(p, SC_SCEGLI, 0);
	psynth_messaggio(p, 0xF8, 0, 0);
	psynth_messaggio(p, 0xFA, 0, 0);
	psynth_riempi(p, buf, VOCE_BLOCCO);
	CONTROLLA(seq_esterno(p.seq) && p.seq.stato == SEQ_SUONA && p.seq.n_accese == 0, "psynth: start aspetta il clock");
	psynth_messaggio(p, 0xF8, 0, 0);
	psynth_riempi(p, buf, VOCE_BLOCCO);
	CONTROLLA(p.seq.n_accese == 1, "psynth: il clock fa suonare");
}

int main()
{
	prova_tempo();
	prova_troppe();
	prova_lanci();
	prova_registra();
	prova_a_passi();
	prova_clock();
	prova_conserva();
	prova_psynth();
	if (errori) { printf("SEQUENCER: %d errori\n", errori); return 1; }
	printf("sequencer: tempo (120 e 97 BPM senza deriva), lunghezze, accordi, note ripetute, lanci a fine giro, stop,\n"
		   "  registrazione in tempo reale (quantizzata, salti, durate), a passi, clock MIDI, conservazione, psynth: TUTTO BENE\n");
	return 0;
}
