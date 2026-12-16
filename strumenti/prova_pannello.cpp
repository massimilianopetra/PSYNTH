// prova_pannello.cpp - prove di parametri, display e pannello (core 1) collegato allo strumento (core 0).
//   prova_pannello      -> uscita 0 = bene (con le copie mutate di prova_pannello.sh deve fallire)

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <string>
#include "psynth.h"
#include "pannello.h"
#include "grafica.h"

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
	// posto nel pannello: pagine 1-6, caselle 0-7, mai due nella stessa, libera la casella del volume
	for (int i = 0; i < NUM_PARAMETRI; i++) {
		const Parametro& p = PARAMETRI[i];
		CONTROLLA(p.pagina >= 1 && p.pagina < NUM_PAGINE && p.casella < 8, "%s: pagina %d casella %d", p.corto, p.pagina, p.casella);
		CONTROLLA(!(p.pagina == PAGINA_MODO && p.casella == CASELLA_DEL_VOLUME), "%s nella casella del volume", p.corto);
		for (int j = 0; j < i; j++)
			CONTROLLA(PARAMETRI[j].pagina != p.pagina || PARAMETRI[j].casella != p.casella, "%s e %s nella stessa casella", p.corto, PARAMETRI[j].corto);
	}
	// testi dei selettori scritti a mano (un valore per nome)
	auto testo = [](int Suono::* campo, int v) { char t[8] = ""; for (const Parametro& p : PARAMETRI) if (p.campo == campo) parametro_testo(p, v, t); return std::string(t); };
	CONTROLLA(testo(&Suono::forma, ONDA_SEGA_IMPULSO) == "S+IMP" && testo(&Suono::forma, ONDA_NESSUNA) == "NO" && testo(&Suono::forma, ONDA_TRIANGOLO) == "TRIAN", "nomi delle forme d'onda");
	CONTROLLA(testo(&Suono::pwm, PWM_INVILUPPO) == "INVIL" && testo(&Suono::ottava, 0) == "16'" && testo(&Suono::ottava, 2) == "4'", "nomi di PWM e ottava");
	CONTROLLA(testo(&Suono::lfo_forma, LFO_CASUALE) == "CASO" && testo(&Suono::unisono, 3) == "8" && testo(&Suono::chorus, CHORUS_I_II) == "I+II", "nomi di LFO, unisono, chorus");
	CONTROLLA(testo(&Suono::taglio, 99) == "99", "numero");
	printf("parametri: %d, andata e ritorno in MIDI esatti, CC unici, un posto ciascuno nel pannello\n", NUM_PARAMETRI);
}

static Display d, d2;		// 75 KB l'uno: fuori dallo stack

static int contati(const Display& x, uint8_t c) { int n = 0; for (uint8_t v : x.mem) n += v == c; return n; }

static void prova_display()
{
	display_pulisci(d, C_FONDO);
	display_pixel(d, 5, 9, C_ROSSO);
	CONTROLLA(d.mem[9 * 320 + 5] == C_ROSSO, "pixel (5,9): non sta nel byte 9 * 320 + 5");
	CONTROLLA(display_legge(d, 5, 9) == C_ROSSO && display_legge(d, 5, 8) == C_FONDO, "lettura del pixel");
	display_pixel(d, 319, 239, C_ROSSO);
	CONTROLLA(d.mem[320 * 240 - 1] == C_ROSSO, "pixel (319,239)");
	display_pixel(d, 320, 0, C_ROSSO); display_pixel(d, -1, 0, C_ROSSO); display_pixel(d, 0, 240, C_ROSSO); display_pixel(d, 0, -1, C_ROSSO);
	CONTROLLA(contati(d, C_ROSSO) == 2, "pixel fuori dal display scritti (%d rossi)", contati(d, C_ROSSO));
	// rettangoli che escono dal display: si disegna solo la parte dentro
	display_pulisci(d, C_FONDO);
	display_rettangolo(d, -5, -5, 10, 10, C_VERDE);
	display_rettangolo(d, 315, 235, 10, 10, C_VERDE);
	CONTROLLA(contati(d, C_VERDE) == 50, "rettangoli tagliati: %d pixel invece di 50", contati(d, C_VERDE));
	CONTROLLA(display_legge(d, 4, 4) == C_VERDE && display_legge(d, 315, 235) == C_VERDE && display_legge(d, 5, 0) == C_FONDO, "angoli dei rettangoli");
	// linea: un pixel per colonna, mai a piu' di mezzo pixel dalla retta vera
	for (int k = 0; k < 4; k++) {
		int x1 = k % 2 ? 3 : 40, y1 = k % 2 ? 37 : 17, sx = k < 2 ? 1 : -1;
		display_pulisci(d, C_FONDO);
		display_linea(d, 100, 100, 100 + sx * x1, 100 - y1, C_GIALLO);
		bool ripida = y1 > x1;
		int lungo = ripida ? y1 : x1;
		CONTROLLA(contati(d, C_GIALLO) == lungo + 1, "linea %d: %d pixel invece di %d", k, contati(d, C_GIALLO), lungo + 1);
		for (int i = 0; i <= lungo; i++) {
			double vero = (double)i * (ripida ? x1 : y1) / lungo;
			int trovati = 0;
			for (int j = -2; j <= (ripida ? x1 : y1) + 2; j++) {
				int x = ripida ? 100 + sx * j : 100 + sx * i, y = ripida ? 100 - i : 100 - j;
				if (display_legge(d, x, y) == C_GIALLO) { trovati++; CONTROLLA(fabs(j - vero) <= 0.5 + 1e-9, "linea %d passo %d: %d invece di %.2f", k, i, j, vero); }
			}
			CONTROLLA(trovati == 1, "linea %d passo %d: %d pixel", k, i, trovati);
		}
	}
	// la 'A': riga in alto .###. e quarta riga #####; solo i pixel accesi vengono scritti
	display_pulisci(d, C_FONDO);
	display_testo(d, 10, 20, "A", C_TESTO);
	const char* alto = ".###.", *mezzo = "#####";
	for (int i = 0; i < 5; i++) {
		CONTROLLA((display_legge(d, 10 + i, 20) == C_TESTO) == (alto[i] == '#'), "A riga 0 colonna %d", i);
		CONTROLLA((display_legge(d, 10 + i, 23) == C_TESTO) == (mezzo[i] == '#'), "A riga 3 colonna %d", i);
	}
	CONTROLLA(display_legge(d, 10, 20) == C_FONDO, "il testo ha coperto il fondo");
	// scala 2: ogni pixel del carattere diventa 2 x 2
	display_pulisci(d, C_FONDO);
	int fine2 = display_testo(d, 10, 20, "A", C_TESTO, 2);
	CONTROLLA(fine2 == 22, "scala 2: dopo un carattere x = %d invece di 22", fine2);
	for (int i = 0; i < 5; i++)
		for (int k = 0; k < 4; k++)
			CONTROLLA((display_legge(d, 10 + 2 * i + k % 2, 20 + k / 2) == C_TESTO) == (alto[i] == '#'), "A scala 2 colonna %d", i);
	CONTROLLA(contati(d, C_TESTO) == 4 * 18, "A scala 2: %d pixel invece di %d", contati(d, C_TESTO), 4 * 18);
	CONTROLLA(display_larghezza_testo("AB", 2) == 22 && display_larghezza_testo("AB") == 11, "larghezza del testo");
	// due caratteri: la 'B' comincia 6 pixel dopo (prima colonna tutta accesa), con una colonna vuota in mezzo
	display_pulisci(d, C_FONDO);
	int fine = display_testo(d, 10, 20, "AB", C_TESTO);
	CONTROLLA(fine == 22, "dopo due caratteri x = %d invece di 22", fine);
	for (int j = 0; j < 7; j++) {
		CONTROLLA(display_legge(d, 16, 20 + j) == C_TESTO, "B: prima colonna, riga %d spenta", j);
		CONTROLLA(display_legge(d, 15, 20 + j) == C_FONDO, "colonna tra A e B accesa alla riga %d", j);
	}
	// minuscole come maiuscole
	display_pulisci(d, C_FONDO); display_testo(d, 10, 20, "A", C_TESTO);
	display_pulisci(d2, C_FONDO); display_testo(d2, 10, 20, "a", C_TESTO);
	CONTROLLA(memcmp(d.mem, d2.mem, sizeof d.mem) == 0, "minuscola diversa dalla maiuscola");
	// colori: RGB565 scritto a mano, tavolozza senza doppioni, riga convertita
	CONTROLLA(rgb565(255, 0, 0) == 0xF800 && rgb565(0, 255, 0) == 0x07E0 && rgb565(0, 0, 255) == 0x001F, "rgb565 dei primari");
	CONTROLLA(rgb565(255, 140, 50) == 0xFC66, "rgb565(255,140,50) = %04X invece di FC66", rgb565(255, 140, 50));
	for (int i = 0; i < NUM_COLORI; i++) for (int j = 0; j < i; j++) CONTROLLA(TAVOLOZZA[i] != TAVOLOZZA[j], "colori %d e %d uguali", i, j);
	display_pulisci(d, C_NERO); display_pixel(d, 7, 3, C_ARANCIO); display_pixel(d, 319, 3, C_BIANCO);
	uint16_t riga[320];
	display_riga_rgb565(d, 3, riga);
	CONTROLLA(riga[7] == 0xFC66 && riga[319] == 0xFFFF && riga[0] == 0 && riga[8] == 0, "riga in RGB565");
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
	tutti_disegnati("12345678 SUONI OSCILLATORE FILTRI INV. FILTRO INV. VOLUME LFO MODO VOLUM VOLUME: PORTA A D S R 100 1K 10K 0 DB");
	tutti_disegnati("SEGA QUADRA IMPULSO TRIANGOLO SENO SEGA+IMPULSO OSCILLATORE SPENTO (PWM LFO) (PWM INVIL.) + SUB + RUMORE");
	tutti_disegnati("DENTE DI SEGA CASUALE RITARDO UNISONO: VOCE VOCI -50 +50 CHORUS: NO I II I+II SINISTRA DESTRA");
	printf("display: pixel, rettangoli, linee, testo (scala 1 e 2), RGB565, tutti i testi disegnabili\n");
}

// ------------------------------------------------------------------ curve, contro le formule in double
static Suono suono_a_caso();

static void prova_curve()
{
	// log2 a interi
	double peggio = 0;
	uint64_t x = 1;
	for (int i = 0; i < 20000; i++) {
		x = x * 6364136223846793005ull + 1442695040888963407ull;
		uint64_t v = i < 64 ? (1ull << i) + (i & 1) : (x >> (i % 63));
		if (v == 0) continue;
		double err = fabs(log2_q16(v) / 65536.0 - log2((double)v));
		if (err > peggio) peggio = err;
	}
	CONTROLLA(peggio < 3.0 / 65536, "log2_q16: errore %.2e", peggio);
	CONTROLLA(log2_q16(1) == 0 && log2_q16(1024) == 10 << 16 && log2_q16(3) > 0x19000 && log2_q16(3) < 0x1A000, "log2_q16 di 1, 1024, 3");
	// rapporto 2^(d / 3072), anche negativo e oltre il limite
	for (int dd = -5 * 3072; dd <= 5 * 3072; dd += 37) {
		int lim = dd > 4 * 3072 ? 4 * 3072 : dd < -4 * 3072 ? -4 * 3072 : dd;
		double atteso = 4096 * pow(2.0, lim / 3072.0);
		CONTROLLA(fabs(rapporto_q12(dd, 4) - atteso) <= 1.0 + atteso * 1e-6, "rapporto_q12(%d) = %u invece di %.1f", dd, rapporto_q12(dd, 4), atteso);
	}
	CONTROLLA(rapporto_q12(-1, 4) == 4095 || rapporto_q12(-1, 4) == 4096, "rapporto_q12(-1) = %u", rapporto_q12(-1, 4));
	// filtro: modello analogico in double
	double peggio_db = 0; int punti = 0;
	for (int n = 0; n < 300; n++) {
		Suono s = suono_a_caso();
		double fc = (s.taglio & 127) * FILTRO_PASSO_MAX / 127;
		double k = (double)((int64_t)RISONANZA_MAX * (s.risonanza & 127) / 127) / (1 << 28);
		for (int32_t passo = FILTRO_GRAFICO_DA; passo <= FILTRO_GRAFICO_A; passo += 97) {
			double dl = passo - fc;
			if (dl > 4 * 3072) dl = 4 * 3072;
			if (dl < -4 * 3072) dl = -4 * 3072;
			double w = pow(2.0, dl / 3072), w2 = w * w;
			double re = 1 - 6 * w2 + w2 * w2 + k, im = 4 * w - 4 * w * w2;
			double db = -10 * log10(re * re + im * im);
			if (s.passa_alto & 3) {
				double h = pow(2.0, (passo - PASSA_ALTO_PASSO[s.passa_alto & 3]) / 3072.0);
				db += 10 * log10(h * h / (1 + h * h));
			}
			if (db < -60) continue;
			double err = fabs(grafica_db_filtro(s, passo) / 256.0 - db);
			double tolleranza = db > 6 ? 0.5 : 0.15;		// 0,15 dB = 0,2 pixel; sopra 6 dB il picco e' ripido
			CONTROLLA(err <= tolleranza, "filtro: taglio %d ris %d pa %d passo %d: %.3f dB invece di %.3f", s.taglio, s.risonanza, s.passa_alto, passo, grafica_db_filtro(s, passo) / 256.0, db);
			if (db <= 6 && err > peggio_db) peggio_db = err;
			punti++;
		}
	}
	// il limite di 4 ottave sotto il taglio non cambia niente di visibile (0,1 dB = 0,13 pixel)
	for (int r = 0; r <= 127; r += 127) {
		double k = 4.4 * r / 127, w = 1.0 / 16;
		double vero = -10 * log10(pow(1 - 6 * w * w + pow(w, 4) + k, 2) + pow(4 * w - 4 * w * w * w, 2));
		double fermo = -10 * log10((1 + k) * (1 + k));
		CONTROLLA(fabs(vero - fermo) < 0.1, "4 ottave sotto il taglio: %.3f contro %.3f dB", vero, fermo);
	}
	// inviluppo: larghezze e livelli
	const int L = 296;
	for (int n = 0; n < 300; n++) {
		Suono s = suono_a_caso();
		if (n == 0) { s.attacco = 0; s.decadimento = 127; s.rilascio = 127; }
		LarghezzeAdsr w = grafica_larghezze_adsr(s.attacco, s.decadimento, s.rilascio, L);
		int massimo = (L - w.s) / 3;
		CONTROLLA(w.a + w.d + w.s + w.r <= L, "inviluppo piu' largo del riquadro");
		CONTROLLA(w.a == 3 + s.attacco * (massimo - 3) / 127 && w.d == 3 + s.decadimento * (massimo - 3) / 127 && w.r == 3 + s.rilascio * (massimo - 3) / 127,
				  "larghezze dell'inviluppo");
		if (n == 0) CONTROLLA(w.a == 3 && w.d == massimo && w.r == massimo, "larghezze agli estremi: %d %d %d", w.a, w.d, w.r);
		double S = (s.sostegno & 127) * 32768 / 127;
		for (int x = 0; x < L; x++) {
			double atteso;
			if (x < w.a) atteso = 1.5 * (1 - pow(1.0 / 3, (double)x / w.a)) * 32768;
			else if (x < w.a + w.d) atteso = S + (32768 - S) * pow(0.01, (double)(x - w.a) / w.d);
			else if (x < w.a + w.d + w.s) atteso = S;
			else if (x < w.a + w.d + w.s + w.r) atteso = S * pow(0.01, (double)(x - w.a - w.d - w.s) / w.r);
			else atteso = 0;
			int32_t v = grafica_livello_adsr(s.attacco, s.decadimento, s.sostegno, s.rilascio, L, x);
			CONTROLLA(fabs(v - atteso) <= 30, "inviluppo A%d D%d S%d R%d, colonna %d: %d invece di %.0f", s.attacco, s.decadimento, s.sostegno, s.rilascio, x, v, atteso);
		}
	}
	// forma d'onda: dente di sega, impulso, sub da soli e insieme, triangolo, seno, spento
	Suono s; s.forma = ONDA_SEGA; s.sub = 0; s.rumore = 0;
	uint32_t r = 1;
	CONTROLLA(grafica_onda(s, 0, r) == -4096 && grafica_onda(s, 0x40000000, r) == 0 && grafica_onda(s, 0x7FFFFFFF, r) > 4080, "dente di sega che sale");
	s.forma = ONDA_IMPULSO; s.larghezza = 0;
	CONTROLLA(grafica_onda(s, 0x3FFFFFF0, r) == 4096 && grafica_onda(s, 0x40000010, r) == -4096, "impulso al 50%%");
	s.larghezza = 127;
	CONTROLLA(grafica_onda(s, 0x06000000, r) == 4096 && grafica_onda(s, 0x07000000, r) == -4096, "impulso al 5%%");
	s.forma = ONDA_QUADRA; s.larghezza = 127;					// la quadra ignora la larghezza
	CONTROLLA(grafica_onda(s, 0x3FFFFFF0, r) == 4096 && grafica_onda(s, 0x40000010, r) == -4096, "quadra al 50%%");
	s.forma = ONDA_TRIANGOLO;
	CONTROLLA(grafica_onda(s, 0, r) == -4096 && grafica_onda(s, 0x40000000, r) == 4096 && grafica_onda(s, 0x20000000, r) == 0, "triangolo");
	s.forma = ONDA_SENO;
	CONTROLLA(grafica_onda(s, 0, r) == 0 && abs(grafica_onda(s, 0x20000000, r) - 4096) <= 1 && abs(grafica_onda(s, 0x60000000, r) + 4096) <= 1, "seno");
	s.forma = ONDA_SEGA_IMPULSO; s.larghezza = 0;
	CONTROLLA(grafica_onda(s, 0x20000000, r) == (128 * -2048 + 128 * 4096) / 256, "sega + impulso: %d", grafica_onda(s, 0x20000000, r));
	s.forma = ONDA_NESSUNA;
	CONTROLLA(grafica_onda(s, 0x20000000, r) == 0, "oscillatore spento");
	s.sub = 127;
	CONTROLLA(grafica_onda(s, 0x10000000, r) == -4096 && grafica_onda(s, 0x90000000, r) == 4096, "sub: un giro giu', uno su");
	s.forma = ONDA_SEGA;
	CONTROLLA(grafica_onda(s, 0x20000000, r) == (128 * -2048 + 128 * -4096) / 256, "sega + sub: %d", grafica_onda(s, 0x20000000, r));
	s.forma = ONDA_NESSUNA; s.sub = 0; s.rumore = 127;
	int diversi = 0, prima = 0;
	for (int i = 0; i < 100; i++) { int v = grafica_onda(s, 0, r); CONTROLLA(v >= -4096 && v < 4096, "rumore fuori scala"); diversi += v != prima; prima = v; }
	CONTROLLA(diversi > 90, "rumore troppo regolare");
	// LFO: le forme come l'LFO vero (triangolo, quadra, sega) e il casuale fermo dentro un giro
	for (int f = LFO_TRIANGOLO; f <= LFO_SEGA; f++) {
		Lfo q; lfo_imposta(q, 100, 0, f); lfo_blocco(q, VOCE_BLOCCO);
		for (int b = 0; b < 2000; b++) {
			uint32_t fase = q.fase;
			int32_t vero = lfo_blocco(q, VOCE_BLOCCO) >> 16;			// Q28 -> Q12
			CONTROLLA(abs(grafica_lfo_valore(f, fase, 0) - vero) <= 1, "LFO forma %d: disegno %d, LFO %d", f, grafica_lfo_valore(f, fase, 0), vero);
		}
	}
	CONTROLLA(grafica_lfo_valore(LFO_CASUALE, 0, 5) == grafica_lfo_valore(LFO_CASUALE, 0xF0000000u, 5) && grafica_lfo_valore(LFO_CASUALE, 0, 5) != grafica_lfo_valore(LFO_CASUALE, 0, 6), "LFO casuale nel disegno");
	// unisono: le righe stanno dove dice la desintonia, agli estremi sul bordo
	CONTROLLA(grafica_unisono_x(0, 2, 127, 100) == -100 && grafica_unisono_x(1, 2, 127, 100) == 100 && grafica_unisono_x(0, 1, 127, 100) == 0, "unisono: righe agli estremi");
	CONTROLLA(grafica_unisono_x(1, 4, 127, 99) == -42 * 99 / 128, "unisono 4, seconda voce: %d", grafica_unisono_x(1, 4, 127, 99));
	printf("curve: log2 e 2^x a interi, filtro (%d punti, errore massimo %.3f dB), inviluppo, forme d'onda\n", punti, peggio_db);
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

static Suono suono_a_caso()
{
	Suono s;
	for (int i = 0; i < NUM_PARAMETRI; i++) s.*PARAMETRI[i].campo = a_caso(PARAMETRI[i].max + 1);
	return s;
}

static void prova_coerenza()
{
	psynth_inizia(psynth);
	static Pannello p; pannello_inizia(p, verso_core0, nullptr);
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
	static Pannello p; pannello_inizia(p, verso_core0, nullptr);
	// pagine: E8 avanti, E1 indietro, in giro
	CONTROLLA(p.pagina == PAGINA_SUONI, "all'accensione la pagina deve essere SUONI (%d)", p.pagina);
	pannello_pulsante(p, 7, 0); CONTROLLA(p.pagina == 1, "E8: pagina %d", p.pagina);
	for (int k = 1; k < NUM_PAGINE; k++) pannello_pulsante(p, 7, 0);
	CONTROLLA(p.pagina == 0, "%d volte E8: pagina %d", NUM_PAGINE, p.pagina);
	pannello_pulsante(p, 0, 0); CONTROLLA(p.pagina == NUM_PAGINE - 1, "E1 dalla prima: pagina %d", p.pagina);
	// salto diretto (pad): ogni pagina, e niente fuori dai limiti
	for (int pg = 0; pg < NUM_PAGINE; pg++) { pannello_vai_pagina(p, pg); CONTROLLA(p.pagina == pg, "salto alla pagina %d: %d", pg, p.pagina); }
	pannello_vai_pagina(p, 2); pannello_vai_pagina(p, NUM_PAGINE); pannello_vai_pagina(p, -1);
	CONTROLLA(p.pagina == 2, "salto fuori dai limiti: pagina %d", p.pagina);
	// pagina SUONI: ogni encoder sceglie il suono e manda il cambio di programma
	pannello_vai_pagina(p, PAGINA_SUONI);
	for (int e = 0; e < NUM_ENCODER; e++) CONTROLLA(pannello_casella(p, e) == CASELLA_SUONO, "pagina SUONI, E%d non sceglie il suono", e + 1);
	pannello_encoder(p, 0, -100, 0); CONTROLLA(p.numero_suono == 0, "suono sotto il primo: %d", p.numero_suono);
	pannello_encoder(p, 5, 3, 0);
	svuota();
	CONTROLLA(p.numero_suono == 3 && psynth.suono == 3, "E6 +3: suono %d, strumento %d", p.numero_suono, psynth.suono);
	CONTROLLA(uguali(p.suono, suono_fabbrica(3).s), "suono 4 non caricato nel pannello");
	pannello_encoder(p, 7, 100, 0); CONTROLLA(p.numero_suono == NUM_SUONI - 1, "suono oltre l'ultimo: %d", p.numero_suono);
	// disegno: il suono scelto (8, in basso a destra) colorato, gli altri no
	pannello_disegna(p, 0);
	CONTROLLA(display_legge(p.display, 160 + 4 + 150, 26 + 3 * 53 + 3) == C_VIOLA_SCURO, "suono scelto non colorato");
	CONTROLLA(display_legge(p.display, 4 + 150, 26 + 3) == C_CASELLA, "suono 1 colorato senza essere scelto");
	CONTROLLA(display_legge(p.display, 3, 3) == C_VIOLA, "pagina SUONI: colore del titolo");
	pannello_encoder(p, 0, 1 - p.numero_suono, 0);			// suono 2: colonna di sinistra, seconda riga
	pannello_disegna(p, 0);
	CONTROLLA(p.numero_suono == 1 && display_legge(p.display, 4 + 150, 26 + 53 + 3) == C_VIOLA_SCURO, "suono 2 non nella colonna di sinistra");
	// limiti: oltre il massimo non si va e non si manda niente
	p.pagina = 2;
	int c = pannello_casella(p, 1);
	CONTROLLA(c >= 0 && PARAMETRI[c].campo == &Suono::taglio, "pagina 3, E2 deve regolare il taglio");
	// ogni casella di ogni pagina: il parametro che dice la tabella, il volume nella sua casella, il resto vuoto
	for (int pg = 1; pg < NUM_PAGINE; pg++)
		for (int e = 0; e < NUM_ENCODER; e++) {
			p.pagina = pg;
			int atteso = CASELLA_VUOTA;
			for (int i = 0; i < NUM_PARAMETRI; i++) if (PARAMETRI[i].pagina == pg && PARAMETRI[i].casella == e) atteso = i;
			if (pg == PAGINA_MODO && e == CASELLA_DEL_VOLUME) atteso = CASELLA_VOLUME;
			CONTROLLA(pannello_casella(p, e) == atteso, "pagina %d E%d: %d invece di %d", pg + 1, e + 1, pannello_casella(p, e), atteso);
		}
	p.pagina = 4;
	CONTROLLA(PARAMETRI[pannello_casella(p, 0)].campo == &Suono::attacco, "pagina 5, E1 deve regolare l'attacco del volume");
	p.pagina = 3;
	CONTROLLA(PARAMETRI[pannello_casella(p, 0)].campo == &Suono::f_attacco, "pagina 4, E1 deve regolare l'attacco del filtro");
	p.pagina = 2;
	pannello_encoder(p, 1, 500, 0);
	CONTROLLA(p.suono.taglio == 127, "taglio oltre il massimo: %d", p.suono.taglio);
	int prima = messaggi;
	pannello_encoder(p, 1, 3, 0);
	CONTROLLA(messaggi == prima, "al massimo un giro in piu' non deve mandare messaggi");
	pannello_encoder(p, 1, -1000, 0);
	CONTROLLA(p.suono.taglio == 0, "taglio sotto lo zero: %d", p.suono.taglio);
	// interruttore: un passo basta per cambiare
	// selettore: un passo = una scelta, ai bordi si ferma
	p.pagina = 1; p.suono.forma = ONDA_QUADRA; pannello_encoder(p, 0, -1, 0); CONTROLLA(p.suono.forma == ONDA_SEGA, "FORMA: un passo indietro");
	pannello_encoder(p, 0, 50, 0); CONTROLLA(p.suono.forma == ONDA_NESSUNA, "FORMA oltre l'ultima: %d", p.suono.forma);
	// casella evidenziata per 2 s: il fondo della casella E6 (pagina 2, oscillatore) diventa arancio scuro, dopo 2,1 s no
	pannello_encoder(p, 5, 1, 1000);
	pannello_disegna(p, 1500);
	int x = 80 + 74, y = 136 + 52 + 4;			// in alto a destra nella casella E6, lontano dal testo
	CONTROLLA(display_legge(p.display, x, y) == C_ARANCIO_SCURO, "casella appena toccata non evidenziata (%d)", display_legge(p.display, x, y));
	pannello_disegna(p, 3100);
	CONTROLLA(display_legge(p.display, x, y) == C_CASELLA, "casella ancora evidenziata dopo 2 s (%d)", display_legge(p.display, x, y));
	// ogni pagina mostra la sua curva: il riquadro e' uguale a quello disegnato direttamente
	const Riquadro R = { 4, 24, 312, 110 };
	const uint8_t chiaro[6] = { C_ARANCIO, C_AZZURRO, C_AZZURRO, C_VERDE, C_GIALLO, C_ROSSO };
	const uint8_t scuro[6] = { C_ARANCIO_SCURO, C_AZZURRO_SCURO, C_AZZURRO_SCURO, C_VERDE_SCURO, C_GIALLO_SCURO, C_ROSSO_SCURO };
	for (int pg = 0; pg < 6; pg++) {
		for (int n = 0; n < 3; n++) {
			p.pagina = pg + 1; p.toccato = -1;
			p.suono = suono_fabbrica((n * 3 + 1) % NUM_SUONI).s;		// ARCHI, OTTONI, SOLISTA (inviluppi diversi)
			pannello_disegna(p, 0);
			display_pulisci(d, C_FONDO);
			display_rettangolo(d, R.x, R.y, R.l, R.a, C_NERO);
			display_cornice(d, R.x, R.y, R.l, R.a, C_BORDO);
			const Suono& q = p.suono;
			if (pg == 0) grafica_oscillatore(d, R, q, chiaro[pg], scuro[pg]);
			else if (pg == 1) grafica_filtro(d, R, q, chiaro[pg], scuro[pg]);
			else if (pg == 2) grafica_adsr(d, R, q.f_attacco, q.f_decadimento, q.f_sostegno, q.f_rilascio, false, chiaro[pg], scuro[pg]);
			else if (pg == 3) grafica_adsr(d, R, q.attacco, q.decadimento, q.sostegno, q.rilascio, q.vca_porta, chiaro[pg], scuro[pg]);
			else if (pg == 4) grafica_lfo(d, R, q, chiaro[pg], scuro[pg]);
			else grafica_modo(d, R, q, chiaro[pg], scuro[pg]);
			int diversi = 0, colorati = 0;
			for (int yy = R.y; yy < R.y + R.a; yy++)
				for (int xx = R.x; xx < R.x + R.l; xx++) {
					diversi += display_legge(d, xx, yy) != display_legge(p.display, xx, yy);
					colorati += display_legge(p.display, xx, yy) == chiaro[pg];
				}
			CONTROLLA(diversi == 0, "pagina %d, suono %d: curva diversa in %d pixel", pg + 2, n, diversi);
			CONTROLLA(colorati > 100, "pagina %d: curva quasi vuota (%d pixel)", pg + 2, colorati);
			CONTROLLA(display_legge(p.display, 3, 3) == chiaro[pg], "pagina %d: colore del titolo", pg + 2);
		}
	}
	printf("pagine (anche salto diretto), elenco dei suoni, limiti, interruttori ed evidenziazione controllati\n");
}

int main()
{
	prova_parametri();
	prova_display();
	prova_curve();
	prova_coerenza();
	prova_comandi();
	if (errori) { printf("FALLITA: %d errori\n", errori); return 1; }
	printf("TUTTO BENE\n");
	return 0;
}
