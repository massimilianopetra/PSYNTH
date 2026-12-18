// sequencer.h - il mini sequencer: 8 pattern da 1-32 passi (sedicesimi), ogni passo un accordo fino a 4 note
// con velocity e durata. Codice portabile (PC e Pico), solo interi, tutto inline.
//
// Sta sul "core audio" (come lo strumento): i comandi del pannello (0xF4 cmd valore), il clock MIDI (0xF8,
// 0xFA start, 0xFB continue, 0xFC stop) e i tasti della tastiera arrivano dalla coda e si applicano all'inizio
// del blocco; il tempo interno si conta in campioni (l'audio e' l'orologio, nessuna deriva). Le note che il
// sequencer suona escono come messaggi MIDI verso lo strumento (funzione "suona" passata da chi chiama).
//
// Tempo: 24 tick per semiminima come il clock MIDI, 6 tick per passo. Con il clock MIDI che arriva (un 0xF8
// negli ultimi SEQ_ESTERNO_SCADE campioni) i tick li da' il clock; senza, il tempo interno (BPM del pattern).
//
// Stati: FERMO; SUONA (gira ad anello); REGISTRA (un giro in tempo reale: il pattern si svuota, le note
// suonate vanno sul passo piu' vicino, poi suona); A_PASSI (a fermo: accordo = tasti premuti insieme, quando
// si alzano tutti si passa al passo dopo; PAUSA = passo vuoto).
// Lanciare un pattern mentre ne suona un altro: parte a fine giro (anche la registrazione). Rilanciare quello
// che suona: si ferma. Fermare non torna all'inizio (0xFB riprende da li'); partire si'.

#pragma once
#include <stdint.h>
#include <string.h>
#include "tabelle.h"

constexpr int SEQ_PATTERN = 8;
constexpr int SEQ_PASSI = 32;
constexpr int SEQ_NOTE = 4;					// note per passo
constexpr int SEQ_TICK_PASSO = 6;			// 24 per semiminima = sedicesimo da 6
constexpr int SEQ_BPM_MIN = 40, SEQ_BPM_MAX = 240;
constexpr int SEQ_BPM_INIZIO = 120, SEQ_LUNGHEZZA_INIZIO = 16;
constexpr int SEQ_DURATA_PASSO = 5;			// inserimento a passi: 5/6 del passo (staccato appena)
constexpr int SEQ_ACCESE = 32;				// note del sequencer che suonano insieme, al massimo
constexpr int32_t SEQ_TICK_BPM = FREQ_CAMPIONAMENTO * 60 / 24;	// campioni di un tick a 1 BPM (120000)
constexpr uint32_t SEQ_ESTERNO_SCADE = FREQ_CAMPIONAMENTO / 2;	// mezzo secondo senza 0xF8 = clock perso

// comandi del pannello: messaggio 0xF4 (non usato dal MIDI) comando valore
enum ComandoSeq : uint8_t {
	SC_LANCIA = 1,		// valore = pattern: parte (o a fine giro, o si ferma se e' quello che suona)
	SC_FERMA,			// ferma (resta dov'e')
	SC_REGISTRA,		// valore = pattern: un giro di registrazione in tempo reale
	SC_A_PASSI,			// valore = pattern: inserimento a passi dal passo 1
	SC_PAUSA,			// inserimento a passi: passo vuoto
	SC_BPM,				// valore = BPM del pattern scelto (40-240)
	SC_LUNGHEZZA,		// valore = passi del pattern scelto (1-32)
	SC_SCEGLI,			// valore = pattern mostrato e modificato dal pannello
	SC_CANCELLA,		// valore = pattern da svuotare (lunghezza e tempo restano)
};
enum StatoSeq : int32_t { SEQ_FERMO, SEQ_SUONA, SEQ_REGISTRA, SEQ_A_PASSI };

struct NotaSeq { uint8_t nota, velocity, durata; };	// velocity 0 = posto vuoto; durata in tick (1-255)
struct Pattern { uint8_t lunghezza, bpm; NotaSeq passo[SEQ_PASSI][SEQ_NOTE]; };

struct Sequencer {
	Pattern pattern[SEQ_PATTERN];
	int32_t stato = SEQ_FERMO;
	int32_t corrente = 0;			// pattern che suona / si registra
	int32_t prossimo = -1;			// pattern che partira' a fine giro (-1 = nessuno)
	bool prossimo_registra = false;
	int32_t scelto = 0;				// pattern che il pannello mostra e modifica
	int32_t passo = 0, tick = 0;	// il prossimo tick da eseguire
	bool appena_partito = false;	// il primo tick del giro non e' una "fine giro"
	uint32_t acc = 0;				// tempo interno: campioni dall'ultimo tick, Q16
	uint32_t dal_clock = SEQ_ESTERNO_SCADE;	// campioni dall'ultimo 0xF8
	uint32_t periodo_esterno = 0;	// campioni fra due 0xF8, Q16 (media), per il display e la registrazione
	struct Accesa { uint8_t nota, resta; } accese[SEQ_ACCESE];
	int32_t n_accese = 0;
	struct Tenuta { uint8_t nota, passo, posto; int32_t inizio; } tenute[SEQ_NOTE * 2];	// registrazione
	int32_t n_tenute = 0;
	uint8_t salta[SEQ_PASSI] = {};	// note scritte durante il giro su un passo non ancora suonato: si saltano
	uint32_t giu[4] = {};			// inserimento a passi: tasti abbassati in questo stato (128 bit)
	int32_t tasti_giu = 0;
	uint32_t note_perse = 0;		// passi pieni o troppe note accese
};

inline bool seq_esterno(const Sequencer& s) { return s.dal_clock < SEQ_ESTERNO_SCADE; }
inline bool seq_gira(const Sequencer& s) { return s.stato == SEQ_SUONA || s.stato == SEQ_REGISTRA; }
inline int seq_limita(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
// campioni di un tick (Q16) a questo tempo
inline uint32_t seq_periodo(int bpm) { return (uint32_t)(((uint64_t)SEQ_TICK_BPM << 16) / (uint32_t)seq_limita(bpm, SEQ_BPM_MIN, SEQ_BPM_MAX)); }

inline void seq_svuota(Pattern& p) { memset(p.passo, 0, sizeof p.passo); }

// i pattern di fabbrica: quattro giri nostri in La minore a 112 BPM, gli altri vuoti
inline void seq_fabbrica(Sequencer& s)
{
	struct N { uint8_t pat, passo, nota, vel, durata; };
	static const N note[] = {
		// 1: basso
		{0,0,33,110,5}, {0,3,33,80,2}, {0,6,45,95,2}, {0,8,31,110,5}, {0,10,43,80,2}, {0,12,36,105,5}, {0,14,40,90,4},
		// 2: accordi a colpi, La- Fa Do Sol
		{1,0,57,110,9}, {1,0,60,110,9}, {1,0,64,110,9}, {1,3,57,80,4}, {1,3,60,80,4}, {1,3,64,80,4}, {1,6,57,100,10}, {1,6,60,100,10}, {1,6,64,100,10},
		{1,8,57,110,9}, {1,8,60,110,9}, {1,8,65,110,9}, {1,11,57,80,4}, {1,11,60,80,4}, {1,11,65,80,4}, {1,14,57,100,10}, {1,14,60,100,10}, {1,14,65,100,10},
		{1,16,55,110,9}, {1,16,60,110,9}, {1,16,64,110,9}, {1,19,55,80,4}, {1,19,60,80,4}, {1,19,64,80,4}, {1,22,55,100,10}, {1,22,60,100,10}, {1,22,64,100,10},
		{1,24,55,110,9}, {1,24,59,110,9}, {1,24,62,110,9}, {1,27,55,80,4}, {1,27,59,80,4}, {1,27,62,80,4}, {1,30,55,100,10}, {1,30,59,100,10}, {1,30,62,100,10},
		// 3: arpeggio a sedicesimi
		{2,0,57,110,4}, {2,1,60,70,4}, {2,2,64,85,4}, {2,3,69,70,4}, {2,4,72,105,4}, {2,5,69,70,4}, {2,6,64,85,4}, {2,7,60,70,4},
		{2,8,53,110,4}, {2,9,57,70,4}, {2,10,60,85,4}, {2,11,65,70,4}, {2,12,69,105,4}, {2,13,65,70,4}, {2,14,60,85,4}, {2,15,57,70,4},
		// 4: accordi lunghi La-7 Fa7+
		{3,0,57,90,93}, {3,0,60,90,93}, {3,0,64,90,93}, {3,0,67,90,93},
		{3,16,53,90,93}, {3,16,57,90,93}, {3,16,60,90,93}, {3,16,64,90,93},
	};
	for (int k = 0; k < SEQ_PATTERN; k++) {
		Pattern& p = s.pattern[k];
		seq_svuota(p);
		p.lunghezza = k == 1 || k == 3 ? 32 : SEQ_LUNGHEZZA_INIZIO;
		p.bpm = k < 4 ? 112 : SEQ_BPM_INIZIO;
	}
	for (const N& n : note) {
		NotaSeq* posti = s.pattern[n.pat].passo[n.passo];
		for (int k = 0; k < SEQ_NOTE; k++)
			if (!posti[k].velocity) { posti[k] = { n.nota, n.vel, n.durata }; break; }
	}
}

inline void seq_inizia(Sequencer& s)
{
	s = Sequencer();
	seq_fabbrica(s);
}

// ---- note suonate dal sequencer ----

template <class F> inline void seq_spegni_tutte(Sequencer& s, F&& suona)
{
	for (int i = 0; i < s.n_accese; i++) suona(0x80, s.accese[i].nota, 0);
	s.n_accese = 0;
}

template <class F> inline void seq_accendi(Sequencer& s, const NotaSeq& n, F&& suona)
{
	// la stessa nota ancora accesa: si spegne prima (se no il suo rilascio taglierebbe quella nuova)
	for (int i = 0; i < s.n_accese; i++)
		if (s.accese[i].nota == n.nota) { suona(0x80, n.nota, 0); s.accese[i] = s.accese[--s.n_accese]; break; }
	if (s.n_accese == SEQ_ACCESE) { s.note_perse++; return; }
	suona(0x90, n.nota, n.velocity);
	s.accese[s.n_accese++] = { n.nota, (uint8_t)(n.durata ? n.durata : 1) };
}

// ---- posizione nel giro e registrazione ----

inline int32_t seq_giro(const Sequencer& s) { return s.pattern[s.corrente].lunghezza * SEQ_TICK_PASSO * 256; }

// dove siamo nel giro, in 1/256 di tick: l'ultimo tick eseguito piu' la frazione passata. Non riportato nel
// giro: prima del primo tick del giro vale fino a -256 (siamo ancora alla fine del giro prima)
inline int32_t seq_posizione_assoluta(const Sequencer& s)
{
	uint32_t fr = 0;
	if (seq_esterno(s)) { if (s.periodo_esterno) fr = (uint32_t)(((uint64_t)s.dal_clock << 24) / s.periodo_esterno); }
	else fr = (uint32_t)(((uint64_t)s.acc << 8) / seq_periodo(s.pattern[s.corrente].bpm));
	if (fr > 256) fr = 256;
	return (s.passo * SEQ_TICK_PASSO + s.tick - 1) * 256 + (int32_t)fr;
}

// la stessa riportata nel giro: 0 ... giro-1
inline int32_t seq_posizione(const Sequencer& s)
{
	int32_t giro = seq_giro(s), x = seq_posizione_assoluta(s) % giro;
	return x < 0 ? x + giro : x;
}

inline void seq_chiudi(Sequencer& s, int i, int32_t pos)
{
	Sequencer::Tenuta& t = s.tenute[i];
	int32_t giro = seq_giro(s);
	int32_t d = ((pos - t.inizio) % giro + giro) % giro;
	d = (d + 128) >> 8;
	s.pattern[s.corrente].passo[t.passo][t.posto].durata = (uint8_t)seq_limita(d, 1, 255);
	s.tenute[i] = s.tenute[--s.n_tenute];
}

inline void seq_chiudi_tutte(Sequencer& s, int32_t pos) { while (s.n_tenute) seq_chiudi(s, 0, pos); }

inline void seq_registra_tasto(Sequencer& s, int nota, int vel, bool giu_)
{
	int32_t assoluta = seq_posizione_assoluta(s), pos = seq_posizione(s);
	if (!giu_) {
		for (int i = 0; i < s.n_tenute; i++) if (s.tenute[i].nota == nota) { seq_chiudi(s, i, pos); return; }
		return;
	}
	if (s.n_tenute == (int)(sizeof s.tenute / sizeof s.tenute[0])) { s.note_perse++; return; }
	Pattern& p = s.pattern[s.corrente];
	// passo piu' vicino (da -256 in su: mai negativo; puo' essere = lunghezza, cioe' il primo del giro dopo)
	int32_t q = (assoluta + SEQ_TICK_PASSO * 128) / (SEQ_TICK_PASSO * 256);
	int passo = q % p.lunghezza;
	for (int k = 0; k < SEQ_NOTE; k++) {
		if (p.passo[passo][k].velocity) continue;
		p.passo[passo][k] = { (uint8_t)nota, (uint8_t)vel, 1 };
		// passo non ancora suonato in questo giro: si salta (la nota la sta gia' suonando chi registra)
		if (q * SEQ_TICK_PASSO >= s.passo * SEQ_TICK_PASSO + s.tick) s.salta[passo] |= (uint8_t)(1 << k);
		s.tenute[s.n_tenute++] = { (uint8_t)nota, (uint8_t)passo, (uint8_t)k, pos };
		return;
	}
	s.note_perse++;									// passo gia' pieno
}

inline void seq_a_passi_tasto(Sequencer& s, int nota, int vel, bool giu_)
{
	uint32_t bit = 1u << (nota & 31);
	uint32_t& g = s.giu[(nota >> 5) & 3];
	Pattern& p = s.pattern[s.corrente];
	if (giu_) {
		if (g & bit) return;
		g |= bit;
		if (s.tasti_giu++ == 0) memset(p.passo[s.passo], 0, sizeof p.passo[s.passo]);	// un accordo nuovo
		for (int k = 0; k < SEQ_NOTE; k++)
			if (!p.passo[s.passo][k].velocity) { p.passo[s.passo][k] = { (uint8_t)nota, (uint8_t)vel, SEQ_DURATA_PASSO }; return; }
		s.note_perse++;
		return;
	}
	if (!(g & bit)) return;								// abbassato prima: non e' di questo accordo
	g &= ~bit;
	if (--s.tasti_giu == 0) s.passo = (s.passo + 1) % p.lunghezza;
}

// tasto della tastiera (anche lo strumento lo suona: qui serve solo per registrare)
inline void seq_tasto(Sequencer& s, int nota, int vel, bool giu_)
{
	nota &= 127; vel &= 127;
	if (giu_ && vel == 0) giu_ = false;
	if (s.stato == SEQ_REGISTRA) seq_registra_tasto(s, nota, vel, giu_);
	else if (s.stato == SEQ_A_PASSI) seq_a_passi_tasto(s, nota, vel, giu_);
}

// ---- tempo ----

inline void seq_inizio_giro(Sequencer& s)
{
	if (s.appena_partito) { s.appena_partito = false; return; }
	if (s.stato == SEQ_REGISTRA) { seq_chiudi_tutte(s, 0); s.stato = SEQ_SUONA; }
	if (s.prossimo >= 0) {
		s.corrente = s.scelto = s.prossimo;
		s.prossimo = -1;
		memset(s.salta, 0, sizeof s.salta);
		if (s.prossimo_registra) { seq_svuota(s.pattern[s.corrente]); s.stato = SEQ_REGISTRA; s.prossimo_registra = false; }
	}
}

template <class F> inline void seq_tick(Sequencer& s, F&& suona)
{
	if (!seq_gira(s)) return;
	for (int i = 0; i < s.n_accese;) {				// note che finiscono
		if (--s.accese[i].resta == 0) { suona(0x80, s.accese[i].nota, 0); s.accese[i] = s.accese[--s.n_accese]; }
		else i++;
	}
	if (s.tick == 0) {								// inizio del passo
		if (s.passo == 0) seq_inizio_giro(s);
		const NotaSeq* posti = s.pattern[s.corrente].passo[s.passo];
		for (int k = 0; k < SEQ_NOTE; k++)
			if (posti[k].velocity && !(s.salta[s.passo] & (1 << k))) seq_accendi(s, posti[k], suona);
		s.salta[s.passo] = 0;
	}
	if (++s.tick == SEQ_TICK_PASSO) {
		s.tick = 0;
		if (++s.passo >= s.pattern[s.corrente].lunghezza) s.passo = 0;
	}
}

template <class F> inline void seq_parti(Sequencer& s, int n, F&& suona)
{
	seq_spegni_tutte(s, suona);
	s.n_tenute = 0;
	s.corrente = s.scelto = n;
	s.prossimo = -1;
	s.prossimo_registra = false;
	s.passo = s.tick = 0;
	s.appena_partito = true;
	s.acc = seq_periodo(s.pattern[n].bpm);			// primo tick subito (con il clock MIDI: al prossimo 0xF8)
	memset(s.salta, 0, sizeof s.salta);
	s.stato = SEQ_SUONA;
}

template <class F> inline void seq_ferma(Sequencer& s, F&& suona)
{
	if (s.stato == SEQ_REGISTRA) seq_chiudi_tutte(s, seq_posizione(s));
	seq_spegni_tutte(s, suona);
	s.prossimo = -1;
	s.prossimo_registra = false;
	s.stato = SEQ_FERMO;
}

// tempo interno: da chiamare a ogni blocco audio di "campioni" campioni, dopo i messaggi arrivati
template <class F> inline void seq_blocco(Sequencer& s, int campioni, F&& suona)
{
	if (s.dal_clock < SEQ_ESTERNO_SCADE) s.dal_clock += (uint32_t)campioni;
	if (seq_esterno(s) || !seq_gira(s)) return;		// col clock MIDI i tick li da' 0xF8
	uint32_t per = seq_periodo(s.pattern[s.corrente].bpm);
	while (s.acc >= per) { s.acc -= per; seq_tick(s, suona); }
	s.acc += (uint32_t)campioni << 16;
}

// messaggi di sistema in tempo reale (clock MIDI)
template <class F> inline void seq_tempo_reale(Sequencer& s, uint8_t st, F&& suona)
{
	switch (st) {
	case 0xF8:
		if (s.dal_clock > 0 && s.dal_clock < SEQ_ESTERNO_SCADE) {
			uint32_t p = s.dal_clock << 16;
			s.periodo_esterno = s.periodo_esterno ? s.periodo_esterno - (s.periodo_esterno >> 2) + (p >> 2) : p;
		}
		s.dal_clock = 0;
		seq_tick(s, suona);
		break;
	case 0xFA: seq_parti(s, s.scelto, suona); break;
	case 0xFB: if (s.stato == SEQ_FERMO) s.stato = SEQ_SUONA; break;
	case 0xFC: seq_ferma(s, suona); break;
	default: break;
	}
}

template <class F> inline void seq_comando(Sequencer& s, uint8_t cmd, uint8_t v, F&& suona)
{
	bool pat_ok = v < SEQ_PATTERN;
	Pattern& sc = s.pattern[s.scelto];
	switch (cmd) {
	case SC_LANCIA:
		if (!pat_ok) break;
		if (!seq_gira(s)) seq_parti(s, v, suona);
		else if (v == s.corrente) seq_ferma(s, suona);
		else { s.prossimo = s.scelto = v; s.prossimo_registra = false; }
		break;
	case SC_FERMA: seq_ferma(s, suona); break;
	case SC_REGISTRA:
		if (!pat_ok) break;
		if (seq_gira(s)) { s.prossimo = s.scelto = v; s.prossimo_registra = true; break; }
		seq_parti(s, v, suona);
		seq_svuota(s.pattern[v]);
		s.stato = SEQ_REGISTRA;
		break;
	case SC_A_PASSI:
		if (!pat_ok) break;
		seq_ferma(s, suona);
		s.corrente = s.scelto = v;
		s.passo = s.tick = 0;
		s.tasti_giu = 0;
		memset(s.giu, 0, sizeof s.giu);
		s.stato = SEQ_A_PASSI;
		break;
	case SC_PAUSA:
		if (s.stato != SEQ_A_PASSI) break;
		memset(s.pattern[s.corrente].passo[s.passo], 0, sizeof s.pattern[s.corrente].passo[s.passo]);
		s.passo = (s.passo + 1) % s.pattern[s.corrente].lunghezza;
		break;
	case SC_BPM: sc.bpm = (uint8_t)seq_limita(v, SEQ_BPM_MIN, SEQ_BPM_MAX); break;
	case SC_LUNGHEZZA:
		sc.lunghezza = (uint8_t)seq_limita(v, 1, SEQ_PASSI);
		if (s.stato == SEQ_A_PASSI && s.passo >= sc.lunghezza) s.passo = 0;
		break;
	case SC_SCEGLI: if (pat_ok) s.scelto = v; break;
	case SC_CANCELLA: if (pat_ok) seq_svuota(s.pattern[v]); break;
	default: break;
	}
}

// ---- conservazione (file sul PC, flash sul Pico): "PSQ1", passi, note, poi per pattern lunghezza, bpm e
// le note (nota, velocity, durata) passo per passo ----

constexpr uint32_t SEQ_INTESTAZIONE = 8;
constexpr uint32_t SEQ_BYTE = SEQ_INTESTAZIONE + SEQ_PATTERN * (2 + SEQ_PASSI * SEQ_NOTE * 3);

inline void seq_scrivi(const Sequencer& s, uint8_t* b)
{
	memset(b, 0, SEQ_BYTE);
	b[0] = 'P'; b[1] = 'S'; b[2] = 'Q'; b[3] = '1'; b[4] = SEQ_PASSI; b[5] = SEQ_NOTE;
	uint8_t* q = b + SEQ_INTESTAZIONE;
	for (const Pattern& p : s.pattern) {
		*q++ = p.lunghezza; *q++ = p.bpm;
		for (int i = 0; i < SEQ_PASSI; i++)
			for (int k = 0; k < SEQ_NOTE; k++) { *q++ = p.passo[i][k].nota; *q++ = p.passo[i][k].velocity; *q++ = p.passo[i][k].durata; }
	}
}

// false (e pattern non toccati) se il blocco non e' valido; i valori fuori scala si riportano dentro
inline bool seq_leggi(Sequencer& s, const uint8_t* b, uint32_t byte)
{
	if (byte < SEQ_BYTE || b[0] != 'P' || b[1] != 'S' || b[2] != 'Q' || b[3] != '1' || b[4] != SEQ_PASSI || b[5] != SEQ_NOTE) return false;
	const uint8_t* q = b + SEQ_INTESTAZIONE;
	for (Pattern& p : s.pattern) {
		p.lunghezza = (uint8_t)seq_limita(q[0], 1, SEQ_PASSI);
		p.bpm = (uint8_t)seq_limita(q[1], SEQ_BPM_MIN, SEQ_BPM_MAX);
		q += 2;
		for (int i = 0; i < SEQ_PASSI; i++)
			for (int k = 0; k < SEQ_NOTE; k++, q += 3) {
				NotaSeq n = { (uint8_t)(q[0] & 127), (uint8_t)(q[1] & 127), q[2] };
				if (!n.velocity) n = {};
				else if (!n.durata) n.durata = 1;
				p.passo[i][k] = n;
			}
	}
	return true;
}
