// prova_sequencer.cpp - prove del sequencer multitraccia (firmware/strumento/sequencer.h) e del suo aggancio a
// psynth (traccia scelta, click).
//   cd strumenti && sh prova_sequencer.sh      (poi le stesse prove su copie guastate apposta: devono fallire)
// Il sequencer si fa girare a blocchi di VOCE_BLOCCO campioni come nel firmware; quello che fa suonare si
// segna con il campione in cui esce. A 120 BPM: tick = 1000 campioni, passo = 6000, battuta = 96000.

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "psynth.h"

static int errori = 0;
#define CONTROLLA(c, ...) do { if (!(c)) { errori++; if (errori < 30) { printf("ERRORE riga %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)

struct Ev { long t; uint8_t st, d1, d2; };

struct Banco {
	Sequencer s;
	std::vector<Ev> ev;
	long ora = 0;
	// song 1 vuota a 120 BPM, 16 passi
	Banco()
	{
		seq_inizia(s);
		Song& g = s.song[0];
		g.bpm = 120; g.lunghezza = 16;
		for (Traccia& t : g.traccia) seq_svuota(t);
	}
	void suona(uint8_t st, uint8_t a, uint8_t b) { ev.push_back({ ora, st, a, b }); }
	void comando(uint8_t c, uint8_t v) { seq_comando(s, c, v, [&](uint8_t a, uint8_t b, uint8_t d) { suona(a, b, d); }); }
	void reale(uint8_t st) { seq_tempo_reale(s, st, [&](uint8_t a, uint8_t b, uint8_t d) { suona(a, b, d); }); }
	void tasto(int n, int v, bool giu) { seq_tasto(s, n, v, giu); }
	void blocco() { seq_blocco(s, VOCE_BLOCCO, [&](uint8_t a, uint8_t b, uint8_t d) { suona(a, b, d); }); ora += VOCE_BLOCCO; }
	void fino_a(long t) { while (ora < t) blocco(); }			// t multiplo di VOCE_BLOCCO
	std::vector<Ev> accese(int ch = -1) const
	{
		std::vector<Ev> r;
		for (const Ev& e : ev) if ((e.st & 0xF0) == 0x90 && (ch < 0 || (e.st & 15) == ch)) r.push_back(e);
		return r;
	}
	std::vector<Ev> di(uint8_t st) const { std::vector<Ev> r; for (const Ev& e : ev) if (e.st == st) r.push_back(e); return r; }
	size_t spente() const { size_t n = 0; for (const Ev& e : ev) n += (e.st & 0xF0) == 0x80; return n; }
	void metti(int tr, int passo, int nota, int vel, int durata)
	{
		NotaSeq* p = s.song[s.corrente].traccia[tr].passo[passo];
		for (int k = 0; k < SEQ_NOTE; k++) if (!p[k].velocity) { p[k] = { (uint8_t)nota, (uint8_t)vel, (uint8_t)durata }; return; }
	}
	int note_passo(int tr, int passo) const { int n = 0; for (int k = 0; k < SEQ_NOTE; k++) n += s.song[s.corrente].traccia[tr].passo[passo][k].velocity != 0; return n; }
	const NotaSeq* cerca(int tr, int passo, int nota) const
	{
		const NotaSeq* p = s.song[s.corrente].traccia[tr].passo[passo];
		for (int k = 0; k < SEQ_NOTE; k++) if (p[k].velocity && p[k].nota == nota) return &p[k];
		return nullptr;
	}
};

// tempo: note sul campione giusto, spente dopo la durata, nessuna deriva a un tempo "storto"
static void prova_tempo()
{
	{
		Banco b;
		for (int k = 0; k < 16; k++) b.metti(0, k, 60 + k, 100, 3);
		b.comando(SC_TRACCIA, 0);
		b.fino_a(4 * 96000);
		auto a = b.accese();
		auto sp = b.di(0x80);
		CONTROLLA(a.size() == 64, "120 BPM: %zu note in 4 giri (attese 64)", a.size());
		for (size_t i = 0; i < a.size() && i < 64; i++) {
			CONTROLLA(a[i].t == (long)i * 6000 && a[i].d1 == 60 + (int)(i % 16) && a[i].d2 == 100 && a[i].st == 0x90, "nota %zu: t %ld nota %d", i, a[i].t, a[i].d1);
			if (i < sp.size()) CONTROLLA(sp[i].t == (long)i * 6000 + 3008 && sp[i].d1 == a[i].d1, "spenta %zu: t %ld", i, sp[i].t);	// 3000 = inizio del blocco dopo
		}
	}
	{	// 97 BPM: la nota del giro 20 cade dove dice il conto in Q16 (niente deriva)
		Banco b;
		b.s.song[0].bpm = 97;
		b.metti(0, 0, 60, 100, 2);
		b.comando(SC_TRACCIA, 0);
		uint64_t per = seq_periodo(97), j = (uint64_t)20 * 16 * SEQ_TICK_PASSO, bl = (uint64_t)VOCE_BLOCCO << 16;
		long atteso = (long)((j * per + bl - 1) / bl) * VOCE_BLOCCO;
		b.fino_a(atteso + 2000 * VOCE_BLOCCO);
		auto a = b.accese();
		CONTROLLA(a.size() > 20 && a[20].t == atteso, "97 BPM: giro 20 a %ld invece di %ld", a.size() > 20 ? a[20].t : -1, atteso);
	}
	printf("tempo: 120 BPM a campione esatto, 97 BPM senza deriva\n");
}

// tracce insieme sui loro canali, entrata e uscita alla battuta, annullo, stop da solo, FERMA
static void prova_tracce()
{
	Banco b;
	b.s.song[0].lunghezza = 32;
	b.metti(0, 0, 40, 100, 2); b.metti(0, 16, 41, 100, 2);
	b.metti(2, 0, 60, 90, 2); b.metti(2, 4, 62, 90, 2); b.metti(2, 16, 64, 90, 2);
	b.metti(4, 0, 72, 80, 2); b.metti(4, 8, 74, 80, 2); b.metti(4, 16, 76, 80, 2);
	b.comando(SC_TRACCIA, 0);										// a fermo: subito
	CONTROLLA(seq_gira(b.s) && b.s.accesa[0], "a fermo la traccia parte subito");
	b.fino_a(6000 * 2);
	b.comando(SC_TRACCIA, 2);										// in moto: alla battuta
	CONTROLLA(!b.s.accesa[2] && b.s.cambio[2] == 1, "in moto: la traccia non aspetta la battuta");
	b.fino_a(6000 * 5);
	b.comando(SC_TRACCIA, 4); b.comando(SC_TRACCIA, 4);			// ripremuta prima della battuta: annullata
	CONTROLLA(b.s.cambio[4] == 0, "ripremuta prima della battuta: non annullata");
	b.fino_a(96000 * 2);											// un giro (due battute)
	auto a0 = b.accese(0), a2 = b.accese(2), a4 = b.accese(4);
	CONTROLLA(a0.size() == 2 && a0[0].t == 0 && a0[1].t == 96000, "traccia 1: %zu note", a0.size());
	CONTROLLA(a2.size() == 1 && a2[0].t == 96000 && a2[0].d1 == 64, "traccia 3 entra alla battuta 2 (passo 17): %zu note", a2.size());
	CONTROLLA(a4.empty(), "traccia 5 annullata: suona lo stesso");
	// esce alla battuta: la traccia 1 suona ancora il passo 1 del giro, poi si spegne; la 3 continua
	b.fino_a(96000 * 2 + 6000);
	b.comando(SC_TRACCIA, 0);
	b.fino_a(96000 * 2 + 6000 * 3);
	CONTROLLA(b.s.accesa[0], "esce subito invece che alla battuta");
	b.fino_a(96000 * 4);
	CONTROLLA(b.accese(0).size() == 3 && b.accese(2).size() == 4, "dopo l'uscita: traccia 1 %zu (3), traccia 3 %zu (4)", b.accese(0).size(), b.accese(2).size());
	for (const Ev& e : b.accese(2)) CONTROLLA(e.st == 0x92, "canale della traccia 3: %02X", e.st);
	// l'ultima esce: alla battuta il sequencer si ferma da solo
	b.comando(SC_TRACCIA, 2);
	b.fino_a(96000 * 6);
	CONTROLLA(b.s.stato == SEQ_FERMO, "nessuna traccia: non si e' fermato (stato %d)", b.s.stato);
	// FERMA spegne tutto e le note accese
	b.comando(SC_TRACCIA, 0); b.fino_a(96000 * 6 + 1600);
	CONTROLLA(b.s.n_accese == 1, "nota accesa prima di FERMA");
	b.comando(SC_FERMA, 0);
	CONTROLLA(b.s.stato == SEQ_FERMO && !b.s.accesa[0] && b.s.n_accese == 0, "FERMA");
	CONTROLLA(b.spente() == b.accese().size(), "FERMA: note rimaste accese (%zu / %zu)", b.spente(), b.accese().size());
	printf("tracce: insieme sui loro canali, entrata e uscita alla battuta, annullo, stop da solo, FERMA\n");
}

// registrazione: battuta di click di attesa a fermo, note aggiunte (quelle di prima restano), passo piu'
// vicino, durata, la stessa nota si riscrive, niente doppioni nel giro in cui si registra, passo pieno
static void prova_registra()
{
	Banco b;
	b.comando(SC_SOSTITUISCI, 0);									// OVERDUB (REPLACE: prova_sostituisci)
	b.metti(1, 0, 48, 100, 3);										// gia' presente: deve restare
	b.comando(SC_SCEGLI, 1);
	b.comando(SC_REGISTRA, 1);
	CONTROLLA(b.s.rec == REC_ATTESA && b.s.attesa > 0 && seq_gira(b.s), "registra a fermo: attesa");
	b.fino_a(96000 - 3008);										// durante l'attesa le note non si registrano
	b.tasto(70, 100, true); b.tasto(70, 0, false);
	b.fino_a(96000);
	auto cl = b.di(SEQ_CLICK);
	CONTROLLA(cl.size() == 4 && cl[0].d1 == 1 && cl[1].d1 == 0 && cl[0].t == 0 && cl[1].t == 24000, "attesa: %zu click (attesi 4, il primo accentato)", cl.size());
	CONTROLLA(b.s.rec == REC_SI && b.s.accesa[1], "dopo l'attesa: registra e la traccia suona (rec %d)", b.s.rec);
	CONTROLLA(b.accese(1).empty(), "note durante l'attesa");
	// passo 3 suonato un po' in ritardo (+1200), tenuto 2 passi
	b.fino_a(96000 + 12000 + 1200);
	b.tasto(60, 90, true);
	b.fino_a(96000 + 24000 + 1200);
	b.tasto(60, 0, false);
	// passo 6 suonato in anticipo (1504 prima): si salta in questo giro
	b.fino_a(96000 + 30000 - 1504);
	b.tasto(65, 80, true); b.fino_a(96000 + 30000 + 2400); b.tasto(65, 0, false);	// 3,9 tick: 4
	const NotaSeq* n60 = b.cerca(1, 2, 60), *n65 = b.cerca(1, 5, 65);
	CONTROLLA(n60 && n60->velocity == 90 && n60->durata == 12, "nota 60: passo 3, durata 12 (%d)", n60 ? n60->durata : -1);
	CONTROLLA(n65 && n65->durata == 4, "nota 65 in anticipo: passo 6, durata 4 (%d)", n65 ? n65->durata : -1);
	CONTROLLA(b.cerca(1, 0, 48) != nullptr, "registrando si e' persa la nota di prima");
	CONTROLLA(b.cerca(1, 15, 70) == nullptr && b.cerca(1, 0, 70) == nullptr, "registrata una nota durante l'attesa");
	b.fino_a(96000 * 2);
	int doppie = 0;
	for (const Ev& e : b.accese(1)) doppie += e.d1 == 65;
	CONTROLLA(doppie == 0, "nota registrata in anticipo suonata anche dal sequencer nello stesso giro");
	// giro dopo: le tre note suonano; la registrazione e' ancora accesa
	b.fino_a(96000 * 3);
	int n48 = 0, n60b = 0, n65b = 0;
	for (const Ev& e : b.accese(1)) if (e.t >= 96000 * 2) { n48 += e.d1 == 48; n60b += e.d1 == 60; n65b += e.d1 == 65; }
	CONTROLLA(n48 == 1 && n60b == 1 && n65b == 1, "giro dopo: %d %d %d", n48, n60b, n65b);
	CONTROLLA(b.s.rec == REC_SI, "la registrazione si e' spenta da sola");
	// la stessa nota sullo stesso passo si riscrive
	b.fino_a(96000 * 3 + 12000);
	b.tasto(60, 40, true); b.fino_a(96000 * 3 + 12000 + 3008); b.tasto(60, 0, false);
	CONTROLLA(b.note_passo(1, 2) == 1 && b.cerca(1, 2, 60) && b.cerca(1, 2, 60)->velocity == 40, "stessa nota: riscritta (%d note)", b.note_passo(1, 2));
	// passo pieno: la quinta nota si perde
	for (int k = 0; k < 4; k++) b.metti(1, 8, 80 + k, 100, 2);
	uint32_t perse = b.s.note_perse;
	b.fino_a(96000 * 4 + 48000); b.tasto(90, 100, true); b.tasto(90, 0, false);
	CONTROLLA(b.s.note_perse == perse + 1 && !b.cerca(1, 8, 90), "passo pieno: note perse %u", b.s.note_perse);
	// spenta: le note non si scrivono piu'
	b.comando(SC_REGISTRA, 0);
	b.fino_a(96000 * 4 + 60000); b.tasto(91, 100, true); b.tasto(91, 0, false);
	CONTROLLA(b.s.rec == REC_NO && !b.cerca(1, 10, 91), "registrazione spenta: nota scritta");
	printf("registrazione: attesa con 4 click, note aggiunte sul passo piu' vicino, durate, riscrittura, passo pieno\n");
}

// REPLACE (il modo di partenza): dove si suona le note vecchie del passo se ne vanno (un accordo resta intero,
// anche suonato a cavallo del passo), dove non si suona restano; al giro dopo si sostituisce di nuovo
static void prova_sostituisci()
{
	Banco b;
	CONTROLLA(b.s.sostituisci, "REPLACE non e' il modo di partenza");
	b.metti(1, 0, 48, 100, 3); b.metti(1, 0, 52, 100, 3); b.metti(1, 2, 55, 100, 3); b.metti(1, 4, 57, 100, 3);
	b.comando(SC_SCEGLI, 1);
	b.comando(SC_REGISTRA, 1);
	auto suona = [&](long t, int nota) { b.fino_a(t); b.tasto(nota, 90, true); b.fino_a(t + 1008); b.tasto(nota, 0, false); };
	suona(96000 + 16, 60);											// passo 1: via 48 e 52
	suona(96000 + 1504, 64);										// stesso passo: si aggiunge
	suona(96000 + 12000 - 2512, 67);								// passo 3 in anticipo...
	suona(96000 + 12000 + 1504, 71);								// ... e in ritardo: lo stesso accordo
	CONTROLLA(b.note_passo(1, 0) == 2 && b.cerca(1, 0, 60) && b.cerca(1, 0, 64), "REPLACE passo 1: %d note", b.note_passo(1, 0));
	CONTROLLA(b.note_passo(1, 2) == 2 && b.cerca(1, 2, 67) && b.cerca(1, 2, 71) && !b.cerca(1, 2, 55), "REPLACE accordo a cavallo del passo 3: %d note", b.note_passo(1, 2));
	CONTROLLA(b.note_passo(1, 4) == 1 && b.cerca(1, 4, 57), "REPLACE: il passo 5 non suonato ha perso la sua nota");
	suona(192000 + 16, 62);											// giro dopo, passo 1: sostituisce di nuovo
	CONTROLLA(b.note_passo(1, 0) == 1 && b.cerca(1, 0, 62), "REPLACE giro dopo: %d note sul passo 1", b.note_passo(1, 0));
	b.comando(SC_SOSTITUISCI, 0);									// OVERDUB: si aggiunge
	suona(192000 + 24000 + 16, 65);
	CONTROLLA(b.note_passo(1, 4) == 2 && b.cerca(1, 4, 57) && b.cerca(1, 4, 65), "OVERDUB sul passo 5: %d note", b.note_passo(1, 4));
	CONTROLLA(b.note_passo(1, 2) == 2, "il passo 3 non suonato e' cambiato");
	printf("REPLACE: sostituisce dove si suona (accordo intero anche a cavallo del passo), resta dove non si suona; OVERDUB\n");
}

// QUANT: in registrazione la nota cade sul passo della griglia (1/4, 1/8) piu' vicino; REPLACE svuota quel passo
static void prova_quant()
{
	Banco b;
	b.metti(1, 0, 48, 100, 3); b.metti(1, 2, 55, 100, 3); b.metti(1, 4, 57, 100, 3);
	b.comando(SC_SCEGLI, 1);
	b.comando(SC_QUANT, 4);
	CONTROLLA(b.s.quant == 4, "QUANT 1/4: %d", b.s.quant);
	b.comando(SC_REGISTRA, 1);
	auto suona = [&](long t, int nota) { b.fino_a(t); b.tasto(nota, 90, true); b.fino_a(t + 1008); b.tasto(nota, 0, false); };
	const long R = 96000;											// dopo la battuta di attesa; un passo = 6000 campioni
	suona(R + 6512, 60);											// passo 2,1 -> 1/4 sul passo 1
	suona(R + 11008, 64);											// passo 2,8 -> ancora il passo 1: stesso accordo
	suona(R + 13008, 67);											// passo 3,2 -> passo 5
	CONTROLLA(b.note_passo(1, 0) == 2 && b.cerca(1, 0, 60) && b.cerca(1, 0, 64), "QUANT 1/4: passo 1 con %d note", b.note_passo(1, 0));
	CONTROLLA(b.note_passo(1, 4) == 1 && b.cerca(1, 4, 67) && b.cerca(1, 2, 55) && b.note_passo(1, 1) == 0, "QUANT 1/4: passo 5 o passi in mezzo");
	b.fino_a(R + 40000);
	b.comando(SC_QUANT, 2);
	suona(R + 52000, 69);											// passo 9,7 -> 1/8 sul passo 9
	suona(R + 59008, 71);											// passo 10,8 -> passo 11
	CONTROLLA(b.cerca(1, 8, 69) && b.cerca(1, 10, 71) && b.note_passo(1, 9) == 0, "QUANT 1/8: passi 9 e 11");
	b.comando(SC_QUANT, 3);
	CONTROLLA(b.s.quant == 2, "QUANT 3 non valido: %d", b.s.quant);
	b.comando(SC_QUANT, 0);
	CONTROLLA(b.s.quant == 1, "QUANT 0 non valido: %d", b.s.quant);
	// a passi: accordo lungo la griglia, il cursore salta di tanti passi, la pausa pure
	Banco a;
	a.comando(SC_QUANT, 2);
	a.comando(SC_A_PASSI, 1);
	a.tasto(60, 100, true); a.tasto(60, 0, false);
	CONTROLLA(a.s.passo == 2 && a.cerca(0, 0, 60) && a.cerca(0, 0, 60)->durata == 2 * SEQ_TICK_PASSO - 1, "a passi 1/8: passo %d", a.s.passo);
	a.metti(0, 3, 50, 100, 3);
	a.comando(SC_PAUSA, 0);
	CONTROLLA(a.s.passo == 4 && a.note_passo(0, 3) == 0, "pausa 1/8: passo %d", a.s.passo);
	a.comando(SC_QUANT, 4);
	a.tasto(62, 100, true); a.tasto(62, 0, false);
	CONTROLLA(a.s.passo == 8 && a.cerca(0, 4, 62)->durata == 4 * SEQ_TICK_PASSO - 1, "a passi 1/4: passo %d", a.s.passo);
	printf("QUANT: registrazione su 1/4 e 1/8 (REPLACE sul passo della griglia), a passi e pausa lunghi quanto la griglia\n");
}

// registrazione accesa mentre gira: parte alla battuta; cambiando traccia si registra sulla nuova, che suona
static void prova_registra_in_moto()
{
	Banco b;
	b.s.song[0].lunghezza = 32;
	b.metti(0, 0, 40, 100, 2);
	b.comando(SC_TRACCIA, 0);
	b.fino_a(6000 * 3);
	b.comando(SC_SCEGLI, 3);
	b.comando(SC_REGISTRA, 1);										// passo 4: finisce questa battuta, conta la dopo
	CONTROLLA(b.s.rec == REC_ATTESA && b.s.attesa == 0 && b.s.attesa_battute == 2, "in moto: attesa di %d battute", b.s.attesa_battute);
	CONTROLLA(seq_tick_attesa(b.s) == 192 - 18, "conto alla rovescia: %d tick (attesi 174)", seq_tick_attesa(b.s));
	b.fino_a(6000 * 6); b.tasto(50, 100, true); b.tasto(50, 0, false);
	CONTROLLA(seq_vuota(b.s.song[0].traccia[3]), "registrato durante l'attesa");
	b.fino_a(96000 + 16);
	CONTROLLA(b.s.rec == REC_ATTESA && seq_tick_attesa(b.s) == 95, "alla prima battuta registra gia' (attesa: %d tick)", seq_tick_attesa(b.s));
	b.fino_a(192000 + 16);
	CONTROLLA(b.s.rec == REC_SI && b.s.accesa[3] && seq_tick_attesa(b.s) == 0, "dopo la battuta intera di attesa: registra e la traccia 4 suona");
	auto cl = b.di(SEQ_CLICK);										// metronomo spento: il click solo nell'attesa
	CONTROLLA(cl.size() == 7 && cl[0].t == 24000 && cl[3].t == 96000 && cl[3].d1 == 1 && cl[6].t == 168000 && cl[0].d2 == SEQ_CLICK_LIVELLO_INIZIO,
			  "click dell'attesa: %zu", cl.size());
	const long R = 192000;
	b.fino_a(R + 12000); b.tasto(52, 100, true); b.fino_a(R + 15008); b.tasto(52, 0, false);
	CONTROLLA(b.cerca(3, 2, 52) != nullptr, "nota sulla traccia 4, passo 3");
	b.comando(SC_SCEGLI, 5);
	CONTROLLA(b.s.accesa[5], "registrando, la traccia scelta nuova non suona");
	b.fino_a(R + 24000); b.tasto(55, 100, true); b.fino_a(R + 27008); b.tasto(55, 0, false);
	CONTROLLA(b.cerca(5, 4, 55) != nullptr && !b.cerca(3, 4, 55), "nota dopo il cambio di traccia: non sulla traccia 6");
	b.comando(SC_CANCELLA, 5);
	CONTROLLA(seq_vuota(b.s.song[0].traccia[5]) && !seq_vuota(b.s.song[0].traccia[3]), "CANCELLA");
	// chiesta proprio all'inizio di una battuta: quella battuta e' l'attesa
	b.comando(SC_REGISTRA, 0);
	b.fino_a(R + 96000);											// prossimo tick = passo 17
	b.comando(SC_REGISTRA, 1);
	CONTROLLA(b.s.attesa_battute == 2 && seq_tick_attesa(b.s) == 96, "all'inizio della battuta: %d battute, %d tick", b.s.attesa_battute, seq_tick_attesa(b.s));
	b.fino_a(R + 96000 + 16);
	CONTROLLA(b.s.rec == REC_ATTESA, "registra senza la battuta di attesa");
	b.fino_a(R + 192000 + 16);
	CONTROLLA(b.s.rec == REC_SI, "dopo una battuta: non registra");
	printf("registrazione in moto: una battuta intera di attesa col click, conto alla rovescia, traccia che cambia, cancella\n");
}

// metronomo: un click ogni semiminima (24 tick), accentato a inizio battuta
static void prova_click()
{
	Banco b;
	b.metti(0, 0, 60, 100, 2);
	b.comando(SC_CLICK, 1);
	b.comando(SC_TRACCIA, 0);
	b.fino_a(96000 * 2);
	auto cl = b.di(SEQ_CLICK);
	CONTROLLA(cl.size() == 8, "click: %zu in due battute", cl.size());
	for (size_t i = 0; i < cl.size(); i++) CONTROLLA(cl[i].t == (long)i * 24000 && cl[i].d1 == (i % 4 == 0), "click %zu: t %ld primo %d", i, cl[i].t, cl[i].d1);
	b.comando(SC_CLICK, 0);
	b.fino_a(96000 * 3);
	CONTROLLA(b.di(SEQ_CLICK).size() == 8, "click spento: suona ancora");
	printf("metronomo: ogni semiminima, accento sul primo tempo, spento\n");
}

// a passi: accordo dei tasti premuti insieme, passo dopo quando si alzano tutti, pausa
static void prova_a_passi()
{
	Banco b;
	b.comando(SC_SCEGLI, 2);
	b.comando(SC_A_PASSI, 1);
	CONTROLLA(b.s.stato == SEQ_A_PASSI && b.s.passo == 0, "a passi");
	b.tasto(60, 100, true); b.tasto(64, 90, true); b.tasto(60, 0, false);
	CONTROLLA(b.s.passo == 0, "un tasto ancora giu': il passo non avanza");
	b.tasto(64, 0, false);
	CONTROLLA(b.s.passo == 1 && b.note_passo(2, 0) == 2 && b.cerca(2, 0, 64) && b.cerca(2, 0, 64)->durata == SEQ_DURATA_PASSO, "accordo sul passo 1");
	b.comando(SC_PAUSA, 0);
	b.tasto(67, 100, true); b.tasto(67, 0, false);
	CONTROLLA(b.note_passo(2, 1) == 0 && b.cerca(2, 2, 67) && b.s.passo == 3, "pausa, poi passo 3");
	CONTROLLA(seq_vuota(b.s.song[0].traccia[0]), "a passi sulla traccia sbagliata");
	b.comando(SC_A_PASSI, 0);
	CONTROLLA(b.s.stato == SEQ_FERMO, "fine a passi");
	printf("a passi: accordo, avanzamento, pausa, traccia scelta\n");
}

// song: a fermo subito, in moto a fine giro; suoni e volumi delle tracce allo strumento
static void prova_song()
{
	Banco b;
	b.comando(SC_SONG, 2);
	CONTROLLA(b.s.corrente == 2, "song a fermo: subito");
	CONTROLLA(b.ev.size() == 2 * SEQ_TRACCE, "song: %zu messaggi (attesi suono e volume di 6 tracce)", b.ev.size());
	for (int t = 0; t < SEQ_TRACCE && b.ev.size() == 2 * SEQ_TRACCE; t++)
		CONTROLLA(b.ev[2 * t].st == (0xC0 | t) && b.ev[2 * t].d1 == b.s.song[2].traccia[t].suono && b.ev[2 * t + 1].st == (0xB0 | t) && b.ev[2 * t + 1].d1 == 11
				  && b.ev[2 * t + 1].d2 == b.s.song[2].traccia[t].volume, "song: traccia %d", t + 1);
	b.comando(SC_SONG, 0);
	b.s.song[0].lunghezza = 32;									// la battuta al passo 17 non e' la fine del giro
	b.metti(0, 0, 60, 100, 2);
	b.comando(SC_TRACCIA, 0);
	b.fino_a(6000 * 4);
	b.comando(SC_SONG, 1);
	CONTROLLA(b.s.corrente == 0 && b.s.prossima == 1, "song in moto: a fine giro");
	b.fino_a(96000 + 16);
	CONTROLLA(b.s.corrente == 0, "song cambiata alla battuta invece che a fine giro");
	b.fino_a(2 * 96000 + 16);
	CONTROLLA(b.s.corrente == 1 && b.s.prossima < 0, "song cambiata a fine giro (%d)", b.s.corrente);
	b.ev.clear();
	b.comando(SC_SCEGLI, 4);
	b.comando(SC_SUONO, 33); b.comando(SC_VOLUME, 77);
	CONTROLLA(b.s.song[1].traccia[4].suono == 33 && b.s.song[1].traccia[4].volume == 77, "suono e volume salvati nella traccia");
	CONTROLLA(b.ev.size() == 2 && b.ev[0].st == 0xC4 && b.ev[0].d1 == 33 && b.ev[1].st == 0xB4 && b.ev[1].d2 == 77, "suono e volume allo strumento");
	b.comando(SC_BPM, 250); b.comando(SC_LUNGHEZZA, 0);
	CONTROLLA(b.s.song[1].bpm == SEQ_BPM_MAX && b.s.song[1].lunghezza == 1, "limiti di BPM e passi");
	printf("song: a fermo subito, in moto a fine giro, suoni e volumi delle tracce, limiti\n");
}

// impostazioni: volume di una traccia senza cambiare la scelta, livello del click, solo tempo interno
static void prova_impostazioni()
{
	Banco b;
	b.comando(SC_SCEGLI, 1);
	b.comando(SC_VOLUME_TRACCIA + 4, 66);
	CONTROLLA(b.s.song[0].traccia[4].volume == 66 && b.s.scelta == 1 && b.ev.size() == 1 && b.ev[0].st == 0xB4 && b.ev[0].d1 == 11 && b.ev[0].d2 == 66,
			  "volume della traccia 5");
	b.comando(SC_CLICK_LIVELLO, 3); b.comando(SC_CLICK, 1);
	b.metti(0, 0, 60, 100, 2);
	b.comando(SC_TRACCIA, 0);
	b.fino_a(16);
	auto cl = b.di(SEQ_CLICK);
	CONTROLLA(cl.size() == 1 && cl[0].d2 == 3, "livello del click");
	b.comando(SC_CLICK_LIVELLO, 99);
	CONTROLLA(b.s.click_livello == SEQ_CLICK_LIVELLO_MAX, "livello del click oltre il massimo");
	b.comando(SC_FERMA, 0);
	b.reale(0xF8);
	CONTROLLA(seq_esterno(b.s), "clock MIDI non visto");
	b.comando(SC_CLOCK, 1);
	CONTROLLA(!seq_esterno(b.s), "solo tempo interno: non passa subito al tempo interno");
	b.reale(0xF8); b.reale(0xFA);
	CONTROLLA(!seq_esterno(b.s) && b.s.stato == SEQ_FERMO, "solo tempo interno: il clock MIDI comanda ancora");
	b.comando(SC_CLOCK, 0);
	b.reale(0xF8); b.reale(0xFA);
	CONTROLLA(seq_esterno(b.s) && b.s.stato == SEQ_SUONA, "clock automatico: il clock MIDI non comanda");
	printf("impostazioni: volume di una traccia, livello del click, clock interno / automatico\n");
}

// clock MIDI: i tick dal 0xF8, start = traccia scelta dal passo 1, stop
static void prova_clock()
{
	Banco b;
	b.metti(1, 0, 60, 100, 2); b.metti(1, 1, 62, 100, 2);
	b.comando(SC_SCEGLI, 1);
	b.reale(0xFA);
	CONTROLLA(seq_gira(b.s) && b.s.accesa[1], "start: la traccia scelta");
	for (int k = 0; k < 7; k++) { b.reale(0xF8); b.fino_a(b.ora + 320); }
	auto a = b.accese(1);
	CONTROLLA(a.size() == 2 && a[0].d1 == 60 && a[1].d1 == 62 && a[1].t == 6 * 320, "clock: note ai tick 0 e 6 (%zu)", a.size());
	b.fino_a(b.ora + 16000);										// meno di mezzo secondo senza 0xF8: fermo
	CONTROLLA(b.accese(1).size() == 2 && b.s.passo == 1 && b.s.tick == 1, "senza 0xF8 il sequencer e' andato avanti da solo");
	b.reale(0xFC);
	CONTROLLA(b.s.stato == SEQ_FERMO, "stop");
	printf("clock MIDI: tick, start, stop\n");
}

// troppe note accese insieme: oltre SEQ_ACCESE si perdono e si contano
static void prova_troppe()
{
	Banco b;
	for (int t = 0; t < SEQ_TRACCE; t++)
		for (int k = 0; k < SEQ_NOTE; k++) { b.metti(t, 0, 30 + 4 * t + k, 100, 200); b.metti(t, 1, 80 + k, 100, 200); b.metti(t, 2, 90 + k, 100, 200); }
	b.comando(SC_TRACCIA, 0);
	for (int t = 1; t < SEQ_TRACCE; t++) b.s.accesa[t] = true;
	b.fino_a(6000 * 2 + 16);
	CONTROLLA(b.s.n_accese == SEQ_ACCESE && b.s.note_perse == 3 * SEQ_TRACCE * SEQ_NOTE - SEQ_ACCESE && b.accese().size() == SEQ_ACCESE,
			  "accese %d, perse %u", b.s.n_accese, b.s.note_perse);
	printf("note accese: al massimo %d, le altre contate\n", SEQ_ACCESE);
}

// file: andata e ritorno, guasti, il file del mini sequencer (PSQ1) diventa la song 1
static void prova_file()
{
	static Banco a, c, d;
	for (int g = 0; g < SEQ_SONG; g++) {
		a.s.song[g].bpm = (uint8_t)(60 + g); a.s.song[g].lunghezza = (uint8_t)(5 + g);
		for (int t = 0; t < SEQ_TRACCE; t++) { a.s.song[g].traccia[t].suono = (uint8_t)(g * 6 + t); a.s.song[g].traccia[t].volume = (uint8_t)(10 + t); }
	}
	a.s.corrente = 3; a.metti(5, 31, 99, 11, 222); a.metti(5, 63, 98, 12, 7); a.s.corrente = 0;
	a.s.click = true; a.s.click_livello = 4; a.s.solo_interno = true; a.s.sostituisci = false; a.s.quant = 4;	// SETUP
	static uint8_t buf[SEQ_BYTE];
	seq_scrivi(a.s, buf);
	CONTROLLA(seq_leggi(c.s, buf, SEQ_BYTE), "lettura");
	bool uguali = true;
	for (int g = 0; g < SEQ_SONG; g++) {
		uguali = uguali && c.s.song[g].bpm == a.s.song[g].bpm && c.s.song[g].lunghezza == a.s.song[g].lunghezza;
		for (int t = 0; t < SEQ_TRACCE; t++)
			uguali = uguali && c.s.song[g].traccia[t].suono == a.s.song[g].traccia[t].suono && c.s.song[g].traccia[t].volume == a.s.song[g].traccia[t].volume;
	}
	const NotaSeq& n = c.s.song[3].traccia[5].passo[31][0];
	const NotaSeq& n64 = c.s.song[3].traccia[5].passo[63][0];
	CONTROLLA(uguali && n.nota == 99 && n.velocity == 11 && n.durata == 222 && n64.nota == 98 && n64.durata == 7, "andata e ritorno");
	CONTROLLA(c.s.click && c.s.click_livello == 4 && c.s.solo_interno && !c.s.sostituisci && c.s.quant == 4, "impostazioni di SETUP non conservate");
	buf[3] = '3'; CONTROLLA(!seq_leggi(c.s, buf, SEQ_BYTE), "firma sbagliata accettata"); buf[3] = '2';
	{	// piu' passi di quelli che lo strumento ha: rifiutato anche se il file e' lungo abbastanza
		static uint8_t lungo[seq_byte_song(SEQ_PASSI + 1) + 6];
		memcpy(lungo, buf, SEQ_BYTE); lungo[4] = SEQ_PASSI + 1;
		CONTROLLA(!seq_leggi(c.s, lungo, sizeof lungo), "file con troppi passi accettato");
	}
	CONTROLLA(!seq_leggi(c.s, buf, SEQ_BYTE_SONG - 1), "file corto accettato");
	{	// file senza QUANT (5 byte di impostazioni) e file senza impostazioni: le song si leggono, il resto resta
		static Banco e;
		CONTROLLA(seq_leggi(e.s, buf, SEQ_BYTE - 1) && e.s.click_livello == 4 && e.s.quant == SEQ_QUANT_INIZIO, "file senza QUANT");
		static Banco f;
		CONTROLLA(seq_leggi(f.s, buf, SEQ_BYTE_SONG) && f.s.song[3].traccia[5].passo[31][0].nota == 99, "file senza impostazioni non letto");
		CONTROLLA(!f.s.click && f.s.click_livello == SEQ_CLICK_LIVELLO_INIZIO && !f.s.solo_interno && f.s.sostituisci, "file senza impostazioni: impostazioni cambiate");
	}
	{	// file da 32 passi (fino al 19/12/2026, con le 5 impostazioni): note al loro posto, passi 33-64 vuoti
		static uint8_t w[seq_byte_song(32) + 5];
		memcpy(w, buf, SEQ_INTESTAZIONE); w[4] = 32;
		uint8_t* q = w + SEQ_INTESTAZIONE;
		const uint8_t* da = buf + SEQ_INTESTAZIONE;
		for (int g = 0; g < SEQ_SONG; g++) {
			*q++ = (uint8_t)(g == 2 ? 40 : da[0]); *q++ = da[1]; da += 2;	// lunghezza 40 = fuori scala: diventa 32
			for (int t = 0; t < SEQ_TRACCE; t++) {
				memcpy(q, da, seq_byte_traccia(32)); q += seq_byte_traccia(32); da += SEQ_BYTE_TRACCIA;
			}
		}
		memcpy(q, da, 5);
		static Banco h;
		h.metti(5, 40, 70, 70, 3);
		h.s.corrente = 3; h.metti(5, 50, 70, 70, 3); h.s.corrente = 0;
		CONTROLLA(seq_leggi(h.s, w, sizeof w), "file da 32 passi non letto");
		CONTROLLA(h.s.song[3].traccia[5].passo[31][0].nota == 99 && h.s.song[3].traccia[5].passo[50][0].velocity == 0
				  && h.s.song[2].lunghezza == 32 && h.s.song[1].lunghezza == 6 && h.s.click_livello == 4 && h.s.quant == SEQ_QUANT_INIZIO,
				  "file da 32 passi: note, passi in piu', lunghezze o impostazioni");
		CONTROLLA(!seq_leggi(h.s, w, sizeof w - 6), "file da 32 passi corto accettato");
	}
	// PSQ1 (32 passi): 8 pattern (lunghezza, bpm, note); il pattern 2 lungo 24, gli altri 8
	static uint8_t v[seq_byte_psq1(32)] = {};
	v[0] = 'P'; v[1] = 'S'; v[2] = 'Q'; v[3] = '1'; v[4] = 32; v[5] = SEQ_NOTE;
	const uint32_t PAT = seq_byte_traccia(32);
	for (int k = 0; k < 8; k++) { v[SEQ_INTESTAZIONE + k * PAT] = k == 1 ? 24 : 8; v[SEQ_INTESTAZIONE + k * PAT + 1] = 99; }
	uint8_t* nota = v + SEQ_INTESTAZIONE + 2 * PAT + 2 + 2 * (SEQ_NOTE * 3);	// pattern 3, passo 3
	nota[0] = 64; nota[1] = 100; nota[2] = 5;
	uint8_t* oltre = v + SEQ_INTESTAZIONE + 2 * PAT + 2 + 30 * (SEQ_NOTE * 3);	// pattern 3, passo 31: oltre la song (24)
	oltre[0] = 70; oltre[1] = 100; oltre[2] = 5;
	CONTROLLA(seq_leggi(d.s, v, sizeof v), "PSQ1 non letto");
	const Song& g = d.s.song[0];
	CONTROLLA(g.lunghezza == 24 && g.bpm == 99, "PSQ1: lunghezza %d bpm %d", g.lunghezza, g.bpm);
	CONTROLLA(g.traccia[2].passo[2][0].nota == 64 && g.traccia[2].passo[10][0].nota == 64 && g.traccia[2].passo[18][0].nota == 64 && g.traccia[2].passo[3][0].velocity == 0
			  && g.traccia[2].passo[30][0].velocity == 0,
			  "PSQ1: il pattern di 8 passi ripetuto sulla traccia 3");
	CONTROLLA(seq_vuota(d.s.song[1].traccia[0]) && d.s.song[1].lunghezza == SEQ_LUNGHEZZA_INIZIO, "PSQ1: le altre song di fabbrica");
	printf("file: andata e ritorno, guasti, PSQ1 -> song 1\n");
}

// ritorno alle song di fabbrica: ferma, song di fabbrica e suoni allo strumento; le impostazioni restano
static void prova_fabbrica()
{
	Banco b;
	b.s.click_livello = 3; b.s.sostituisci = false;
	b.s.song[4].bpm = 77; b.s.song[4].traccia[2].suono = 40;
	b.metti(1, 0, 60, 100, 2);
	b.comando(SC_SONG, 4); b.comando(SC_TRACCIA, 1); b.fino_a(6000);
	b.ev.clear();
	uint32_t prima = b.s.rifatte;
	b.comando(SC_FABBRICA, 0);
	CONTROLLA(b.s.stato == SEQ_FERMO && b.s.corrente == 0 && b.s.rifatte == prima + 1, "fabbrica: fermo sulla song 1");
	CONTROLLA(b.s.song[4].bpm == SEQ_BPM_INIZIO && b.s.song[4].traccia[2].suono == SEQ_SUONI_INIZIO[2] && b.s.song[0].bpm == 112
			  && !seq_vuota(b.s.song[0].traccia[1]), "fabbrica: song non di fabbrica");
	CONTROLLA(b.s.click_livello == 3 && !b.s.sostituisci, "fabbrica: le impostazioni non devono cambiare");
	CONTROLLA(b.di(0xC0).size() == 1 && b.ev.size() >= 2 * SEQ_TRACCE && b.ev.back().st == (0xB0 | (SEQ_TRACCE - 1)), "fabbrica: suoni e volumi non annunciati");
	printf("ritorno alle song di fabbrica: fermo, song 1, suoni annunciati, impostazioni conservate\n");
}

// psynth: la tastiera suona la parte della traccia scelta (il rilascio va dove era stata premuta), il cambio
// di programma e il CC 11 sono suono e volume della traccia scelta, il click si sente
static Psynth psynth;
static void prova_psynth()
{
	psynth_inizia(psynth);
	bool avvio = true;												// all'accensione ogni parte ha il suono della sua traccia
	for (int t = 0; t < SEQ_TRACCE; t++)
		for (const Parametro& q : PARAMETRI) avvio = avvio && psynth.strumento.parti[t].suono.*q.campo == psynth.memorie.m[seq_song(psynth.seq).traccia[t].suono].s.*q.campo;
	CONTROLLA(avvio, "accensione: le parti non hanno i suoni delle tracce");
	int16_t buf[2 * VOCE_BLOCCO];
	auto giro = [&]() { psynth_riempi(psynth, buf, VOCE_BLOCCO); };
	psynth_comando_seq(psynth, SC_SCEGLI, 3); giro();
	psynth_messaggio(psynth, 0x90, 60, 100); giro();
	int v = -1;
	for (int i = 0; i < NUM_VOCI; i++) if (voce_attiva(psynth.strumento.voci[i]) && psynth.strumento.voci[i].nota == 60) v = i;
	CONTROLLA(v >= 0 && psynth.strumento.parte[v] == 3, "tastiera: parte %d invece della 4", v >= 0 ? psynth.strumento.parte[v] : -1);
	psynth_comando_seq(psynth, SC_SCEGLI, 1); giro();
	psynth_messaggio(psynth, 0x85, 60, 0); giro();				// canale qualunque: va dove era stata premuta
	CONTROLLA(v >= 0 && !psynth.strumento.premuta[v], "rilascio dopo il cambio di traccia: nota rimasta giu'");
	psynth_messaggio(psynth, 0xC7, 20, 0); giro();
	CONTROLLA(seq_song(psynth.seq).traccia[1].suono == 20 && psynth.suono == 20, "cambio di programma: non e' il suono della traccia scelta");
	bool uguale = true;
	for (const Parametro& q : PARAMETRI) uguale = uguale && psynth.strumento.parti[1].suono.*q.campo == psynth.memorie.m[20].s.*q.campo;
	CONTROLLA(uguale, "cambio di programma: la parte 2 non ha il suono 20");
	psynth_messaggio(psynth, 0xB9, CC_VOLUME_PARTE, 44); giro();
	CONTROLLA(psynth.strumento.parti[1].volume == 44 && seq_song(psynth.seq).traccia[1].volume == 44, "CC 11: volume della traccia scelta");
	// il click si sente (a strumento muto)
	for (int i = 0; i < 20000; i++) giro();
	psynth_comando_seq(psynth, SC_CLICK_LIVELLO, 2); psynth_comando_seq(psynth, SC_CLICK, 1); psynth_comando_seq(psynth, SC_TRACCIA, 5);
	int picco = 0;
	for (int i = 0; i < 100; i++) { giro(); for (int16_t x : buf) if (abs(x) > picco) picco = abs(x); }
	CONTROLLA(picco > 1000 && picco < 2000, "click a livello 2: picco %d", picco);
	psynth_comando_seq(psynth, SC_CLICK_LIVELLO, 8);
	picco = 0;													// un tempo intero (112 BPM: 1607 blocchi): c'e' un click
	for (int i = 0; i < 1700; i++) { giro(); for (int16_t x : buf) if (abs(x) > picco) picco = abs(x); }
	CONTROLLA(picco > 4000, "click a livello 8: picco %d", picco);
	printf("psynth: tastiera sulla traccia scelta, rilascio, programma e volume della traccia, click\n");
}

int main()
{
	prova_tempo();
	prova_tracce();
	prova_registra();
	prova_sostituisci();
	prova_quant();
	prova_registra_in_moto();
	prova_click();
	prova_a_passi();
	prova_song();
	prova_clock();
	prova_impostazioni();
	prova_troppe();
	prova_file();
	prova_fabbrica();
	prova_psynth();
	if (errori) { printf("FALLITA: %d errori\n", errori); return 1; }
	printf("TUTTO BENE\n");
	return 0;
}
