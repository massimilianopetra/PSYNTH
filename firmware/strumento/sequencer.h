// sequencer.h - il sequencer MULTITRACCIA: 8 song, ognuna con 6 tracce che suonano insieme, ognuna con il suo
// strumento (uno dei 64 suoni) e il suo volume; tempo, griglia da 1/16 e lunghezza (1-64 passi, 4 battute) comuni alla
// song. Ogni passo di una traccia e' un accordo fino a 4 note con velocity e durata. Codice portabile (PC e
// Pico), solo interi, tutto inline. Decisioni dell'utente del 18/12/2026 (CLAUDE.md).
//
// Sta sul "core audio" (come lo strumento): i comandi del pannello (0xF4 cmd valore), il clock MIDI (0xF8,
// 0xFA start, 0xFB continue, 0xFC stop) e i tasti della tastiera arrivano dalla coda e si applicano all'inizio
// del blocco; il tempo interno si conta in campioni (l'audio e' l'orologio, nessuna deriva). Quello che il
// sequencer fa suonare esce come messaggi MIDI dalla funzione "suona" passata da chi chiama, sul canale della
// traccia (traccia 1 = canale 1 = parte 1 dello strumento): note, cambio di programma (il suono della traccia),
// CC 11 (il volume della traccia) e 0xF5 (non usato dal MIDI) = click del metronomo (d1 = 1 primo tempo).
//
// Tempo: 24 tick per semiminima come il clock MIDI, 6 tick per passo, battuta = 16 passi. Con il clock MIDI
// che arriva (un 0xF8 negli ultimi SEQ_ESTERNO_SCADE campioni) i tick li da' il clock; senza, il tempo interno.
//
// Tracce: a sequencer fermo una traccia lanciata parte subito (dal passo 1); mentre gira, le tracce entrano ed
// escono alla battuta dopo (passo 1, 17 o l'inizio del giro). Quando non suona piu' nessuna traccia (e non si
// registra) il sequencer si ferma da solo. FERMA spegne tutto.
// Registrazione (interruttore): resta accesa finche' non la si spegne; le note suonate vanno sulla traccia
// SCELTA (quella che la tastiera suona), sul passo piu' vicino. Due modi (utente, 19/12/2026): REPLACE (per
// default) = dove si suona le note vecchie del passo lasciano il posto a quelle nuove (la prima nota suonata
// su un passo in questo giro lo svuota, le altre dell'accordo si aggiungono), dove non si suona restano;
// OVERDUB = le note si AGGIUNGONO a quelle che ci sono. Prima di registrare c'e' SEMPRE almeno una battuta intera di attesa con
// il click (anche se il metronomo e' spento; utente, 19/12/2026): a fermo una battuta di click, poi si parte
// dal passo 1; mentre gira si finisce la battuta in corso, si conta la battuta dopo e si registra da quella
// ancora dopo (premuto proprio all'inizio di una battuta: quella e' l'attesa). La traccia registrata suona.
// A passi (a fermo, sulla traccia scelta): accordo = tasti premuti insieme, quando si alzano tutti si passa al
// passo dopo; PAUSA = passo vuoto.

#pragma once
#include <stdint.h>
#include <string.h>
#include "tabelle.h"

constexpr int SEQ_SONG = 8;
constexpr int SEQ_TRACCE = 6;
constexpr int SEQ_PASSI = 64;				// 4 battute da 16 (prima 32: i file di prima si leggono)
constexpr int SEQ_NOTE = 4;					// note per passo
constexpr int SEQ_TICK_PASSO = 6;			// 24 per semiminima = sedicesimo da 6
constexpr int SEQ_PASSI_BATTUTA = 16;
constexpr int SEQ_BPM_MIN = 40, SEQ_BPM_MAX = 240;
constexpr int SEQ_BPM_INIZIO = 120, SEQ_LUNGHEZZA_INIZIO = 16;
constexpr int SEQ_DURATA_PASSO = 5;			// inserimento a passi: 5/6 del passo (staccato appena)
constexpr int SEQ_QUANT_INIZIO = 1;			// QUANT: griglia della registrazione in passi (1 = 1/16, 2 = 1/8, 4 = 1/4)
constexpr int SEQ_ACCESE = 48;				// note del sequencer che suonano insieme, al massimo
constexpr int SEQ_VOLUME_INIZIO = 100;		// volume della traccia (CC 11: 100 = 0 dB)
constexpr uint8_t SEQ_CLICK = 0xF5;			// messaggio del click verso chi suona (d1 = 1: primo tempo)
constexpr int32_t SEQ_TICK_BPM = FREQ_CAMPIONAMENTO * 60 / 24;	// campioni di un tick a 1 BPM (120000)
constexpr uint32_t SEQ_ESTERNO_SCADE = FREQ_CAMPIONAMENTO / 2;	// mezzo secondo senza 0xF8 = clock perso
constexpr int SEQ_CLICK_LIVELLO_MAX = 10, SEQ_CLICK_LIVELLO_INIZIO = 8;	// volume del click (8 = 6000 su 32767)
constexpr uint8_t SC_VOLUME_TRACCIA = 0x20;	// comando 0x20 + traccia, valore = volume (senza cambiare la scelta)

// comandi del pannello: messaggio 0xF4 (non usato dal MIDI) comando valore
enum ComandoSeq : uint8_t {
	SC_TRACCIA = 1,		// valore = traccia 0-5: accende / spegne (a fermo subito, se no alla battuta dopo)
	SC_FERMA,			// ferma tutto
	SC_REGISTRA,		// valore 1 = registrazione accesa, 0 = spenta
	SC_A_PASSI,			// valore 1 = inserimento a passi sulla traccia scelta dal passo 1, 0 = fine
	SC_PAUSA,			// inserimento a passi: passo vuoto
	SC_BPM,				// valore = BPM della song (40-240)
	SC_LUNGHEZZA,		// valore = passi della song (1-64)
	SC_SCEGLI,			// valore = traccia scelta (tastiera, registrazione, pannello)
	SC_CANCELLA,		// valore = traccia da svuotare
	SC_SONG,			// valore = song 0-7 (a fermo subito, se no a fine giro)
	SC_SUONO,			// valore = suono 0-63 della traccia scelta
	SC_VOLUME,			// valore = volume 0-127 della traccia scelta
	SC_CLICK,			// valore 1 = metronomo acceso
	SC_ANNUNCIA,		// rimanda suono e volume di tutte le tracce (dopo aver letto le song da un file)
	SC_CLICK_LIVELLO,	// valore = volume del click 0-10
	SC_CLOCK,			// valore 1 = solo il tempo interno (il clock MIDI che arriva si ignora), 0 = automatico
	SC_SOSTITUISCI,		// valore 1 = registrazione REPLACE (dove si suona si sostituisce), 0 = OVERDUB
	SC_FABBRICA,		// ferma tutto e riporta le 8 song a quelle di fabbrica (le impostazioni restano)
	SC_QUANT,			// valore = griglia della registrazione in passi: 1 (1/16), 2 (1/8), 4 (1/4)
};
enum StatoSeq : int32_t { SEQ_FERMO, SEQ_SUONA, SEQ_A_PASSI };
enum RecSeq : int32_t { REC_NO, REC_ATTESA, REC_SI };	// registrazione: spenta, aspetta la battuta, accesa

struct NotaSeq { uint8_t nota, velocity, durata; };	// velocity 0 = posto vuoto; durata in tick (1-255)
struct Traccia { uint8_t suono, volume; NotaSeq passo[SEQ_PASSI][SEQ_NOTE]; };
struct Song { uint8_t lunghezza, bpm; Traccia traccia[SEQ_TRACCE]; };

struct Sequencer {
	Song song[SEQ_SONG];
	int32_t stato = SEQ_FERMO;
	int32_t rec = REC_NO;
	bool click = false;
	uint8_t click_livello = SEQ_CLICK_LIVELLO_INIZIO;
	bool solo_interno = false;		// il clock MIDI da fuori si ignora
	bool sostituisci = true;		// registrazione REPLACE (se no OVERDUB)
	uint8_t quant = SEQ_QUANT_INIZIO;	// griglia della registrazione e dell'inserimento a passi, in passi (1, 2, 4)
	uint64_t pulito[SEQ_TRACCE] = {};	// REPLACE: passi gia' svuotati in questo giro (un bit per passo)
	int32_t corrente = 0;			// song che suona / si modifica
	int32_t prossima = -1;			// song che partira' a fine giro (-1 = nessuna)
	int32_t scelta = 0;				// traccia scelta: la suona la tastiera, ci si registra, la mostra il pannello
	bool accesa[SEQ_TRACCE] = {};	// la traccia suona
	int8_t cambio[SEQ_TRACCE] = {};	// alla battuta dopo: +1 entra, -1 esce, 0 niente
	int32_t passo = 0, tick = 0;	// il prossimo tick da eseguire
	int32_t attesa = 0;				// tick di attesa (battuta di click prima di registrare a fermo)
	int32_t attesa_battute = 0;		// registrazione chiesta mentre gira: inizi di battuta da aspettare
	uint32_t acc = 0;				// tempo interno: campioni dall'ultimo tick, Q16
	uint32_t dal_clock = SEQ_ESTERNO_SCADE;	// campioni dall'ultimo 0xF8
	uint32_t periodo_esterno = 0;	// campioni fra due 0xF8, Q16 (media), per il display e la registrazione
	struct Accesa { uint8_t nota, traccia, resta; } accese[SEQ_ACCESE];
	int32_t n_accese = 0;
	struct Tenuta { uint8_t nota, traccia, passo, posto; int32_t inizio; } tenute[SEQ_NOTE * 2];	// registrazione
	int32_t n_tenute = 0;
	uint8_t salta[SEQ_TRACCE][SEQ_PASSI] = {};	// note scritte su un passo non ancora suonato in questo giro
	uint32_t giu[4] = {};			// inserimento a passi: tasti abbassati in questo stato (128 bit)
	int32_t tasti_giu = 0;
	uint32_t note_perse = 0;		// passi pieni o troppe note accese
	uint32_t rifatte = 0;			// cresce a ogni ritorno alle song di fabbrica (il pannello ricarica il suono)
};

inline bool seq_esterno(const Sequencer& s) { return s.dal_clock < SEQ_ESTERNO_SCADE; }
inline bool seq_gira(const Sequencer& s) { return s.stato == SEQ_SUONA; }
inline int seq_limita(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
inline Song& seq_song(Sequencer& s) { return s.song[s.corrente]; }
inline const Song& seq_song(const Sequencer& s) { return s.song[s.corrente]; }
// campioni di un tick (Q16) a questo tempo
inline int seq_quant_valido(int v) { return v >= 4 ? 4 : v >= 2 ? 2 : 1; }
inline uint32_t seq_periodo(int bpm) { return (uint32_t)(((uint64_t)SEQ_TICK_BPM << 16) / (uint32_t)seq_limita(bpm, SEQ_BPM_MIN, SEQ_BPM_MAX)); }

inline void seq_svuota(Traccia& t) { memset(t.passo, 0, sizeof t.passo); }
inline bool seq_vuota(const Traccia& t)
{
	for (const auto& p : t.passo) for (const NotaSeq& n : p) if (n.velocity) return false;
	return true;
}

// suoni delle tracce di una song nuova: 11 STRINGS 1 (il suono dell'accensione), 21 PIANO 1, 82 STAB, 31 BASS 1,
// 17 BRASS, 81 POLYSYNTH
constexpr uint8_t SEQ_SUONI_INIZIO[SEQ_TRACCE] = { 0, 8, 57, 16, 6, 56 };

// le song di fabbrica: la 1 = quattro giri nostri in La minore a 112 BPM (accordi lunghi, arpeggio, accordi a
// colpi, basso) sulle tracce 1-4; le altre vuote
inline void seq_fabbrica(Sequencer& s)
{
	struct N { uint8_t tr, passo, nota, vel, durata; };
	static const N note[] = {
		// traccia 4: basso (16 passi, ripetuto)
		{3,0,33,110,5}, {3,3,33,80,2}, {3,6,45,95,2}, {3,8,31,110,5}, {3,10,43,80,2}, {3,12,36,105,5}, {3,14,40,90,4},
		// traccia 2: arpeggio a sedicesimi (16 passi, ripetuto)
		{1,0,57,110,4}, {1,1,60,70,4}, {1,2,64,85,4}, {1,3,69,70,4}, {1,4,72,105,4}, {1,5,69,70,4}, {1,6,64,85,4}, {1,7,60,70,4},
		{1,8,53,110,4}, {1,9,57,70,4}, {1,10,60,85,4}, {1,11,65,70,4}, {1,12,69,105,4}, {1,13,65,70,4}, {1,14,60,85,4}, {1,15,57,70,4},
		// traccia 3: accordi a colpi, La- Fa Do Sol
		{2,0,57,110,9}, {2,0,60,110,9}, {2,0,64,110,9}, {2,3,57,80,4}, {2,3,60,80,4}, {2,3,64,80,4}, {2,6,57,100,10}, {2,6,60,100,10}, {2,6,64,100,10},
		{2,8,57,110,9}, {2,8,60,110,9}, {2,8,65,110,9}, {2,11,57,80,4}, {2,11,60,80,4}, {2,11,65,80,4}, {2,14,57,100,10}, {2,14,60,100,10}, {2,14,65,100,10},
		{2,16,55,110,9}, {2,16,60,110,9}, {2,16,64,110,9}, {2,19,55,80,4}, {2,19,60,80,4}, {2,19,64,80,4}, {2,22,55,100,10}, {2,22,60,100,10}, {2,22,64,100,10},
		{2,24,55,110,9}, {2,24,59,110,9}, {2,24,62,110,9}, {2,27,55,80,4}, {2,27,59,80,4}, {2,27,62,80,4}, {2,30,55,100,10}, {2,30,59,100,10}, {2,30,62,100,10},
		// traccia 1: accordi lunghi La-7 Fa7+
		{0,0,57,90,93}, {0,0,60,90,93}, {0,0,64,90,93}, {0,0,67,90,93},
		{0,16,53,90,93}, {0,16,57,90,93}, {0,16,60,90,93}, {0,16,64,90,93},
	};
	for (int k = 0; k < SEQ_SONG; k++) {
		Song& g = s.song[k];
		g.lunghezza = k == 0 ? 32 : SEQ_LUNGHEZZA_INIZIO;
		g.bpm = k == 0 ? 112 : SEQ_BPM_INIZIO;
		for (int t = 0; t < SEQ_TRACCE; t++) { seq_svuota(g.traccia[t]); g.traccia[t].suono = SEQ_SUONI_INIZIO[t]; g.traccia[t].volume = SEQ_VOLUME_INIZIO; }
	}
	for (const N& n : note)
		for (int ripeti = 0; ripeti < (n.tr == 1 || n.tr == 3 ? 2 : 1); ripeti++) {	// arpeggio e basso: 16 passi due volte
			NotaSeq* posti = s.song[0].traccia[n.tr].passo[n.passo + 16 * ripeti];
			for (int k = 0; k < SEQ_NOTE; k++)
				if (!posti[k].velocity) { posti[k] = { n.nota, n.vel, n.durata }; break; }
		}
}

inline void seq_inizia(Sequencer& s)
{
	s = Sequencer();
	seq_fabbrica(s);
}

// suono e volume di tutte le tracce della song corrente verso lo strumento
template <class F> inline void seq_annuncia(const Sequencer& s, F&& suona)
{
	for (int t = 0; t < SEQ_TRACCE; t++) {
		suona((uint8_t)(0xC0 | t), seq_song(s).traccia[t].suono, 0);
		suona((uint8_t)(0xB0 | t), 11, seq_song(s).traccia[t].volume);
	}
}

// ---- note suonate dal sequencer ----

template <class F> inline void seq_spegni(Sequencer& s, int traccia, F&& suona)	// traccia -1 = tutte
{
	for (int i = 0; i < s.n_accese;) {
		if (traccia < 0 || s.accese[i].traccia == traccia) { suona((uint8_t)(0x80 | s.accese[i].traccia), s.accese[i].nota, 0); s.accese[i] = s.accese[--s.n_accese]; }
		else i++;
	}
}

template <class F> inline void seq_accendi(Sequencer& s, int t, const NotaSeq& n, F&& suona)
{
	// la stessa nota della stessa traccia ancora accesa: si spegne prima (se no il suo rilascio taglierebbe quella nuova)
	for (int i = 0; i < s.n_accese; i++)
		if (s.accese[i].nota == n.nota && s.accese[i].traccia == t) { suona((uint8_t)(0x80 | t), n.nota, 0); s.accese[i] = s.accese[--s.n_accese]; break; }
	if (s.n_accese == SEQ_ACCESE) { s.note_perse++; return; }
	suona((uint8_t)(0x90 | t), n.nota, n.velocity);
	s.accese[s.n_accese++] = { n.nota, (uint8_t)t, (uint8_t)(n.durata ? n.durata : 1) };
}

// ---- posizione nel giro e registrazione ----

inline int32_t seq_giro(const Sequencer& s) { return seq_song(s).lunghezza * SEQ_TICK_PASSO * 256; }

// dove siamo nel giro, in 1/256 di tick: l'ultimo tick eseguito piu' la frazione passata. Non riportato nel
// giro: prima del primo tick del giro vale fino a -256 (siamo ancora alla fine del giro prima)
inline int32_t seq_posizione_assoluta(const Sequencer& s)
{
	uint32_t fr = 0;
	if (seq_esterno(s)) { if (s.periodo_esterno) fr = (uint32_t)(((uint64_t)s.dal_clock << 24) / s.periodo_esterno); }
	else fr = (uint32_t)(((uint64_t)s.acc << 8) / seq_periodo(seq_song(s).bpm));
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
	seq_song(s).traccia[t.traccia].passo[t.passo][t.posto].durata = (uint8_t)seq_limita(d, 1, 255);
	s.tenute[i] = s.tenute[--s.n_tenute];
}

inline void seq_chiudi_tutte(Sequencer& s) { int32_t pos = seq_posizione(s); while (s.n_tenute) seq_chiudi(s, 0, pos); }

// registrazione: la nota va sul passo piu' vicino della traccia scelta, in aggiunta a quelle che ci sono (la
// stessa nota gia' presente sul passo si riscrive)
inline void seq_registra_tasto(Sequencer& s, int nota, int vel, bool giu_)
{
	int32_t assoluta = seq_posizione_assoluta(s), pos = seq_posizione(s);
	if (!giu_) {
		for (int i = 0; i < s.n_tenute; i++) if (s.tenute[i].nota == nota) { seq_chiudi(s, i, pos); return; }
		return;
	}
	if (s.n_tenute == (int)(sizeof s.tenute / sizeof s.tenute[0])) { s.note_perse++; return; }
	const int t = s.scelta, lung = seq_song(s).lunghezza;
	// passo della griglia QUANT piu' vicino (da -256 in su: mai negativo; puo' essere >= lunghezza, cioe' nel giro dopo)
	const int32_t qg = s.quant * SEQ_TICK_PASSO * 256;
	int32_t q = (assoluta + qg / 2) / qg * s.quant;
	int passo = q % lung;
	NotaSeq* posti = seq_song(s).traccia[t].passo[passo];
	if (s.sostituisci && !((s.pulito[t] >> passo) & 1)) {	// REPLACE: la prima nota su questo passo lo svuota
		s.pulito[t] |= 1ull << passo;
		memset(posti, 0, sizeof(NotaSeq) * SEQ_NOTE);
		s.salta[t][passo] = 0;
		for (int i = s.n_tenute - 1; i >= 0; i--)			// tenuta da piu' di un giro: il suo posto non c'e' piu'
			if (s.tenute[i].traccia == t && s.tenute[i].passo == passo) s.tenute[i] = s.tenute[--s.n_tenute];
	}
	int k = -1;
	for (int j = 0; j < SEQ_NOTE && k < 0; j++) if (posti[j].velocity && posti[j].nota == nota) k = j;
	for (int j = 0; j < SEQ_NOTE && k < 0; j++) if (!posti[j].velocity) k = j;
	if (k < 0) { s.note_perse++; return; }			// passo gia' pieno
	posti[k] = { (uint8_t)nota, (uint8_t)vel, 1 };
	// passo non ancora suonato in questo giro: si salta (la nota la sta gia' suonando chi registra)
	if (q * SEQ_TICK_PASSO >= s.passo * SEQ_TICK_PASSO + s.tick) s.salta[t][passo] |= (uint8_t)(1 << k);
	s.tenute[s.n_tenute++] = { (uint8_t)nota, (uint8_t)t, (uint8_t)passo, (uint8_t)k, pos };
}

inline void seq_a_passi_tasto(Sequencer& s, int nota, int vel, bool giu_)
{
	uint32_t bit = 1u << (nota & 31);
	uint32_t& g = s.giu[(nota >> 5) & 3];
	Traccia& tr = seq_song(s).traccia[s.scelta];
	if (giu_) {
		if (g & bit) return;
		g |= bit;
		if (s.tasti_giu++ == 0) memset(tr.passo[s.passo], 0, sizeof tr.passo[s.passo]);	// un accordo nuovo
		for (int k = 0; k < SEQ_NOTE; k++)
			if (!tr.passo[s.passo][k].velocity) {				// lunga quanto la griglia QUANT, staccata appena
				tr.passo[s.passo][k] = { (uint8_t)nota, (uint8_t)vel, (uint8_t)(s.quant * SEQ_TICK_PASSO - 1) };
				return;
			}
		s.note_perse++;
		return;
	}
	if (!(g & bit)) return;								// abbassato prima: non e' di questo accordo
	g &= ~bit;
	if (--s.tasti_giu == 0) s.passo = (s.passo + s.quant) % seq_song(s).lunghezza;
}

// tasto della tastiera (lo strumento lo suona per conto suo: qui serve solo per registrare)
inline void seq_tasto(Sequencer& s, int nota, int vel, bool giu_)
{
	nota &= 127; vel &= 127;
	if (giu_ && vel == 0) giu_ = false;
	if (s.rec == REC_SI && seq_gira(s) && s.attesa == 0) seq_registra_tasto(s, nota, vel, giu_);
	else if (s.stato == SEQ_A_PASSI) seq_a_passi_tasto(s, nota, vel, giu_);
}

// tick che mancano all'inizio della registrazione (0 = non si aspetta): per il conto alla rovescia sul display
inline int32_t seq_tick_attesa(const Sequencer& s)
{
	if (s.rec != REC_ATTESA) return 0;
	if (s.attesa > 0) return s.attesa;
	const int lung = seq_song(s).lunghezza, ora = s.passo * SEQ_TICK_PASSO + s.tick;
	int fine = (s.passo / SEQ_PASSI_BATTUTA + 1) * SEQ_PASSI_BATTUTA;	// la prossima battuta
	if (s.tick == 0 && s.passo % SEQ_PASSI_BATTUTA == 0) fine = s.passo;
	if (fine > lung) fine = lung;
	int32_t n = fine * SEQ_TICK_PASSO - ora;
	const int battuta = lung < SEQ_PASSI_BATTUTA ? lung : SEQ_PASSI_BATTUTA;
	if (s.attesa_battute > 1) n += (s.attesa_battute - 1) * battuta * SEQ_TICK_PASSO;
	return n;
}

// ---- tempo ----

template <class F> inline void seq_ferma(Sequencer& s, F&& suona)
{
	if (s.n_tenute) seq_chiudi_tutte(s);
	seq_spegni(s, -1, suona);
	for (int t = 0; t < SEQ_TRACCE; t++) { s.accesa[t] = false; s.cambio[t] = 0; }
	s.prossima = -1;
	s.attesa = s.attesa_battute = 0;
	s.rec = REC_NO;
	s.stato = SEQ_FERMO;
}

// parte dal passo 1 (il primo tick al prossimo blocco; col clock MIDI al prossimo 0xF8)
inline void seq_parti(Sequencer& s)
{
	s.passo = s.tick = 0;
	s.acc = seq_periodo(seq_song(s).bpm);
	memset(s.salta, 0, sizeof s.salta);
	memset(s.pulito, 0, sizeof s.pulito);
	s.stato = SEQ_SUONA;
}

template <class F> inline void seq_cambia_song(Sequencer& s, int n, F&& suona)
{
	if (s.n_tenute) seq_chiudi_tutte(s);
	seq_spegni(s, -1, suona);
	s.corrente = n;
	s.prossima = -1;
	memset(s.salta, 0, sizeof s.salta);
	if (s.passo >= seq_song(s).lunghezza) s.passo = 0;
	seq_annuncia(s, suona);
}

// battuta (passo 1, 17, inizio del giro): song nuova, tracce che entrano ed escono, registrazione che parte
template <class F> inline void seq_battuta(Sequencer& s, F&& suona)
{
	if (s.passo == 0 && s.prossima >= 0) seq_cambia_song(s, s.prossima, suona);
	for (int t = 0; t < SEQ_TRACCE; t++) {
		if (s.cambio[t] > 0) { s.accesa[t] = true; memset(s.salta[t], 0, sizeof s.salta[t]); }
		if (s.cambio[t] < 0) s.accesa[t] = false;
		s.cambio[t] = 0;
	}
	if (s.rec == REC_ATTESA && s.attesa == 0 && --s.attesa_battute <= 0) { s.rec = REC_SI; s.accesa[s.scelta] = true; }
}

template <class F> inline void seq_tick(Sequencer& s, F&& suona)
{
	if (!seq_gira(s)) return;
	for (int i = 0; i < s.n_accese;) {				// note che finiscono
		if (--s.accese[i].resta == 0) { suona((uint8_t)(0x80 | s.accese[i].traccia), s.accese[i].nota, 0); s.accese[i] = s.accese[--s.n_accese]; }
		else i++;
	}
	if (s.attesa > 0) {								// battuta di attesa prima di registrare: solo il click
		int32_t fatti = SEQ_PASSI_BATTUTA * SEQ_TICK_PASSO - s.attesa;
		if (fatti % 24 == 0) suona(SEQ_CLICK, fatti == 0, s.click_livello);
		if (--s.attesa == 0) { s.rec = REC_SI; s.accesa[s.scelta] = true; }	// passo e tick sono ancora a 0
		return;
	}
	const Song& g = seq_song(s);
	if (s.tick == 0) {								// inizio del passo
		if (s.passo % SEQ_PASSI_BATTUTA == 0) {
			seq_battuta(s, suona);
			bool qualcuna = s.rec != REC_NO;
			for (int t = 0; t < SEQ_TRACCE; t++) qualcuna = qualcuna || s.accesa[t];
			if (!qualcuna) { seq_ferma(s, suona); return; }	// nessuna traccia: si ferma da solo
		}
		for (int t = 0; t < SEQ_TRACCE; t++) {
			if (!s.accesa[t]) continue;
			const NotaSeq* posti = g.traccia[t].passo[s.passo];
			for (int k = 0; k < SEQ_NOTE; k++)
				if (posti[k].velocity && !(s.salta[t][s.passo] & (1 << k))) seq_accendi(s, t, posti[k], suona);
			s.salta[t][s.passo] = 0;
		}
	}
	// REPLACE: a meta' di un passo nessuna nota puo' piu' cadere sul passo QUANT passi prima (cade al massimo
	// mezza griglia dopo il suo passo): in questo giro e' fatto
	if (s.tick == SEQ_TICK_PASSO / 2) {
		const int lung = seq_song(s).lunghezza, prima = ((s.passo - s.quant) % lung + lung) % lung;
		for (uint64_t& b : s.pulito) b &= ~(1ull << prima);
	}
	int32_t t_giro = s.passo * SEQ_TICK_PASSO + s.tick;
	if ((s.click || s.rec == REC_ATTESA) && t_giro % 24 == 0) suona(SEQ_CLICK, s.passo % SEQ_PASSI_BATTUTA == 0, s.click_livello);
	if (++s.tick == SEQ_TICK_PASSO) {
		s.tick = 0;
		if (++s.passo >= seq_song(s).lunghezza) s.passo = 0;
	}
}

// tempo interno: da chiamare a ogni blocco audio di "campioni" campioni, dopo i messaggi arrivati
template <class F> inline void seq_blocco(Sequencer& s, int campioni, F&& suona)
{
	if (s.dal_clock < SEQ_ESTERNO_SCADE) s.dal_clock += (uint32_t)campioni;
	if (seq_esterno(s) || !seq_gira(s)) return;		// col clock MIDI i tick li da' 0xF8
	uint32_t per = seq_periodo(seq_song(s).bpm);
	while (s.acc >= per && seq_gira(s)) { s.acc -= per; seq_tick(s, suona); }
	s.acc += (uint32_t)campioni << 16;
}

// messaggi di sistema in tempo reale (clock MIDI): start = la traccia scelta dal passo 1
template <class F> inline void seq_tempo_reale(Sequencer& s, uint8_t st, F&& suona)
{
	if (s.solo_interno) return;
	switch (st) {
	case 0xF8:
		if (s.dal_clock > 0 && s.dal_clock < SEQ_ESTERNO_SCADE) {
			uint32_t p = s.dal_clock << 16;
			s.periodo_esterno = s.periodo_esterno ? s.periodo_esterno - (s.periodo_esterno >> 2) + (p >> 2) : p;
		}
		s.dal_clock = 0;
		seq_tick(s, suona);
		break;
	case 0xFA:
		if (s.stato == SEQ_A_PASSI) break;
		seq_ferma(s, suona);
		s.accesa[s.scelta] = true;
		seq_parti(s);
		break;
	case 0xFB: if (s.stato == SEQ_FERMO) { s.accesa[s.scelta] = true; s.stato = SEQ_SUONA; } break;
	case 0xFC: if (s.stato == SEQ_SUONA) seq_ferma(s, suona); break;
	default: break;
	}
}

template <class F> inline void seq_comando(Sequencer& s, uint8_t cmd, uint8_t v, F&& suona)
{
	const bool tr_ok = v < SEQ_TRACCE;
	Song& g = seq_song(s);
	if (cmd >= SC_VOLUME_TRACCIA && cmd < SC_VOLUME_TRACCIA + SEQ_TRACCE) {
		const int t = cmd - SC_VOLUME_TRACCIA;
		g.traccia[t].volume = (uint8_t)(v & 127);
		suona((uint8_t)(0xB0 | t), 11, g.traccia[t].volume);
		return;
	}
	switch (cmd) {
	case SC_TRACCIA:
		if (!tr_ok) break;
		if (s.stato == SEQ_A_PASSI) break;
		if (!seq_gira(s)) { s.accesa[v] = true; seq_parti(s); break; }
		if (s.cambio[v]) s.cambio[v] = 0;					// ripremuto prima della battuta: annullato
		else s.cambio[v] = s.accesa[v] ? -1 : 1;
		break;
	case SC_FERMA: seq_ferma(s, suona); break;
	case SC_REGISTRA:
		if (!v) { if (s.n_tenute) seq_chiudi_tutte(s); s.rec = REC_NO; s.attesa = s.attesa_battute = 0; break; }
		if (s.rec != REC_NO || s.stato == SEQ_A_PASSI) break;
		memset(s.pulito, 0, sizeof s.pulito);
		if (seq_gira(s)) {									// la battuta dopo intera = attesa
			s.rec = REC_ATTESA;
			s.attesa_battute = 2;							// fine di questa battuta (o il suo inizio, se e' adesso) e fine della dopo
			break;
		}
		seq_parti(s);										// a fermo: una battuta di click, poi dal passo 1
		s.rec = REC_ATTESA;
		s.attesa = SEQ_PASSI_BATTUTA * SEQ_TICK_PASSO;
		break;
	case SC_A_PASSI:
		if (!v) { if (s.stato == SEQ_A_PASSI) s.stato = SEQ_FERMO; break; }
		seq_ferma(s, suona);
		s.passo = s.tick = 0;
		s.tasti_giu = 0;
		memset(s.giu, 0, sizeof s.giu);
		s.stato = SEQ_A_PASSI;
		break;
	case SC_PAUSA:
		if (s.stato != SEQ_A_PASSI) break;
		for (int i = 0; i < s.quant; i++) {					// pausa lunga quanto la griglia QUANT
			memset(g.traccia[s.scelta].passo[s.passo], 0, sizeof g.traccia[s.scelta].passo[s.passo]);
			s.passo = (s.passo + 1) % g.lunghezza;
		}
		break;
	case SC_BPM: g.bpm = (uint8_t)seq_limita(v, SEQ_BPM_MIN, SEQ_BPM_MAX); break;
	case SC_LUNGHEZZA:
		g.lunghezza = (uint8_t)seq_limita(v, 1, SEQ_PASSI);
		if (s.passo >= g.lunghezza) s.passo = 0;
		break;
	case SC_SCEGLI:
		if (!tr_ok || (int)v == s.scelta) break;
		if (s.n_tenute) seq_chiudi_tutte(s);
		s.scelta = v;
		if (s.stato == SEQ_A_PASSI) { s.passo = 0; s.tasti_giu = 0; memset(s.giu, 0, sizeof s.giu); }
		if (s.rec == REC_SI) s.accesa[v] = true;			// registrando: la traccia nuova suona subito
		break;
	case SC_CANCELLA:
		if (!tr_ok) break;
		seq_svuota(g.traccia[v]);
		for (int i = s.n_tenute - 1; i >= 0; i--) if (s.tenute[i].traccia == v) s.tenute[i] = s.tenute[--s.n_tenute];
		break;
	case SC_SONG:
		if (v >= SEQ_SONG || (int)v == s.corrente) { s.prossima = -1; break; }
		if (seq_gira(s)) s.prossima = v;
		else seq_cambia_song(s, v, suona);
		break;
	case SC_SUONO:
		g.traccia[s.scelta].suono = (uint8_t)(v & 63);
		suona((uint8_t)(0xC0 | s.scelta), g.traccia[s.scelta].suono, 0);
		break;
	case SC_VOLUME:
		g.traccia[s.scelta].volume = (uint8_t)(v & 127);
		suona((uint8_t)(0xB0 | s.scelta), 11, g.traccia[s.scelta].volume);
		break;
	case SC_CLICK: s.click = v != 0; break;
	case SC_ANNUNCIA: seq_annuncia(s, suona); break;
	case SC_SOSTITUISCI: s.sostituisci = v != 0; break;
	case SC_QUANT: s.quant = (uint8_t)seq_quant_valido(v); break;
	case SC_FABBRICA:
		seq_ferma(s, suona);
		seq_fabbrica(s);	// solo le song: le impostazioni restano
		s.rifatte++;
		s.corrente = 0;
		s.passo = s.tick = 0;
		seq_annuncia(s, suona);
		break;
	case SC_CLICK_LIVELLO: s.click_livello = (uint8_t)seq_limita(v, 0, SEQ_CLICK_LIVELLO_MAX); break;
	case SC_CLOCK:
		s.solo_interno = v != 0;
		if (s.solo_interno) s.dal_clock = SEQ_ESTERNO_SCADE;	// subito il tempo interno
		break;
	default: break;
	}
}

// ---- conservazione (file sul PC, flash sul Pico): "PSQ2", passi, note, tracce, song; poi per song lunghezza
// e bpm, e per traccia suono, volume e le note (nota, velocity, durata) passo per passo; in fondo le
// impostazioni di SETUP ('S', metronomo, volume del click, solo tempo interno, REPLACE, QUANT), aggiunte il
// 19/12/2026: un file senza (o con meno) si legge lo stesso e le impostazioni mancanti restano com'erano.
// I passi del file sono scritti nell'intestazione: i file da 32 passi (fino al 19/12/2026) si leggono ancora ----

constexpr uint32_t SEQ_INTESTAZIONE = 8;
constexpr uint32_t seq_byte_traccia(int passi) { return 2 + (uint32_t)passi * SEQ_NOTE * 3; }
constexpr uint32_t seq_byte_song(int passi) { return SEQ_INTESTAZIONE + SEQ_SONG * (2 + SEQ_TRACCE * seq_byte_traccia(passi)); }
constexpr uint32_t SEQ_BYTE_TRACCIA = seq_byte_traccia(SEQ_PASSI);
constexpr uint32_t SEQ_BYTE_SONG = seq_byte_song(SEQ_PASSI);
constexpr uint32_t SEQ_BYTE_IMPOSTAZIONI = 6;
constexpr uint32_t SEQ_BYTE = SEQ_BYTE_SONG + SEQ_BYTE_IMPOSTAZIONI;
// il file di prima (mini sequencer, "PSQ1": 8 pattern di lunghezza e tempo propri, 32 passi)
constexpr uint32_t seq_byte_psq1(int passi) { return SEQ_INTESTAZIONE + 8 * seq_byte_traccia(passi); }

inline void seq_scrivi(const Sequencer& s, uint8_t* b)
{
	memset(b, 0, SEQ_BYTE);
	b[0] = 'P'; b[1] = 'S'; b[2] = 'Q'; b[3] = '2'; b[4] = SEQ_PASSI; b[5] = SEQ_NOTE; b[6] = SEQ_TRACCE; b[7] = SEQ_SONG;
	uint8_t* q = b + SEQ_INTESTAZIONE;
	for (const Song& g : s.song) {
		*q++ = g.lunghezza; *q++ = g.bpm;
		for (const Traccia& t : g.traccia) {
			*q++ = t.suono; *q++ = t.volume;
			for (int i = 0; i < SEQ_PASSI; i++)
				for (int k = 0; k < SEQ_NOTE; k++) { *q++ = t.passo[i][k].nota; *q++ = t.passo[i][k].velocity; *q++ = t.passo[i][k].durata; }
		}
	}
	*q++ = 'S'; *q++ = s.click; *q++ = s.click_livello; *q++ = s.solo_interno; *q++ = s.sostituisci; *q++ = s.quant;
}

// i passi del file (da 1 a SEQ_PASSI); quelli in piu' restano vuoti
inline void seq_leggi_note(Traccia& t, const uint8_t* q, int passi)
{
	memset(t.passo, 0, sizeof t.passo);
	for (int i = 0; i < passi; i++)
		for (int k = 0; k < SEQ_NOTE; k++, q += 3) {
			NotaSeq n = { (uint8_t)(q[0] & 127), (uint8_t)(q[1] & 127), q[2] };
			if (!n.velocity) n = {};
			else if (!n.durata) n.durata = 1;
			t.passo[i][k] = n;
		}
}

// false (e song non toccate) se il blocco non e' valido; i valori fuori scala si riportano dentro. Il file
// del mini sequencer (PSQ1) diventa la song 1: i pattern 1-6 sulle tracce 1-6, ripetuti fino alla lunghezza
// piu' lunga; le altre song di fabbrica. Dopo la lettura serve SC_ANNUNCIA (suoni e volumi allo strumento).
inline bool seq_leggi(Sequencer& s, const uint8_t* b, uint32_t byte)
{
	if (byte < 8 || b[0] != 'P' || b[1] != 'S' || b[2] != 'Q' || b[4] < 1 || b[4] > SEQ_PASSI || b[5] != SEQ_NOTE) return false;
	const int passi = b[4];
	if (b[3] == '1') {
		if (byte < seq_byte_psq1(passi)) return false;
		seq_fabbrica(s);
		Song& g = s.song[0];
		const uint8_t* q = b + SEQ_INTESTAZIONE;
		int lung = 1;
		for (int t = 0; t < SEQ_TRACCE; t++) lung = seq_limita(q[t * seq_byte_traccia(passi)], lung, passi);
		g.lunghezza = (uint8_t)lung;
		g.bpm = (uint8_t)seq_limita(q[1], SEQ_BPM_MIN, SEQ_BPM_MAX);
		for (int t = 0; t < SEQ_TRACCE; t++, q += seq_byte_traccia(passi)) {
			Traccia& tr = g.traccia[t];
			seq_leggi_note(tr, q + 2, passi);
			int l = seq_limita(q[0], 1, passi);
			for (int i = l; i < lung; i++) memcpy(tr.passo[i], tr.passo[i % l], sizeof tr.passo[i]);
			for (int i = lung; i < SEQ_PASSI; i++) memset(tr.passo[i], 0, sizeof tr.passo[i]);
		}
		return true;
	}
	if (b[3] != '2' || byte < seq_byte_song(passi) || b[6] != SEQ_TRACCE || b[7] != SEQ_SONG) return false;
	const uint8_t* q = b + SEQ_INTESTAZIONE;
	for (Song& g : s.song) {
		g.lunghezza = (uint8_t)seq_limita(q[0], 1, passi);
		g.bpm = (uint8_t)seq_limita(q[1], SEQ_BPM_MIN, SEQ_BPM_MAX);
		q += 2;
		for (Traccia& t : g.traccia) {
			t.suono = q[0] & 63; t.volume = q[1] & 127;
			seq_leggi_note(t, q + 2, passi);
			q += seq_byte_traccia(passi);
		}
	}
	const uint32_t fatti = (uint32_t)(q - b);			// impostazioni: quelle che il file ha
	if (byte >= fatti + 5 && q[0] == 'S') {
		s.click = q[1] != 0;
		s.click_livello = (uint8_t)seq_limita(q[2], 0, SEQ_CLICK_LIVELLO_MAX);
		s.solo_interno = q[3] != 0;
		s.sostituisci = q[4] != 0;
		if (byte >= fatti + 6) s.quant = (uint8_t)seq_quant_valido(q[5]);
	}
	return true;
}
