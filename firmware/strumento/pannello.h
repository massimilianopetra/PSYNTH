// pannello.h - il pannello: 8 pulsanti, 8 encoder (con pulsante) e display a colori 320x240. Lato "core 1",
// portabile.
//
// MACCHINA A STATI (una pagina = uno stato; il pulsante k porta alla pagina k):
//   1 PLAY       suono in uso grande, gli 8 suoni del banco; E1 banco, E2 suono (11-88 di fila),
//                E3-E7 comandi rapidi (taglio, risonanza, attacco, rilascio, chorus), E8 volume generale
//   2 OSCILLAT.  |
//   3 FILTRI      |
//   4 INV.FILTRO  |  pagine dei parametri: sopra la curva, sotto 2 x 4 caselle come gli encoder
//   5 INV.VOLUME  |  (E1-E4 sopra, E5-E8 sotto); ogni encoder regola la casella nella stessa posizione
//   6 LFO         |
//   7 MODO       |   (unisono, desintonia, chorus, volume generale)
//   8 ENTER      da qualsiasi pagina -> SALVA: E1 banco e E2 suono di destinazione, E3 posizione nel nome,
//                E4 lettera. In SALVA: ENTER = conferma (scrive la memoria e torna alla pagina di prima),
//                PLAY = annulla, un pulsante di pagina = annulla e va a quella pagina.
//   BANK A/B     (pulsante A/B come nel Korg KP3; con la MPK lo decide il banco dei pad: CC 16-23 = A,
//                CC 24-31 = B) in B i pad 1-6 sono le 6 TRACCE del sequencer e il display mostra la pagina
//                SEQ: tocco breve = accende / spegne la traccia (a fermo subito, se no alla battuta dopo),
//                tenuto 1 s = sceglie la traccia e accende / spegne la registrazione (REPL / OVER in tempo reale,
//                con una battuta di attesa, o STEP a passi, come dice E4). E1 traccia scelta, E2 BPM, E3 passi, E4 modo di
//                registrazione, E5/E6 banco e suono della traccia scelta, E7 REST (premuto: passo vuoto a
//                passi), E8 volume. Pad 7 = pagina MIX (E1-E6 volumi delle tracce, E7 song, E8 CLEAR: premuto
//                due volte entro 3 s svuota la traccia scelta), pad 8 = pagina SETUP (E1 metronomo, E2 suo
//                volume, E3 clock AUTO / INT, E4 modo di registrazione, E8 volume); ritoccati tornano a SEQ.
//                Tornando in A si torna alla pagina di prima.
// Pulsante di un encoder: il parametro torna al valore salvato nella memoria (confronto rapido).
// Sulle caselle che sono pulsanti (CLEAR, REST) anche un GIRO FORTE fa da pulsante, per le manopole senza
// pulsante della MPK: almeno GESTO_PASSI passi in senso orario entro MS_GESTO = premuto, in senso antiorario
// = annulla (CLEAR torna a PUSH).
// Cambiando suono (E1/E2 in PLAY, cambio di programma) le modifiche non salvate si perdono, come sugli
// strumenti analogici con le memorie; il titolo mostra un pallino rosso finche' il suono e' modificato.
//
// Il pannello tiene una COPIA del suono: la cambia subito (il display risponde senza aspettare) e manda
// allo strumento il messaggio MIDI equivalente (CC del parametro, cambio di programma, volume). Osserva
// anche i messaggi che arrivano da fuori (USB-MIDI), cosi' la copia resta uguale al suono vero.

#pragma once
#include <stdint.h>
#include "display.h"
#include "parametri.h"
#include "memorie.h"
#include "sequencer.h"

constexpr int NUM_ENCODER = 8, NUM_TASTI = 8;
enum PaginaPannello { PAG_PLAY, PAG_OSCILLATORE, PAG_FILTRI, PAG_INV_FILTRO, PAG_INV_VOLUME, PAG_LFO, PAG_MODO, PAG_SALVA, PAG_SEQ, PAG_MIX, PAG_SETUP,
					  NUM_PAGINE };
constexpr int TASTO_PLAY = 0, TASTO_ENTER = 7;
constexpr int PAD_MIX = 6, PAD_SETUP = 7;		// in BANK B
constexpr uint32_t MS_CANCELLA = 3000;		// CLEAR: secondo tocco entro questo tempo
constexpr uint32_t MS_PAD_TENUTO = 1000;		// pad tenuto cosi' a lungo = registra
enum ModoRec { REC_SOSTITUISCI, REC_SOVRAINCIDI, REC_A_PASSI };	// REPL, OVER (in tempo reale), STEP
constexpr int GESTO_PASSI = 8;				// manopola senza pulsante (MPK): tanti passi di fila = premuta
constexpr uint32_t MS_GESTO = 500;			// ... entro questo tempo; poi per questo tempo il resto non conta
static_assert(PAG_MODO == PAGINA_MODO, "pagine di parametri.h e del pannello");

typedef void (*FunzioneMidi)(void* chi, uint8_t stato, uint8_t d1, uint8_t d2);

struct Pannello {
	Memorie* memorie = nullptr;		// le 64 memorie (del firmware: le legge anche il core 0)
	Suono suono;					// copia del suono in uso (con le modifiche non salvate)
	int numero_suono = 0;			// 0-63 = 11-88
	int volume = 100;
	int pagina = PAG_PLAY;
	int pagina_prima = PAG_PLAY;	// dove tornare dopo SALVA
	int toccato = -1;				// encoder appena girato (-1 = nessuno)
	uint32_t ms_toccato = 0;
	// SALVA
	int destinazione = 0;			// memoria in cui salvare
	char nome[LUNGO_NOME + 1];		// nome in scrittura, sempre LUNGO_NOME caratteri (spazi in fondo)
	int cursore = 0;				// carattere del nome che E4 cambia
	uint32_t salvataggi = 0;		// cresce a ogni salvataggio (l'emulatore scrive il file, il Pico la flash)
	uint32_t ms_salvato = 0;
	// sequencer (BANK A/B)
	const Sequencer* seq = nullptr;	// quello del core 0: il pannello lo legge soltanto, i comandi vanno in coda
	bool banco_b = false;
	int pagina_a = PAG_PLAY;		// la pagina del banco A a cui tornare
	int pad_giu = -1;				// pad tenuto (-1 = nessuno)
	uint32_t ms_pad = 0;
	bool pad_usato = false;			// il pad tenuto ha gia' fatto partire la registrazione
	int modo_rec = REC_SOSTITUISCI;
	int gesto_e = -1, gesto_passi = 0;		// giro forte su CLEAR / REST: encoder e passi accumulati
	uint32_t ms_gesto = 0, ms_gesto_fatto = 0;
	uint32_t ms_cancella = 0;		// CLEAR premuto una volta (0 = no)
	int song_vista = 0;				// song del sequencer di cui il pannello mostra il suono della traccia scelta
	uint32_t rifatte_viste = 0;		// ... e ritorni alle song di fabbrica gia' visti
	Display display;
	FunzioneMidi manda = nullptr;	// verso lo strumento (la coda del core 0)
	void* chi = nullptr;
};

void pannello_inizia(Pannello& p, Memorie* memorie, FunzioneMidi manda, void* chi);
void pannello_encoder(Pannello& p, int e, int passi, uint32_t ms);	// e = 0-7, passi > 0 = orario
void pannello_pulsante(Pannello& p, int e, uint32_t ms);			// pulsante dell'encoder e
void pannello_tasto(Pannello& p, int t, uint32_t ms);				// pulsante t = 0-7 (1 PLAY ... 8 ENTER) o pad
void pannello_tasto_su(Pannello& p, int t, uint32_t ms);			// pulsante t rilasciato (serve ai pad)
void pannello_banco(Pannello& p, bool b);							// BANK A (false) o B (true)
inline void pannello_ab(Pannello& p) { pannello_banco(p, !p.banco_b); }	// il pulsante A/B
void pannello_tempo(Pannello& p, uint32_t ms);						// spesso (pad tenuti): con il disegno
// stato di un pad per i LED: 0 vuoto, 1 con note, 2 in coda, 3 suona, 4 registra, 5 pagina aperta (pad 7-8)
int pannello_stato_pad(const Pannello& p, int k);
void pannello_osserva(Pannello& p, uint8_t stato, uint8_t d1, uint8_t d2);	// messaggio arrivato da fuori
void pannello_disegna(Pannello& p, uint32_t ms);
bool pannello_modificato(const Pannello& p);						// suono diverso dalla sua memoria
// che cosa regola l'encoder e nella pagina attuale: indice in PARAMETRI, oppure uno di questi
constexpr int LUCCHETTO_X = 296, LUCCHETTO_Y = 28;		// lucchetto di ENV LINK sulle pagine degli inviluppi
constexpr int CASELLA_VUOTA = -1, CASELLA_SUONO = -2, CASELLA_VOLUME = -3, CASELLA_BANCO = -4,
			  CASELLA_DEST_BANCO = -5, CASELLA_DEST_SUONO = -6, CASELLA_POSIZIONE = -7, CASELLA_LETTERA = -8,
			  CASELLA_PATTERN = -9, CASELLA_BPM = -10, CASELLA_PASSI = -11, CASELLA_REC = -12, CASELLA_PAUSA = -13,
			  CASELLA_SONG = -14, CASELLA_CANCELLA = -15, CASELLA_CLICK = -16, CASELLA_CLICK_LIVELLO = -17,
			  CASELLA_CLOCK = -18, CASELLA_QUANT = -19, CASELLA_VOL_TRACCIA = -20;	// -20 ... -25: volume delle tracce 1-6
int pannello_casella(const Pannello& p, int e);
const char* pannello_nome_casella(const Pannello& p, int e);		// "" se vuota (scritte dell'emulatore)
// titolo e colore (chiaro, scuro) di ogni pagina: anche per le scritte e i LED dei pulsanti
extern const char* const TITOLI_PAGINE[NUM_PAGINE];
extern const uint8_t COLORE_PAGINA[NUM_PAGINE][2];
