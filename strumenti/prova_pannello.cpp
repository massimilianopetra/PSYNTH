// prova_pannello.cpp - prove di parametri, display e pannello (core 1) collegato allo strumento (core 0).
//   prova_pannello      -> uscita 0 = bene (con le copie mutate di prova_pannello.sh deve fallire)

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "psynth.h"
#include "pannello.h"

static int errori = 0;
#define CONTROLLA(cond, ...) do { if (!(cond)) { if (errori < 8) { printf("  ERRORE: "); printf(__VA_ARGS__); printf("\n"); } errori++; } } while (0)

static void prova_parametri()
{
	for (int i = 0; i < NUM_PARAMETRI; i++) {
		const Parametro& p = PARAMETRI[i];
		CONTROLLA(strlen(p.corto) <= 5, "%s: nome corto troppo lungo", p.corto);
		for (int v = 0; v <= p.max; v++) {
			int cc = parametro_a_cc(p, v);
			CONTROLLA(cc >= 0 && cc <= 127, "%s %d: cc %d fuori da 0-127", p.corto, v, cc);
			CONTROLLA(parametro_da_cc(p, cc) == v, "%s: %d -> cc %d -> %d", p.corto, v, cc, parametro_da_cc(p, cc));
		}
		CONTROLLA(parametro_a_cc(p, p.max) == 127, "%s: il massimo non e' 127", p.corto);
		// ogni valore di CC deve dare un valore valido
		for (int cc = 0; cc < 128; cc++) { int v = parametro_da_cc(p, cc); CONTROLLA(v >= 0 && v <= p.max, "%s cc %d -> %d", p.corto, cc, v); }
		// CC unici, liberi e diversi da quelli usati per altro
		for (int j = 0; j < i; j++) {
			CONTROLLA(PARAMETRI[j].cc != p.cc, "%s e %s hanno lo stesso CC %d", p.corto, PARAMETRI[j].corto, p.cc);
			CONTROLLA(PARAMETRI[j].campo != p.campo, "%s e %s regolano lo stesso campo", p.corto, PARAMETRI[j].corto);
		}
		bool riservato = p.cc == 1 || p.cc == 7 || p.cc == 64 || (p.cc >= 70 && p.cc <= 77) || p.cc >= 120;
		CONTROLLA(!riservato, "%s: CC %d riservato", p.corto, p.cc);
	}
	printf("parametri: %d, andata e ritorno in MIDI esatti, CC unici\n", NUM_PARAMETRI);
}

static void prova_display()
{
	Display d; display_pulisci(d);
	display_pixel(d, 5, 9, true);
	CONTROLLA(d.mem[128 + 5] == 0x02, "pixel (5,9): byte %02X invece di 02 nella pagina 1", d.mem[128 + 5]);
	CONTROLLA(display_legge(d, 5, 9) && !display_legge(d, 5, 8), "lettura del pixel");
	display_pixel(d, 127, 63, true);
	CONTROLLA(d.mem[7 * 128 + 127] == 0x80, "pixel (127,63)");
	display_pixel(d, 128, 0, true); display_pixel(d, -1, 0, true); display_pixel(d, 0, 64, true);	// fuori: ignorati
	int accesi = 0; for (int i = 0; i < 1024; i++) for (int b = 0; b < 8; b++) accesi += (d.mem[i] >> b) & 1;
	CONTROLLA(accesi == 2, "pixel fuori dal display scritti (%d accesi)", accesi);
	// la 'A': riga in alto .###. e quarta riga #####
	display_pulisci(d);
	display_testo(d, 10, 20, "A");
	const char* alto = ".###.", *mezzo = "#####";
	for (int i = 0; i < 5; i++) {
		CONTROLLA(display_legge(d, 10 + i, 20) == (alto[i] == '#'), "A riga 0 colonna %d", i);
		CONTROLLA(display_legge(d, 10 + i, 23) == (mezzo[i] == '#'), "A riga 3 colonna %d", i);
	}
	// due caratteri: la 'B' comincia 6 pixel dopo (prima colonna tutta accesa), con una colonna vuota in mezzo
	display_pulisci(d);
	int fine = display_testo(d, 10, 20, "AB");
	CONTROLLA(fine == 22, "dopo due caratteri x = %d invece di 22", fine);
	for (int j = 0; j < 7; j++) {
		CONTROLLA(display_legge(d, 16, 20 + j), "B: prima colonna, riga %d spenta", j);
		CONTROLLA(!display_legge(d, 15, 20 + j), "colonna tra A e B accesa alla riga %d", j);
	}
	display_pulisci(d);
	display_testo(d, 10, 20, "A");
	// minuscole come maiuscole
	Display d2; display_pulisci(d2); display_testo(d2, 10, 20, "a");
	CONTROLLA(memcmp(d.mem, d2.mem, sizeof d.mem) == 0, "minuscola diversa dalla maiuscola");
	// ogni carattere usato dal pannello ha un disegno
	auto tutti_disegnati = [&](const char* s) {
		for (; *s; s++) if (*s != ' ') {
			int c = (unsigned char)*s; if (c >= 'a' && c <= 'z') c -= 32;
			const uint8_t* g = font5x7[c - FONT_PRIMO];
			CONTROLLA(g[0] | g[1] | g[2] | g[3] | g[4], "carattere '%c' senza disegno", *s);
		}
	};
	for (int i = 0; i < NUM_PARAMETRI; i++) {
		tutti_disegnati(PARAMETRI[i].corto);
		for (int v = 0; v <= PARAMETRI[i].max; v++) { char t[8]; parametro_testo(PARAMETRI[i], v, t); tutti_disegnati(t); }
	}
	for (int n = 0; n < NUM_SUONI; n++) tutti_disegnati(suono_fabbrica(n).nome);
	tutti_disegnati("1 OSCILLATORE 2 FILTRI 3 INVILUPPO SUONO VOLUM");
	printf("display: ordine dei pixel come SSD1306, carattere, tutti i testi disegnabili\n");
}

// pannello (core 1) -> coda -> psynth (core 0), come nel firmware
static Psynth psynth;
static int messaggi = 0;
static void verso_core0(void*, uint8_t st, uint8_t d1, uint8_t d2) { psynth_messaggio(psynth, st, d1, d2); messaggi++; }
static void svuota() { int16_t b[2 * VOCE_BLOCCO]; psynth_riempi(psynth, b, VOCE_BLOCCO); }

static bool uguali(const Suono& a, const Suono& b)
{
	for (int i = 0; i < NUM_PARAMETRI; i++) if (a.*PARAMETRI[i].campo != b.*PARAMETRI[i].campo) return false;
	return true;
}

static uint32_t caso = 777;
static int a_caso(int n) { caso = caso * 1664525u + 1013904223u; return (int)((caso >> 8) % (uint32_t)n); }

static void prova_coerenza()
{
	psynth_inizia(psynth);
	Pannello p; pannello_inizia(p, verso_core0, nullptr);
	uint32_t ms = 0;
	for (int k = 0; k < 20000; k++) {
		int azione = a_caso(100);
		if (azione < 80) pannello_encoder(p, a_caso(8), a_caso(21) - 10, ms);
		else if (azione < 90) pannello_pulsante(p, a_caso(2) ? 0 : 7, ms);
		else {											// messaggio da fuori: va al pannello e allo strumento
			uint8_t st, d1, d2;
			if (a_caso(4) == 0) { st = 0xC0; d1 = (uint8_t)a_caso(NUM_SUONI); d2 = 0; }
			else { st = 0xB0; d1 = a_caso(5) ? PARAMETRI[a_caso(NUM_PARAMETRI)].cc : CC_VOLUME; d2 = (uint8_t)a_caso(128); }
			pannello_osserva(p, st, d1, d2);
			psynth_messaggio(psynth, st, d1, d2);
		}
		ms += 7;
		if (a_caso(10) == 0) svuota();
		if (k % 997 == 0) {
			svuota();
			CONTROLLA(uguali(p.suono, psynth.strumento.suono), "passo %d: il suono del pannello e' diverso da quello vero", k);
			CONTROLLA(p.volume == psynth.strumento.volume, "passo %d: volume %d / %d", k, p.volume, psynth.strumento.volume);
			CONTROLLA(p.numero_suono == psynth.suono, "passo %d: numero del suono %d / %d", k, p.numero_suono, psynth.suono);
		}
	}
	svuota();
	CONTROLLA(uguali(p.suono, psynth.strumento.suono), "fine: suoni diversi");
	CONTROLLA(psynth.coda.persi == 0, "messaggi persi %u", (unsigned)psynth.coda.persi);
	printf("pannello e strumento: 20000 azioni, suono sempre uguale (%d messaggi)\n", messaggi);
}

static void prova_comandi()
{
	psynth_inizia(psynth);
	Pannello p; pannello_inizia(p, verso_core0, nullptr);
	// pagine: E8 avanti, E1 indietro, in giro
	pannello_pulsante(p, 7, 0); CONTROLLA(p.pagina == 1, "E8: pagina %d", p.pagina);
	pannello_pulsante(p, 7, 0); pannello_pulsante(p, 7, 0); CONTROLLA(p.pagina == 0, "tre volte E8: pagina %d", p.pagina);
	pannello_pulsante(p, 0, 0); CONTROLLA(p.pagina == 2, "E1 dalla prima: pagina %d", p.pagina);
	// limiti: oltre il massimo non si va e non si manda niente
	p.pagina = 1;
	int c = pannello_casella(p, 1);
	CONTROLLA(c >= 0 && PARAMETRI[c].campo == &Suono::taglio, "pagina 2, E2 deve regolare il taglio");
	pannello_encoder(p, 1, 500, 0);
	CONTROLLA(p.suono.taglio == 127, "taglio oltre il massimo: %d", p.suono.taglio);
	int prima = messaggi;
	pannello_encoder(p, 1, 3, 0);
	CONTROLLA(messaggi == prima, "al massimo un giro in piu' non deve mandare messaggi");
	pannello_encoder(p, 1, -1000, 0);
	CONTROLLA(p.suono.taglio == 0, "taglio sotto lo zero: %d", p.suono.taglio);
	// interruttore: un passo basta per cambiare
	p.pagina = 0; pannello_encoder(p, 0, -1, 0); CONTROLLA(p.suono.sega == 0, "SEGA non spenta");
	// casella evidenziata per 2 s: dopo il giro il primo pixel della casella e' acceso, dopo 2,1 s no
	pannello_encoder(p, 5, 1, 1000);
	pannello_disegna(p, 1500);
	int x = (5 % 4) * 32 + 3, y = 10 + 27 + 20 - 18;			// angolo in alto a sinistra della casella E6
	CONTROLLA(display_legge(p.display, x, y), "casella appena toccata non evidenziata");
	pannello_disegna(p, 3100);
	CONTROLLA(!display_legge(p.display, x, y), "casella ancora evidenziata dopo 2 s");
	printf("pagine, limiti, interruttori ed evidenziazione controllati\n");
}

int main()
{
	prova_parametri();
	prova_display();
	prova_coerenza();
	prova_comandi();
	if (errori) { printf("FALLITA: %d errori\n", errori); return 1; }
	printf("TUTTO BENE\n");
	return 0;
}
