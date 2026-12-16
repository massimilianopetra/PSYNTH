// prova_strumento.cpp - prove dello strumento a 16 voci: assegnazione delle voci, note rubate, pedale,
// pitch bend, "tutto spento", saturazione della miscela, coda dei messaggi.
//   prova_strumento     -> uscita 0 = bene (con le copie mutate di prova_strumento.sh deve fallire)

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "strumento.h"
#include "coda.h"

static int errori = 0;
#define CONTROLLA(cond, ...) do { if (!(cond)) { if (errori < 8) { printf("  ERRORE: "); printf(__VA_ARGS__); printf("\n"); } errori++; } } while (0)

static void on(Strumento& s, int n) { strumento_midi(s, 0x90, (uint8_t)n, 100); }
static void off(Strumento& s, int n) { strumento_midi(s, 0x80, (uint8_t)n, 0); }
static void blocchi(Strumento& s, int n) { int16_t b[2 * VOCE_BLOCCO]; for (int i = 0; i < n; i++) strumento_blocco(s, b); }
static int voce_di(const Strumento& s, int nota)
{
	for (int i = 0; i < NUM_VOCI; i++) if (voce_attiva(s.voci[i]) && s.voci[i].nota == nota) return i;
	return -1;
}

static Suono suono_prova()
{
	Suono x; x.attacco = 0; x.decadimento = 60; x.sostegno = 100; x.rilascio = 30;
	return x;
}

static void prova_assegnazione()
{
	Strumento s; strumento_inizia(s, suono_prova());
	// 16 note tenute: 16 voci diverse
	for (int k = 0; k < 16; k++) { on(s, 40 + k); blocchi(s, 1); }
	CONTROLLA(strumento_voci_attive(s) == 16, "16 note: %d voci attive", strumento_voci_attive(s));
	bool usate[NUM_VOCI] = {};
	for (int k = 0; k < 16; k++) { int v = voce_di(s, 40 + k); CONTROLLA(v >= 0 && !usate[v], "nota %d senza voce propria", 40 + k); if (v >= 0) usate[v] = true; }
	// la 17a ruba la piu' vecchia (la nota 40)
	int vecchia = voce_di(s, 40);
	on(s, 70);
	CONTROLLA(voce_di(s, 70) == vecchia && voce_di(s, 40) < 0, "17a nota: doveva rubare la voce della nota 40");
	CONTROLLA(s.note_rubate == 1, "note rubate %u invece di 1", s.note_rubate);
	// rilasciate 41-48: la nota nuova prende la voce rilasciata per prima (41), senza rubare
	for (int k = 41; k <= 48; k++) { off(s, k); blocchi(s, 1); }
	int voce41 = voce_di(s, 41);
	on(s, 71);
	CONTROLLA(voce_di(s, 71) == voce41, "nota nuova: doveva prendere la voce rilasciata per prima (41)");
	CONTROLLA(s.note_rubate == 1, "una voce in rilascio non e' una nota rubata (%u)", s.note_rubate);
	// tutto spento: nessun tasto giu', le voci si fermano
	strumento_midi(s, 0xB0, 123, 0);
	blocchi(s, 3000);
	CONTROLLA(strumento_voci_attive(s) == 0, "dopo 'tutto spento' restano %d voci", strumento_voci_attive(s));
	printf("assegnazione: 16 voci, nota rubata, voce in rilascio, tutto spento controllati\n");
}

static void prova_rotazione_e_ripetizione()
{
	Strumento s; strumento_inizia(s, suono_prova());
	// una nota suonata e fermata del tutto, poi un'altra: deve usare una voce diversa (le voci girano)
	on(s, 60); blocchi(s, 10); int a = voce_di(s, 60); off(s, 60); blocchi(s, 3000);
	on(s, 62); int b = voce_di(s, 62); blocchi(s, 100);	// tenuta un po': il livello deve salire
	CONTROLLA(a >= 0 && b >= 0 && a != b, "voci che girano: %d e poi %d", a, b);
	// la stessa nota ripetuta mentre e' in rilascio riusa la stessa voce (non la raddoppia)
	off(s, 62); blocchi(s, 5); on(s, 62);
	CONTROLLA(voce_di(s, 62) == b && strumento_voci_attive(s) == 1, "nota ripetuta: raddoppiata o voce diversa");
	// velocita' 0 = nota rilasciata
	strumento_midi(s, 0x90, 62, 0);
	CONTROLLA(s.voci[b].env.stato == ENV_RILASCIO, "nota on con velocita' 0 non rilascia");
	printf("voci che girano, nota ripetuta, velocita' 0 controllati\n");
}

static void prova_pedale_e_bend()
{
	Strumento s; strumento_inizia(s, suono_prova());
	on(s, 60); blocchi(s, 10); int v = voce_di(s, 60);
	strumento_midi(s, 0xB0, 64, 127);				// pedale giu'
	off(s, 60); blocchi(s, 10);
	CONTROLLA(s.voci[v].env.stato != ENV_RILASCIO, "col pedale giu' la nota non deve rilasciarsi");
	strumento_midi(s, 0xB0, 64, 0);				// pedale su
	CONTROLLA(s.voci[v].env.stato == ENV_RILASCIO, "pedale su: la nota tenuta deve rilasciarsi");
	// pitch bend agli estremi: +-2 semitoni (512 unita'), centro 0
	strumento_midi(s, 0xE0, 0x7F, 0x7F); CONTROLLA(s.bend == 511, "bend massimo %d", s.bend);
	strumento_midi(s, 0xE0, 0x00, 0x00); CONTROLLA(s.bend == -512, "bend minimo %d", s.bend);
	strumento_midi(s, 0xE0, 0x00, 0x40); CONTROLLA(s.bend == 0, "bend al centro %d", s.bend);
	// il bend arriva alla voce
	strumento_midi(s, 0xE0, 0x00, 0x60);
	on(s, 64); blocchi(s, 1);
	int w = voce_di(s, 64);
	CONTROLLA(w >= 0 && s.voci[w].passo_osc == 64 * 256 + s.bend, "bend non applicato all'altezza (%d)", w >= 0 ? s.voci[w].passo_osc : -1);
	printf("pedale e pitch bend controllati\n");
}

static void prova_saturazione()
{
	Suono x = suono_prova(); x.sub = 127; x.taglio = 127;
	Strumento s; strumento_inizia(s, x);
	s.volume = 127;
	for (int k = 0; k < 16; k++) on(s, 30 + k);		// 16 note gravi con sega + sub, filtro aperto
	// il contatore deve valere esattamente quanti campioni sono finiti a fondo scala (sopra e sotto)
	uint32_t alto = 0, basso = 0;
	for (int n = 0; n < 3000; n++) {
		int16_t c[2 * VOCE_BLOCCO];
		strumento_blocco(s, c);
		for (int i = 0; i < VOCE_BLOCCO; i++) { alto += c[2 * i] == 32767; basso += c[2 * i] == -32768; }
	}
	CONTROLLA(alto > 0 && basso > 0 && s.saturazioni == alto + basso,
			  "saturazioni contate %u, campioni a fondo scala %u + %u", s.saturazioni, alto, basso);
	// volume basso: nessuna saturazione, e l'uscita e' uguale a sinistra e a destra (mono)
	strumento_inizia(s, x); s.volume = 8;
	for (int k = 0; k < 16; k++) on(s, 30 + k);
	int16_t b[2 * VOCE_BLOCCO]; int32_t picco = 0;
	for (int n = 0; n < 3000; n++) {
		strumento_blocco(s, b);
		for (int i = 0; i < VOCE_BLOCCO; i++) {
			CONTROLLA(b[2 * i] == b[2 * i + 1], "sinistro e destro diversi");
			if (abs(b[2 * i]) > picco) picco = abs(b[2 * i]);
		}
	}
	CONTROLLA(s.saturazioni == 0 && picco > 1000, "volume 8: saturazioni %u, picco %d", s.saturazioni, picco);
	printf("miscela: saturazione contata, volume basso pulito (picco %d)\n", picco);
}

static void prova_coda()
{
	static Coda<8> c;
	MessaggioMidi m{}, r{};
	for (int i = 0; i < 8; i++) { m.d1 = (uint8_t)i; CONTROLLA(c.metti(m), "coda: posto %d rifiutato", i); }
	m.d1 = 99;
	CONTROLLA(!c.metti(m) && c.persi == 1, "coda piena: il messaggio doveva essere perso e contato");
	for (int i = 0; i < 8; i++) { CONTROLLA(c.prendi(r) && r.d1 == i, "coda: ordine sbagliato al %d", i); }
	CONTROLLA(!c.prendi(r), "coda vuota: non deve dare messaggi");
	for (int giro = 0; giro < 100; giro++) {		// tanti giri dell'anello
		m.d1 = (uint8_t)giro; c.metti(m);
		CONTROLLA(c.prendi(r) && r.d1 == giro, "coda: giro %d", giro);
	}
	printf("coda dei messaggi controllata\n");
}

int main()
{
	prova_assegnazione();
	prova_rotazione_e_ripetizione();
	prova_pedale_e_bend();
	prova_saturazione();
	prova_coda();
	if (errori) { printf("FALLITA: %d errori\n", errori); return 1; }
	printf("TUTTO BENE\n");
	return 0;
}
