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
		CONTROLLA(p.pagina >= PAG_OSCILLATORE && p.pagina <= PAG_MODO && p.casella < 8, "%s: pagina %d casella %d", p.corto, p.pagina, p.casella);
		CONTROLLA(!(p.pagina == PAGINA_MODO && p.casella == CASELLA_DEL_VOLUME), "%s nella casella del volume", p.corto);
		for (int j = 0; j < i; j++)
			CONTROLLA(PARAMETRI[j].pagina != p.pagina || PARAMETRI[j].casella != p.casella, "%s e %s nella stessa casella", p.corto, PARAMETRI[j].corto);
	}
	// testi dei selettori scritti a mano (un valore per nome)
	auto testo = [](int Suono::* campo, int v) { char t[8] = ""; for (const Parametro& p : PARAMETRI) if (p.campo == campo) parametro_testo(p, v, t); return std::string(t); };
	CONTROLLA(testo(&Suono::forma, ONDA_SEGA_IMPULSO) == "S+PUL" && testo(&Suono::forma, ONDA_NESSUNA) == "OFF" && testo(&Suono::forma, ONDA_TRIANGOLO) == "TRI", "nomi delle forme d'onda");
	CONTROLLA(testo(&Suono::pwm, PWM_INVILUPPO) == "ENV" && testo(&Suono::ottava, 0) == "16'" && testo(&Suono::ottava, 2) == "4'", "nomi di PWM e ottava");
	CONTROLLA(testo(&Suono::lfo_forma, LFO_CASUALE) == "RAND" && testo(&Suono::unisono, 3) == "8" && testo(&Suono::chorus, CHORUS_I_II) == "I+II", "nomi di LFO, unisono, chorus");
	CONTROLLA(testo(&Suono::glide, 99) == "99", "numero");
	// cursori come il Juno: 0-127 letti da 0.0 a 10.0 (decimi arrotondati)
	CONTROLLA(testo(&Suono::taglio, 0) == "0.0" && testo(&Suono::taglio, 64) == "5.0" && testo(&Suono::taglio, 127) == "10.0"
		&& testo(&Suono::taglio, 1) == "0.1" && testo(&Suono::taglio, 126) == "9.9" && testo(&Suono::attacco, 99) == "7.8",
		"scala 0-10: %s %s %s %s %s", testo(&Suono::taglio, 0).c_str(), testo(&Suono::taglio, 64).c_str(),
		testo(&Suono::taglio, 127).c_str(), testo(&Suono::taglio, 1).c_str(), testo(&Suono::taglio, 126).c_str());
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
	for (int b = 0; b < NUM_BANCHI; b++) tutti_disegnati(NOMI_BANCHI[b]);
	tutti_disegnati(CARATTERI_NOME);
	tutti_disegnati("12345678 PLAY OSCILLATOR FILTERS FILTER ENV AMP ENV LFO MODE SAVE SAVED SAVE TO REPLACES: ENTER = CONFIRM CANCEL EDITED BANK PATCH POS CHAR VOL _");
	tutti_disegnati("AMP: GATE A D S R 100 1K 10K 0 DB SAWTOOTH SQUARE PULSE TRIANGLE SINE SAW+PULSE OSCILLATOR OFF (PWM LFO) (PWM ENV) + SUB + NOISE");
	tutti_disegnati("RANDOM DELAY UNISON: VOICE VOICES -50 +50 CHORUS: OFF I II I+II LEFT RIGHT NO NAME");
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
		// taglio del cursore FREQ del Juno-60 (18/12/2026): C (A 2^(k t) + B) per i punti misurati 12 / 63,1 / 1290,4 Hz
		// alle tacche 0 / 2,5 / 5, portato da C a 248 Hz alla tacca 3 (taratura Roland); fermo nella tabella del filtro
		double u = (1290.4 - 12.0) / (63.1 - 12.0) - 1.0, fA = (63.1 - 12.0) / (u - 1.0), fB = 12.0 - fA, fk = log2(u) / 2.5;
		double hz = 248.0 / (fA * pow(2.0, 3 * fk) + fB) * (fA * pow(2.0, fk * (s.taglio & 127) * 10 / 127.0) + fB);
		double fc = 12 * 256 * log2(hz / 440.0) + 69 * 256;
		fc = fc < 0 ? 0 : fc > FILTRO_PASSO_MAX - 1 ? FILTRO_PASSO_MAX - 1 : fc;
		const double RIS[5] = { 0.0, 0.385, 1.8, 5.16, 7.0 };						// RES del Juno-60 misurato
		double xr = (s.risonanza & 127) / 127.0 * 4; int kr = xr >= 4 ? 3 : (int)xr;
		double k = RIS[kr] + (xr - kr) * (RIS[kr + 1] - RIS[kr]);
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
			// 0,15 dB = 0,2 pixel; sopra 6 dB, o vicino al taglio con molta risonanza, la curva e' ripida
			double tolleranza = db > 6 || (k > 3 && fabs(dl) < 3072) ? 0.5 : 0.15;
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
		double S = (s.sostegno & 127) ? floor(pow((s.sostegno & 127) / 127.0, 1.2) * 32768) : 0;	// sostegno (S / 127) ^ 1,2
		for (int x = 0; x < L; x++) {
			double atteso;
			// forme come il motore (Juno-60): attacco verso 1,76 (Juno-60 misurato), decadimento e rilascio disegnati con resto (1/41)^t
			if (x < w.a) atteso = 1.76 * (1 - pow(0.76 / 1.76, (double)x / w.a)) * 32768;
			else if (x < w.a + w.d) atteso = S + (32768 - S) * pow(1.0 / 41, (double)(x - w.a) / w.d);
			else if (x < w.a + w.d + w.s) atteso = S;
			else if (x < w.a + w.d + w.s + w.r) atteso = S * pow(1.0 / 41, (double)(x - w.a - w.d - w.s) / w.r);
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
	CONTROLLA(grafica_onda(s, 0x3FFFFFF0, r) == -4096 && grafica_onda(s, 0x40000010, r) == 4096, "impulso al 50%% (basso all'inizio, come la voce)");
	s.larghezza = 127;
	// 127 = 5,4% (curva misurata del Juno-60): 4,69% del giro e' ancora nella parte stretta, 5,47% no
	CONTROLLA(grafica_onda(s, 0x06000000, r) == -4096 && grafica_onda(s, 0x07000000, r) == 4096, "impulso al 5,4%%");
	s.larghezza = 64;	// tacca 5 = 30,65% + (5,04 - 5) / 2,5 * (17,40 - 30,65)% = 30,44%: 0x4E000000 = 30,47% e' fuori
	CONTROLLA(grafica_onda(s, 0x26000000, r) == -4096 && grafica_onda(s, 0x27000000, r) == 4096, "impulso alla tacca 5 (30%%)");
	s.forma = ONDA_QUADRA; s.larghezza = 127;					// la quadra ignora la larghezza
	CONTROLLA(grafica_onda(s, 0x3FFFFFF0, r) == -4096 && grafica_onda(s, 0x40000010, r) == 4096, "quadra al 50%%");
	s.forma = ONDA_TRIANGOLO;
	CONTROLLA(grafica_onda(s, 0, r) == -4096 && grafica_onda(s, 0x40000000, r) == 4096 && grafica_onda(s, 0x20000000, r) == 0, "triangolo");
	s.forma = ONDA_SENO;
	CONTROLLA(grafica_onda(s, 0, r) == 0 && abs(grafica_onda(s, 0x20000000, r) - 4096) <= 1 && abs(grafica_onda(s, 0x60000000, r) + 4096) <= 1, "seno");
	s.forma = ONDA_SEGA_IMPULSO; s.larghezza = 0;
	CONTROLLA(grafica_onda(s, 0x20000000, r) == (128 * -2048 + 128 * -4096) / 256, "sega + impulso (si sommano, come il Juno): %d", grafica_onda(s, 0x20000000, r));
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
		Lfo q; lfo_imposta(q, 100, 0, f);
		for (int b = 0; b < 10; b++) lfo_blocco(q, VOCE_BLOCCO);			// ritardo 0: l'entrata dura 1 ms
		for (int b = 0; b < 2000; b++) {
			uint32_t fase = q.fase;
			int32_t vero = lfo_blocco(q, VOCE_BLOCCO) >> 16;			// Q28 -> Q12
			CONTROLLA(abs(grafica_lfo_valore(f, fase, 0) - vero) <= 2, "LFO forma %d: disegno %d, LFO %d", f, grafica_lfo_valore(f, fase, 0), vero);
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

// memorie: suoni di fabbrica validi, nomi, blocco di byte (andata e ritorno, blocco guasto, blocco vecchio)
static Memorie mm, mm2;
static uint8_t blocco[MEMORIE_BYTE];
static void prova_memorie()
{
	for (int n = 0; n < NUM_SUONI; n++) {
		const RigaSuono& r = SUONI_FABBRICA[n];
		for (int i = 0; i < NUM_PARAMETRI; i++)
			CONTROLLA(r.v[i] <= PARAMETRI[i].max, "suono %d (%s): %s = %d oltre il massimo %d", n, r.nome, PARAMETRI[i].corto, r.v[i], PARAMETRI[i].max);
		char pulito[LUNGO_NOME + 1];
		nome_pulito(r.nome, pulito);
		CONTROLLA(strlen(r.nome) >= 1 && strlen(r.nome) <= LUNGO_NOME && strcmp(pulito, r.nome) == 0, "nome del suono %d: '%s'", n, r.nome);
		for (int k = 0; k < n; k++) CONTROLLA(strcmp(SUONI_FABBRICA[k].nome, r.nome) != 0, "due suoni si chiamano %s", r.nome);
	}
	char t[4];
	numero_suono_testo(0, t); CONTROLLA(!strcmp(t, "11"), "numero 0: %s", t);
	numero_suono_testo(9, t); CONTROLLA(!strcmp(t, "22"), "numero 9: %s", t);
	numero_suono_testo(63, t); CONTROLLA(!strcmp(t, "88"), "numero 63: %s", t);
	// andata e ritorno con suoni a caso e nomi diversi
	memorie_fabbrica(mm);
	for (int n = 0; n < NUM_SUONI; n += 5) { mm.m[n].s = suono_a_caso(); strcpy(mm.m[n].nome, n % 2 ? "A-Z 0.9/+'" : "X"); }
	memorie_scrivi(mm, blocco);
	memorie_fabbrica(mm2);
	CONTROLLA(memorie_leggi(mm2, blocco, MEMORIE_BYTE), "blocco appena scritto non letto");
	for (int n = 0; n < NUM_SUONI; n++)
		CONTROLLA(uguali(mm.m[n].s, mm2.m[n].s) && !strcmp(mm.m[n].nome, mm2.m[n].nome), "memoria %d diversa dopo andata e ritorno", n);
	// blocco guasto o corto: rifiutato e memorie non toccate
	memorie_fabbrica(mm2);
	blocco[3] = '2';
	CONTROLLA(!memorie_leggi(mm2, blocco, MEMORIE_BYTE) && uguali(mm2.m[0].s, suono_fabbrica(0).s), "firma sbagliata accettata");
	blocco[3] = '1';
	CONTROLLA(!memorie_leggi(mm2, blocco, MEMORIE_BYTE - 1), "blocco corto accettato");
	// valore oltre il massimo: si ferma al massimo
	blocco[MEMORIE_INTESTAZIONE + LUNGO_NOME + 1] = 200;				// FORMA della memoria 0
	CONTROLLA(memorie_leggi(mm2, blocco, MEMORIE_BYTE) && mm2.m[0].s.forma == PARAMETRI[0].max, "forma 200 -> %d", mm2.m[0].s.forma);
	// blocco di un firmware vecchio con un parametro in meno: l'ultimo resta al valore iniziale
	static uint8_t vecchio[MEMORIE_BYTE];
	memcpy(vecchio, blocco, MEMORIE_INTESTAZIONE);
	vecchio[4] = NUM_PARAMETRI - 1;
	const uint8_t* da = blocco + MEMORIE_INTESTAZIONE;
	uint8_t* a = vecchio + MEMORIE_INTESTAZIONE;
	for (int n = 0; n < NUM_SUONI; n++, da += LUNGO_NOME + 1 + NUM_PARAMETRI, a += LUNGO_NOME + NUM_PARAMETRI) memcpy(a, da, LUNGO_NOME + NUM_PARAMETRI);
	CONTROLLA(memorie_leggi(mm2, vecchio, MEMORIE_BYTE), "blocco vecchio non letto");
	int Suono::* ultimo = PARAMETRI[NUM_PARAMETRI - 1].campo;
	CONTROLLA(mm2.m[5].s.taglio == mm.m[5].s.taglio && mm2.m[5].s.*ultimo == Suono().*ultimo && !strcmp(mm2.m[63].nome, mm.m[63].nome), "blocco vecchio letto male");
	printf("memorie: %d suoni di fabbrica validi, numeri 11-88, blocco di %u byte (andata e ritorno, guasti, vecchio)\n", NUM_SUONI, (unsigned)MEMORIE_BYTE);
}

static void prova_coerenza()
{
	psynth_inizia(psynth);
	static Pannello p; pannello_inizia(p, &psynth.memorie, verso_core0, nullptr);
	uint32_t ms = 0;
	int salvati = 0;
	for (int k = 0; k < 20000; k++) {
		int azione = a_caso(100);
		if (azione < 75) pannello_encoder(p, a_caso(8), a_caso(21) - 10, ms);
		else if (azione < 80) pannello_pulsante(p, a_caso(8), ms);
		else if (azione < 90) { int t = a_caso(NUM_TASTI); salvati += t == TASTO_ENTER && p.pagina == PAG_SALVA; pannello_tasto(p, t, ms); }
		else {											// messaggio da fuori: va al pannello e allo strumento
			uint8_t st, d1, d2;							// (canali 1-3: il pannello segue solo la parte 1)
			if (a_caso(4) == 0) { st = 0xC0; d1 = (uint8_t)a_caso(128); d2 = 0; }
			else { st = 0xB0; d1 = a_caso(5) ? PARAMETRI[a_caso(NUM_PARAMETRI)].cc : CC_VOLUME; d2 = (uint8_t)a_caso(128); }
			st |= (uint8_t)a_caso(3);
			pannello_osserva(p, st, d1, d2);
			psynth_messaggio(psynth, st, d1, d2);
		}
		ms += 7;
		if (a_caso(10) == 0) svuota();
		if (k % 997 == 0) {
			svuota();
			CONTROLLA(uguali(p.suono, psynth.strumento.parti[0].suono), "passo %d: il suono del pannello e' diverso da quello vero", k);
			CONTROLLA(p.volume == psynth.strumento.volume, "passo %d: volume %d / %d", k, p.volume, psynth.strumento.volume);
			CONTROLLA(p.numero_suono == psynth.suono, "passo %d: numero del suono %d / %d", k, p.numero_suono, psynth.suono);
		}
	}
	svuota();
	CONTROLLA(uguali(p.suono, psynth.strumento.parti[0].suono), "fine: suoni diversi");
	CONTROLLA(psynth.coda.persi == 0, "messaggi persi %u", (unsigned)psynth.coda.persi);
	CONTROLLA(salvati > 10 && p.salvataggi == (uint32_t)salvati, "salvataggi: %d contati, %u nel pannello", salvati, (unsigned)p.salvataggi);
	printf("pannello e strumento: 20000 azioni (%d salvataggi), suono sempre uguale (%d messaggi)\n", salvati, messaggi);
}

// la macchina a stati dei pulsanti, PLAY, SALVA, il ritorno al valore salvato, le curve delle pagine
// ENV LINK: acceso i due inviluppi si muovono insieme (da tutte e due le pagine), accenderlo copia quello del
// volume in quello del filtro, spento si muovono separati; il suono dello strumento segue
static void prova_link()
{
	psynth_inizia(psynth);
	static Pannello p; pannello_inizia(p, &psynth.memorie, verso_core0, nullptr);
	verso_core0(nullptr, 0xC0, 0, 0); svuota();								// lo strumento sul suono 11, come il pannello
	CONTROLLA(p.suono.inviluppo_unico == 1, "suono 11: ENV LINK spento");
	pannello_tasto(p, PAG_INV_VOLUME, 0);
	int a0 = p.suono.attacco;
	pannello_encoder(p, 0, 5, 0);											// ATT del volume
	CONTROLLA(p.suono.attacco == a0 + 5 && p.suono.f_attacco == a0 + 5, "link: ATT volume %d filtro %d", p.suono.attacco, p.suono.f_attacco);
	pannello_tasto(p, PAG_INV_FILTRO, 0);
	pannello_encoder(p, 3, -3, 0);											// REL del filtro
	CONTROLLA(p.suono.rilascio == p.suono.f_rilascio, "link: REL volume %d filtro %d", p.suono.rilascio, p.suono.f_rilascio);
	CONTROLLA(PARAMETRI[pannello_casella(p, 4)].campo == &Suono::inviluppo_unico, "LINK non nella casella 5 di FILTER ENV");
	pannello_encoder(p, 4, -1, 0);											// LINK spento
	pannello_encoder(p, 1, 7, 0);											// DEC del filtro: solo il filtro
	svuota();
	CONTROLLA(!p.suono.inviluppo_unico && p.suono.f_decadimento != p.suono.decadimento, "senza link: DEC volume %d filtro %d", p.suono.decadimento, p.suono.f_decadimento);
	CONTROLLA(uguali(psynth.strumento.parti[0].suono, p.suono), "senza link: strumento diverso dal pannello");
	pannello_encoder(p, 4, 1, 0);											// LINK acceso: filtro = volume
	svuota();
	CONTROLLA(p.suono.inviluppo_unico && p.suono.f_decadimento == p.suono.decadimento && p.suono.f_attacco == p.suono.attacco
			  && p.suono.f_sostegno == p.suono.sostegno && p.suono.f_rilascio == p.suono.rilascio, "link riacceso: inviluppi diversi");
	CONTROLLA(uguali(psynth.strumento.parti[0].suono, p.suono), "link riacceso: strumento diverso dal pannello");
	// il lucchetto nel riquadro (angolo in lx, ly): chiuso = arco a sinistra fino al corpo, aperto = arco
	// spostato a destra; il corpo c'e' sempre
	const int lx = LUCCHETTO_X, ly = LUCCHETTO_Y;
	pannello_disegna(p, 0);
	CONTROLLA(display_legge(p.display, lx + 2, ly + 5) == C_GIALLO && display_legge(p.display, lx + 1, ly + 8) == C_GIALLO
			  && display_legge(p.display, lx + 10, ly - 1) != C_GIALLO, "lucchetto chiuso non disegnato");
	pannello_encoder(p, 4, -1, 0);
	pannello_disegna(p, 0);
	CONTROLLA(display_legge(p.display, lx + 2, ly + 2) != C_SPENTO && display_legge(p.display, lx + 12, ly + 4) == C_SPENTO
			  && display_legge(p.display, lx + 1, ly + 8) == C_SPENTO, "lucchetto aperto non disegnato");
	printf("ENV LINK: inviluppi insieme, copia all'accensione, separati da spento, lucchetto controllati\n");
}

static void prova_comandi()
{
	psynth_inizia(psynth);
	static Pannello p; pannello_inizia(p, &psynth.memorie, verso_core0, nullptr);
	CONTROLLA(p.pagina == PAG_PLAY && p.numero_suono == SUONO_INIZIALE, "all'accensione: pagina %d, suono %d", p.pagina, p.numero_suono);
	// pulsanti 1-7 = pagine 1-7, da qualsiasi pagina
	for (int t = 0; t < TASTO_ENTER; t++) for (int da = 0; da < TASTO_ENTER; da++) {
		p.pagina = da; pannello_tasto(p, t, 0);
		CONTROLLA(p.pagina == t, "pulsante %d dalla pagina %d: pagina %d", t + 1, da + 1, p.pagina);
	}
	pannello_tasto(p, NUM_TASTI, 0); pannello_tasto(p, -1, 0);
	CONTROLLA(p.pagina == TASTO_ENTER - 1, "pulsante fuori dai limiti: pagina %d", p.pagina);
	// PLAY: E1 banco (stesso posto nel banco), E2 suono di fila 11-88, ai bordi si ferma
	pannello_tasto(p, TASTO_PLAY, 0);
	CONTROLLA(pannello_casella(p, 0) == CASELLA_BANCO && pannello_casella(p, 1) == CASELLA_SUONO && pannello_casella(p, 7) == CASELLA_VOLUME, "PLAY: E1, E2, E8");
	CONTROLLA(PARAMETRI[pannello_casella(p, 2)].campo == &Suono::taglio && PARAMETRI[pannello_casella(p, 6)].campo == &Suono::chorus, "PLAY: comandi rapidi");
	pannello_encoder(p, 1, 3, 0); pannello_encoder(p, 0, 2, 0);
	svuota();
	CONTROLLA(p.numero_suono == 19 && psynth.suono == 19, "E2 +3, E1 +2: suono %d, strumento %d (atteso 19 = 34)", p.numero_suono, psynth.suono);
	CONTROLLA(uguali(p.suono, suono_fabbrica(19).s), "suono 34 non caricato");
	pannello_encoder(p, 0, 100, 0); CONTROLLA(p.numero_suono == 59, "banco oltre l'ultimo: %d", p.numero_suono);
	pannello_encoder(p, 1, 100, 0); CONTROLLA(p.numero_suono == 63, "suono oltre l'88: %d", p.numero_suono);
	pannello_encoder(p, 1, -1000, 0); CONTROLLA(p.numero_suono == 0, "suono sotto l'11: %d", p.numero_suono);
	// disegno PLAY: il suono 3 del banco 2 (23) colorato nella griglia, il 2 no; pallino rosso solo se modificato
	pannello_encoder(p, 1, 10, 0);
	pannello_disegna(p, 0);
	CONTROLLA(display_legge(p.display, 8 + 2 * 76 + 60, 72 + 2) == C_VIOLA_SCURO, "PLAY: suono scelto non colorato");
	CONTROLLA(display_legge(p.display, 8 + 76 + 60, 72 + 2) == C_CASELLA, "PLAY: suono non scelto colorato");
	CONTROLLA(display_legge(p.display, 3, 3) == C_VIOLA && !pannello_modificato(p) && contati(p.display, C_ROSSO) == 0, "PLAY: titolo o modificato");
	// un parametro cambiato: modificato; il pulsante del suo encoder lo riporta al valore salvato
	pannello_encoder(p, 2, -7, 0);
	pannello_disegna(p, 0);
	CONTROLLA(pannello_modificato(p) && contati(p.display, C_ROSSO) > 20, "taglio cambiato: modificato non mostrato");
	pannello_pulsante(p, 2, 0);
	svuota();
	CONTROLLA(!pannello_modificato(p) && uguali(psynth.strumento.parti[0].suono, suono_fabbrica(10).s), "pulsante dell'encoder: valore salvato non ripreso");
	// SALVA: ENTER da OSCILLATORE, destinazione 88, nome "AB", ENTER = memoria scritta e si torna indietro
	pannello_tasto(p, 1, 0);
	pannello_encoder(p, 0, 3, 0);										// forma: TRIANGOLO
	pannello_tasto(p, TASTO_ENTER, 0);
	char atteso[LUNGO_NOME + 1];											// il nome della memoria 23, con gli spazi
	snprintf(atteso, sizeof atteso, "%-10s", psynth.memorie.m[10].nome);
	CONTROLLA(p.pagina == PAG_SALVA && p.destinazione == 10 && !strcmp(p.nome, atteso), "SALVA: pagina %d, destinazione %d, nome '%s'", p.pagina, p.destinazione, p.nome);
	pannello_encoder(p, 0, 9, 0); pannello_encoder(p, 1, 99, 0);
	CONTROLLA(p.destinazione == 63, "destinazione %d", p.destinazione);
	// la ruota delle lettere gira in tondo; la posizione si ferma ai bordi
	pannello_encoder(p, 3, -(carattere_indice(p.nome[0]) + 1), 0);		// uno prima dello spazio
	CONTROLLA(p.nome[0] == CARATTERI_NOME[NUM_CARATTERI_NOME - 1], "prima lettera - (indice+1) deve dare l'ultimo carattere: '%c'", p.nome[0]);
	pannello_encoder(p, 3, 2, 0); CONTROLLA(p.nome[0] == 'A', "in giro in avanti: '%c'", p.nome[0]);
	pannello_encoder(p, 2, 50, 0); CONTROLLA(p.cursore == LUNGO_NOME - 1, "posizione oltre la fine: %d", p.cursore);
	auto lettera = [&](int k, char c) {
		pannello_encoder(p, 2, k - p.cursore, 0);
		pannello_encoder(p, 3, carattere_indice(c) - carattere_indice(p.nome[k]), 0);
	};
	lettera(1, 'B');
	for (int k = 2; k < LUNGO_NOME; k++) lettera(k, ' ');
	CONTROLLA(!strcmp(p.nome, "AB        "), "nome in scrittura '%s'", p.nome);
	Suono modificato = p.suono;
	pannello_tasto(p, TASTO_ENTER, 1234);
	svuota();
	CONTROLLA(p.pagina == PAG_OSCILLATORE && p.numero_suono == 63 && psynth.suono == 63, "dopo ENTER: pagina %d, suono %d / %d", p.pagina, p.numero_suono, psynth.suono);
	CONTROLLA(!strcmp(psynth.memorie.m[63].nome, "AB") && uguali(psynth.memorie.m[63].s, modificato) && p.salvataggi == 1, "memoria 88 non scritta ('%s')", psynth.memorie.m[63].nome);
	CONTROLLA(uguali(psynth.strumento.parti[0].suono, modificato) && !pannello_modificato(p), "dopo il salvataggio il suono e' cambiato");
	CONTROLLA(uguali(psynth.memorie.m[10].s, suono_fabbrica(10).s), "la memoria di partenza (23) e' cambiata");
	pannello_disegna(p, 2000); CONTROLLA(contati(p.display, C_VERDE) > 20, "SALVATO non mostrato");
	pannello_disegna(p, 4000); CONTROLLA(contati(p.display, C_VERDE) == 0, "SALVATO ancora mostrato dopo 2 s");
	// nome tutto spazi -> "NO NAME"; PLAY in SALVA annulla, un pulsante di pagina annulla e ci va
	pannello_tasto(p, TASTO_ENTER, 0);
	for (int k = 0; k < LUNGO_NOME; k++) { p.cursore = k; pannello_encoder(p, 3, -carattere_indice(p.nome[k]), 0); }
	pannello_tasto(p, TASTO_ENTER, 0);
	CONTROLLA(!strcmp(psynth.memorie.m[63].nome, "NO NAME"), "nome vuoto: '%s'", psynth.memorie.m[63].nome);
	pannello_tasto(p, TASTO_ENTER, 0); pannello_encoder(p, 1, -5, 0); pannello_tasto(p, TASTO_PLAY, 0);
	CONTROLLA(p.pagina == PAG_PLAY && p.salvataggi == 2 && p.numero_suono == 63, "PLAY in SALVA non annulla");
	pannello_tasto(p, TASTO_ENTER, 0); pannello_tasto(p, 4, 0);
	CONTROLLA(p.pagina == 4 && p.salvataggi == 2, "pagina in SALVA non annulla");
	// pagine dei parametri: ogni casella il parametro della tabella, il volume nella sua casella
	for (int pg = PAG_OSCILLATORE; pg <= PAG_MODO; pg++)
		for (int e = 0; e < NUM_ENCODER; e++) {
			p.pagina = pg;
			int atteso = CASELLA_VUOTA;
			for (int i = 0; i < NUM_PARAMETRI; i++) if (PARAMETRI[i].pagina == pg && PARAMETRI[i].casella == e) atteso = i;
			if (pg == PAGINA_MODO && e == CASELLA_DEL_VOLUME) atteso = CASELLA_VOLUME;
			CONTROLLA(pannello_casella(p, e) == atteso, "pagina %d E%d: %d invece di %d", pg + 1, e + 1, pannello_casella(p, e), atteso);
		}
	// limiti di un parametro: oltre il massimo non si va e non si manda niente
	p.pagina = PAG_FILTRI;
	pannello_encoder(p, 1, 500, 0);
	CONTROLLA(p.suono.taglio == 127, "taglio oltre il massimo: %d", p.suono.taglio);
	int prima = messaggi;
	pannello_encoder(p, 1, 3, 0);
	CONTROLLA(messaggi == prima, "al massimo un giro in piu' non deve mandare messaggi");
	// casella evidenziata per 2 s
	p.pagina = PAG_OSCILLATORE;
	pannello_encoder(p, 5, 1, 1000);
	pannello_disegna(p, 1500);
	int x = 80 + 74, y = 136 + 52 + 4;
	CONTROLLA(display_legge(p.display, x, y) == C_ARANCIO_SCURO, "casella appena toccata non evidenziata (%d)", display_legge(p.display, x, y));
	pannello_disegna(p, 3100);
	CONTROLLA(display_legge(p.display, x, y) == C_CASELLA, "casella ancora evidenziata dopo 2 s");
	// ogni pagina mostra la sua curva: il riquadro e' uguale a quello disegnato direttamente
	const Riquadro R = { 4, 24, 312, 110 };
	for (int pg = PAG_OSCILLATORE; pg <= PAG_MODO; pg++) {
		const uint8_t chiaro = COLORE_PAGINA[pg][0], scuro = COLORE_PAGINA[pg][1];
		for (int n = 0; n < 3; n++) {
			p.pagina = pg; p.toccato = -1;
			p.suono = suono_fabbrica(n * 21 % NUM_SUONI).s;
			pannello_disegna(p, 0);
			display_pulisci(d, C_FONDO);
			display_rettangolo(d, R.x, R.y, R.l, R.a, C_NERO);
			display_cornice(d, R.x, R.y, R.l, R.a, C_BORDO);
			const Suono& q = p.suono;
			if (pg == PAG_OSCILLATORE) grafica_oscillatore(d, R, q, chiaro, scuro);
			else if (pg == PAG_FILTRI) grafica_filtro(d, R, q, chiaro, scuro);
			else if (pg == PAG_INV_FILTRO) grafica_adsr(d, R, q.f_attacco, q.f_decadimento, q.f_sostegno, q.f_rilascio, false, chiaro, scuro);
			else if (pg == PAG_INV_VOLUME) grafica_adsr(d, R, q.attacco, q.decadimento, q.sostegno, q.rilascio, q.vca_porta, chiaro, scuro);
			else if (pg == PAG_LFO) grafica_lfo(d, R, q, chiaro, scuro);
			else grafica_modo(d, R, q, chiaro, scuro);
			int diversi = 0;
			for (int yy = R.y; yy < R.y + R.a; yy++)
				for (int xx = R.x; xx < R.x + R.l; xx++) {
					const bool zona_link = (pg == PAG_INV_FILTRO || pg == PAG_INV_VOLUME) && yy >= LUCCHETTO_Y && yy < LUCCHETTO_Y + 13
										&& xx >= LUCCHETTO_X - 4 - display_larghezza_testo("LINK") && xx < LUCCHETTO_X + 11;
					if (!zona_link) diversi += display_legge(d, xx, yy) != display_legge(p.display, xx, yy);
				}
			CONTROLLA(diversi == 0, "pagina %d, suono %d: curva diversa in %d pixel", pg + 1, n, diversi);
			CONTROLLA(display_legge(p.display, 3, 3) == chiaro, "pagina %d: colore del titolo", pg + 1);
		}
	}
	printf("pulsanti e pagine, PLAY (banco, suono, limiti, modificato), SALVA (nome, conferma, annulla), curve controllati\n");
}

// BANK A/B (pulsante e banco dei pad della MPK), pad: tocco breve = lancia / coda / stop, tenuto 1 s =
// registra (tempo reale o a passi secondo E4), pagina SEQ: caselle, encoder sul pattern scelto, disegno
static void prova_banco_b()
{
	psynth_inizia(psynth);
	static Pannello p; pannello_inizia(p, &psynth.memorie, verso_core0, nullptr);
	p.seq = &psynth.seq;
	const Sequencer& s = psynth.seq;
	auto battuta = [&]() {				// fino all'inizio della battuta dopo (o allo stop)
		for (int i = 0; i < 200000 && seq_gira(s) && !(s.passo % SEQ_PASSI_BATTUTA == 0 && s.tick == 0); i++) svuota();
		for (int i = 0; i < 200000 && seq_gira(s) && s.passo % SEQ_PASSI_BATTUTA == 0 && s.tick == 0; i++) svuota();
	};
	pannello_tasto(p, PAG_LFO, 0);
	pannello_banco(p, true);
	pannello_banco(p, true);			// la MPK lo ripete a ogni pad del banco B: non deve perdere la pagina
	CONTROLLA(p.banco_b && p.pagina == PAG_SEQ, "BANK B: pagina %d", p.pagina);
	static const int attese[8] = { CASELLA_PATTERN, CASELLA_BPM, CASELLA_QUANT, CASELLA_REC, CASELLA_BANCO, CASELLA_SUONO, CASELLA_PAUSA, CASELLA_VOLUME };
	for (int e = 0; e < 8; e++) CONTROLLA(pannello_casella(p, e) == attese[e], "SEQ: casella E%d", e + 1);
	// passi della song: E6 della pagina SETUP (qui si passa da SETUP e si torna a SEQ)
	auto passi = [&](int n) { p.pagina = PAG_SETUP; pannello_encoder(p, 5, n, 0); p.pagina = PAG_SEQ; svuota(); };
	pannello_encoder(p, 2, 1, 0); svuota(); CONTROLLA(s.quant == 2, "SEQ E3: QUANT 1/8 (%d)", s.quant);
	pannello_encoder(p, 2, -1, 0); svuota(); CONTROLLA(s.quant == 1, "SEQ E3: QUANT 1/16 (%d)", s.quant);
	// tocco breve: si decide al rilascio; a fermo la traccia parte subito
	pannello_tasto(p, 2, 1000); svuota();
	CONTROLLA(s.stato == SEQ_FERMO && p.pagina == PAG_SEQ, "pad premuto: deve aspettare il rilascio");
	pannello_tempo(p, 1500); pannello_tasto_su(p, 2, 1600); svuota();
	CONTROLLA(s.stato == SEQ_SUONA && s.accesa[2], "tocco breve a fermo: la traccia parte (stato %d)", s.stato);
	CONTROLLA(pannello_stato_pad(p, 2) == 3 && pannello_stato_pad(p, 0) == 1 && pannello_stato_pad(p, 5) == 0 && pannello_stato_pad(p, 6) == 0,
			  "LED dei pad: suona, con note, vuota, pad 7");
	// mentre suona: entra / esce alla battuta dopo
	pannello_tasto(p, 0, 2000); pannello_tasto_su(p, 0, 2100); svuota();
	pannello_tasto(p, 2, 2200); pannello_tasto_su(p, 2, 2300); svuota();
	CONTROLLA(!s.accesa[0] && s.accesa[2] && pannello_stato_pad(p, 0) == 2 && pannello_stato_pad(p, 2) == 2, "mentre suona: entra ed esce alla battuta, non subito");
	battuta();
	CONTROLLA(s.accesa[0] && !s.accesa[2] && pannello_stato_pad(p, 0) == 3, "alla battuta: traccia 1 dentro, 3 fuori");
	pannello_tasto(p, 0, 2400); pannello_tasto_su(p, 0, 2500); svuota();
	battuta();
	CONTROLLA(s.stato == SEQ_FERMO, "nessuna traccia: il sequencer si ferma da solo (stato %d)", s.stato);
	// tenuto 1 s: sceglie la traccia (il pannello mostra il suo suono) e accende la registrazione; ritenuto: la spegne
	pannello_tasto(p, 5, 3000); pannello_tempo(p, 3999); svuota();
	CONTROLLA(s.rec == REC_NO, "tenuto meno di 1 s: niente");
	pannello_tempo(p, 4000); svuota();
	CONTROLLA(s.rec != REC_NO && s.scelta == 5 && s.attesa > 0 && pannello_stato_pad(p, 5) == 4, "tenuto 1 s: registra con la battuta di attesa (rec %d)", s.rec);
	CONTROLLA(p.numero_suono == seq_song(s).traccia[5].suono, "traccia scelta: il pannello non mostra il suo suono");
	pannello_tempo(p, 5000); pannello_tasto_su(p, 5, 5100); svuota();
	CONTROLLA(s.rec != REC_NO && !s.cambio[5], "rilascio dopo la registrazione: niente altro");
	pannello_tasto(p, 5, 5200); pannello_tempo(p, 6200); pannello_tasto_su(p, 5, 6300); svuota();
	CONTROLLA(s.rec == REC_NO, "ritenuto 1 s: registrazione spenta");
	battuta();
	// E4 = a passi; tenuto = scrittura a passi; E7 premuto = passo vuoto; ritoccare il pad = fine
	CONTROLLA(p.modo_rec == REC_SOSTITUISCI && s.sostituisci, "E4: REPL all'inizio");
	pannello_encoder(p, 3, 1, 0); svuota(); CONTROLLA(p.modo_rec == REC_SOVRAINCIDI && !s.sostituisci, "E4: OVER");
	pannello_encoder(p, 3, -1, 0); svuota(); CONTROLLA(p.modo_rec == REC_SOSTITUISCI && s.sostituisci, "E4: di nuovo REPL");
	pannello_encoder(p, 3, 2, 0); svuota(); CONTROLLA(p.modo_rec == REC_A_PASSI && s.sostituisci, "E4: a passi (REPL resta nel sequencer)");
	pannello_encoder(p, 3, 5, 0); CONTROLLA(p.modo_rec == REC_A_PASSI, "E4: oltre il massimo");
	pannello_tasto(p, 4, 6000); pannello_tempo(p, 7000); pannello_tasto_su(p, 4, 7100); svuota();
	CONTROLLA(s.stato == SEQ_A_PASSI && s.scelta == 4 && s.passo == 0, "tenuto con E4 STEP: scrittura a passi (stato %d)", s.stato);
	pannello_pulsante(p, 6, 0); svuota();
	CONTROLLA(s.passo == 1, "E7 REST premuto: passo vuoto (passo %d)", s.passo);
	pannello_tasto(p, 4, 8000); pannello_tasto_su(p, 4, 8100); svuota();
	CONTROLLA(s.stato == SEQ_FERMO, "ritoccare il pad scritto a passi: fine (stato %d)", s.stato);
	// E1 traccia (con il suo suono), E2 BPM, passi della song (SETUP E6), con i limiti
	pannello_encoder(p, 0, -10, 0); svuota(); CONTROLLA(s.scelta == 0, "E1 sotto la prima: %d", s.scelta);
	pannello_encoder(p, 0, 1, 0); svuota();
	pannello_encoder(p, 0, 2, 0); svuota(); CONTROLLA(s.scelta == 3 && p.numero_suono == seq_song(s).traccia[3].suono, "E1 +1 +2: %d", s.scelta);
	pannello_encoder(p, 0, 100, 0); svuota(); CONTROLLA(s.scelta == SEQ_TRACCE - 1, "E1 oltre l'ultima: %d", s.scelta);
	int bpm = seq_song(s).bpm, lung = seq_song(s).lunghezza;
	pannello_encoder(p, 1, 5, 0); svuota(); CONTROLLA(seq_song(s).bpm == bpm + 5, "E2 +5: %d", seq_song(s).bpm);
	pannello_encoder(p, 1, 1000, 0); svuota(); CONTROLLA(seq_song(s).bpm == SEQ_BPM_MAX, "E2 massimo: %d", seq_song(s).bpm);
	passi(-3); CONTROLLA(seq_song(s).lunghezza == lung - 3, "passi -3: %d", seq_song(s).lunghezza);
	passi(-100); CONTROLLA(seq_song(s).lunghezza == 1, "passi minimo: %d", seq_song(s).lunghezza);
	passi(100); CONTROLLA(seq_song(s).lunghezza == SEQ_PASSI, "passi massimo (4 battute): %d", seq_song(s).lunghezza);
	passi(-32);
	// disegno: traccia 1 (accordi lunghi) scelta e lanciata: pad verde con la cornice bianca, colonna del passo
	// che suona, una nota
	pannello_encoder(p, 0, -10, 0); svuota();
	pannello_tasto(p, 0, 9000); pannello_tasto_su(p, 0, 9100); svuota();
	// fine del passo 1: il prossimo tick e' l'inizio del passo 2 (passo 1, tick 0), ma suona ancora il passo 1
	for (int i = 0; i < 100000 && !(s.passo == 1 && s.tick == 0); i++) svuota();
	pannello_disegna(p, 0);
	CONTROLLA(display_legge(p.display, 192 + 1, 31) == C_VERDE, "SEQ: pad 1 che suona non verde");
	CONTROLLA(display_legge(p.display, 192 - 1, 29) == C_BIANCO && display_legge(p.display, 192 + 14 - 1, 29) != C_BIANCO, "SEQ: cornice della traccia scelta");
	// griglia da x 14, y 64, colonne da 9; il passo 1 suona (colonna verde scuro), il 2 no; note 53-67 = 15
	// righe da 4 pixel dalla y 68; la 64 (passo 1, lunga) e' la quarta: y 80
	CONTROLLA(display_legge(p.display, 15, 65) == C_VERDE_SCURO && display_legge(p.display, 24, 65) == C_FONDO, "SEQ: colonna del passo che suona");
	CONTROLLA(display_legge(p.display, 15, 81) == C_VERDE && display_legge(p.display, 15, 77) == C_VERDE_SCURO && display_legge(p.display, 100, 81) == C_VERDE,
			  "SEQ: nota lunga del passo 1");
	// oltre 32 passi la griglia mostra le 4 battute: colonne da 4 pixel dalla x 30
	passi(32);
	pannello_disegna(p, 0);
	CONTROLLA(display_legge(p.display, 31, 65) == C_VERDE_SCURO && display_legge(p.display, 35, 65) == C_FONDO && display_legge(p.display, 31 + 4 * 63, 65) != C_NERO
			  && display_legge(p.display, 31, 81) == C_VERDE, "SEQ: griglia da 64 passi (%d %d %d %d, %d passi)", display_legge(p.display, 31, 65), display_legge(p.display, 35, 65), display_legge(p.display, 31 + 4 * 63, 65), display_legge(p.display, 31, 81), seq_song(s).lunghezza);
	passi(-32);
	// scelta la traccia 3: la cornice passa al pad 3
	pannello_encoder(p, 0, 2, 0); svuota();
	pannello_disegna(p, 0);
	CONTROLLA(s.scelta == 2 && display_legge(p.display, 192 + 28 - 1, 29) == C_BIANCO && display_legge(p.display, 192 - 1, 29) != C_BIANCO,
			  "SEQ: cornice sulla traccia 3 scelta");
	pannello_encoder(p, 0, -2, 0); svuota();
	// ritorno in A: la pagina di prima; da SALVA si annulla; il pulsante A/B scambia; in A i pulsanti sono pagine
	pannello_banco(p, false);
	CONTROLLA(!p.banco_b && p.pagina == PAG_LFO, "BANK A: torna alla pagina %d (e' %d)", PAG_LFO, p.pagina);
	pannello_tasto(p, TASTO_ENTER, 0); pannello_banco(p, true); pannello_banco(p, false);
	CONTROLLA(p.pagina == PAG_LFO, "SALVA annullato dal BANK B: pagina %d", p.pagina);
	pannello_ab(p); CONTROLLA(p.banco_b, "A/B: B");
	pannello_ab(p); CONTROLLA(!p.banco_b, "A/B: A");
	int prima = s.stato;
	pannello_tasto(p, 2, 0); pannello_tasto_su(p, 2, 10); svuota();
	CONTROLLA(p.pagina == PAG_FILTRI && s.stato == prima, "BANK A: pulsante = pagina, il sequencer non cambia");
	printf("BANK A/B, pad delle tracce (subito a fermo, alla battuta mentre suona, stop da solo, tenuto = registra, a passi), pagina SEQ controllati\n");
}

// pad 7 = MIX (volumi delle tracce, song, CLEAR con conferma), pad 8 = SETUP (metronomo, clock, modo di
// registrazione); conto alla rovescia della registrazione sulla pagina SEQ
static bool colore_nel_riquadro(const Display& d, int x, int y, int l, int a, uint8_t c)
{
	for (int j = y; j < y + a; j++) for (int i = x; i < x + l; i++) if (display_legge(d, i, j) == c) return true;
	return false;
}
static void prova_mix_setup()
{
	psynth_inizia(psynth);
	static Pannello p; pannello_inizia(p, &psynth.memorie, verso_core0, nullptr);
	p.seq = &psynth.seq;
	const Sequencer& s = psynth.seq;
	auto pad = [&](int k, uint32_t ms) { pannello_tasto(p, k, ms); pannello_tasto_su(p, k, ms + 50); svuota(); };
	pannello_banco(p, true);
	pad(PAD_MIX, 100);
	CONTROLLA(p.pagina == PAG_MIX && pannello_stato_pad(p, PAD_MIX) == 5 && pannello_stato_pad(p, PAD_SETUP) == 0, "pad 7: pagina MIX");
	for (int e = 0; e < 6; e++) CONTROLLA(pannello_casella(p, e) == CASELLA_VOL_TRACCIA - e, "MIX: E%d volume della traccia", e + 1);
	CONTROLLA(pannello_casella(p, 6) == CASELLA_SONG && pannello_casella(p, 7) == CASELLA_CANCELLA, "MIX: E7 song, E8 clear");
	pannello_encoder(p, 2, -10, 200); svuota();
	CONTROLLA(seq_song(s).traccia[2].volume == 90 && psynth.strumento.parti[2].volume == 90 && s.scelta == 0, "MIX: volume della traccia 3 (%d)", seq_song(s).traccia[2].volume);
	pannello_encoder(p, 5, 100, 200); svuota();
	CONTROLLA(seq_song(s).traccia[5].volume == 127, "MIX: volume al massimo");
	// disegno: cursore della traccia 1 (volume 100 = 48 pixel su 62, non suona), cornice della traccia scelta
	pannello_disegna(p, 300);
	CONTROLLA(display_legge(p.display, 24, 90) == C_GIALLO_SCURO && display_legge(p.display, 24, 40) == C_GRIGLIA && display_legge(p.display, 20, 50) == C_BIANCO
			  && display_legge(p.display, 60, 50) != C_BIANCO, "MIX: disegno dei cursori");
	// song: a fermo subito; il pannello mostra il suono della traccia scelta nella song nuova
	psynth.seq.song[2].traccia[0].suono = 40;
	pannello_encoder(p, 6, 2, 400); svuota(); pannello_tempo(p, 400);
	CONTROLLA(s.corrente == 2 && p.numero_suono == 40, "MIX: song 3 (%d), suono mostrato %d", s.corrente, p.numero_suono);
	bool uguale = true;
	for (const Parametro& q : PARAMETRI) uguale = uguale && psynth.strumento.parti[0].suono.*q.campo == psynth.memorie.m[40].s.*q.campo;
	CONTROLLA(uguale, "MIX: la parte 1 non ha il suono della song nuova");
	{	// reset di fabbrica delle song (dal menu dell'emulatore): torna la song 1 e il suo suono, anche a song uguale
		Sequencer copia = psynth.seq;
		psynth.seq.song[0].traccia[0].suono = 41; psynth.seq.corrente = 0; p.song_vista = 0;
		psynth_comando_seq(psynth, SC_FABBRICA, 0); svuota(); pannello_tempo(p, 450);
		CONTROLLA(s.corrente == 0 && p.numero_suono == SEQ_SUONI_INIZIO[0], "reset delle song: suono mostrato %d", p.numero_suono);
		psynth.seq = copia; p.song_vista = s.corrente; p.rifatte_viste = s.rifatte;
		p.numero_suono = 40; p.suono = psynth.memorie.m[40].s;
	}
	pannello_encoder(p, 6, -5, 500); svuota(); pannello_tempo(p, 500);
	CONTROLLA(s.corrente == 0 && p.numero_suono == seq_song(s).traccia[0].suono, "MIX: ritorno alla song 1");
	// CLEAR: due tocchi entro 3 s
	CONTROLLA(!seq_vuota(seq_song(s).traccia[0]), "song 1: la traccia 1 dovrebbe avere note");
	pannello_pulsante(p, 7, 10000); svuota();
	CONTROLLA(!seq_vuota(seq_song(s).traccia[0]) && p.ms_cancella, "CLEAR: il primo tocco svuota gia'");
	pannello_tempo(p, 13000);
	CONTROLLA(!p.ms_cancella, "CLEAR: la richiesta non scade");
	pannello_pulsante(p, 7, 14000); svuota();
	pannello_pulsante(p, 7, 17000); svuota();						// 3 s dopo (senza pannello_tempo): chiede di nuovo conferma
	CONTROLLA(!seq_vuota(seq_song(s).traccia[0]) && p.ms_cancella == 17000, "CLEAR: secondo tocco dopo 3 s accettato");
	pannello_pulsante(p, 7, 19999); svuota();
	CONTROLLA(seq_vuota(seq_song(s).traccia[0]) && !seq_vuota(seq_song(s).traccia[1]) && !p.ms_cancella, "CLEAR: il secondo tocco non svuota la traccia scelta");
	pad(PAD_MIX, 20000);
	CONTROLLA(p.pagina == PAG_SEQ, "pad 7 ritoccato: torna a SEQ");
	// giro forte (manopole senza pulsante): su CLEAR orario = premuto, antiorario = annulla
	pannello_encoder(p, 0, 1, 20010); svuota();						// traccia 2 (l'arpeggio)
	pad(PAD_MIX, 20020);
	const Traccia& t2 = seq_song(s).traccia[1];
	pannello_encoder(p, 7, 3, 20100); pannello_encoder(p, 7, 3, 20200);
	CONTROLLA(!p.ms_cancella, "giro forte: 6 passi bastano gia'");
	pannello_encoder(p, 7, 3, 20900);								// troppo lento: il conto riparte
	CONTROLLA(!p.ms_cancella, "giro forte: lento conta lo stesso");
	pannello_encoder(p, 7, 4, 21000); pannello_encoder(p, 7, 4, 21100);
	CONTROLLA(p.ms_cancella, "giro forte orario: CLEAR non premuto");
	pannello_encoder(p, 7, 10, 21300); svuota();					// il resto dello stesso giro non conta
	CONTROLLA(!seq_vuota(t2) && p.ms_cancella, "giro forte: il resto del giro ha premuto ancora");
	pannello_encoder(p, 7, -9, 21700); svuota();
	CONTROLLA(!p.ms_cancella && !seq_vuota(t2), "giro forte antiorario: CLEAR non annullato");
	pannello_encoder(p, 7, 9, 22300); svuota();
	pannello_encoder(p, 7, 9, 22900); svuota();
	CONTROLLA(seq_vuota(t2) && s.scelta == 1, "due giri forti: la traccia 2 non e' vuota");
	pad(PAD_MIX, 23000);
	// SETUP
	pad(PAD_SETUP, 20100);
	CONTROLLA(p.pagina == PAG_SETUP && pannello_stato_pad(p, PAD_SETUP) == 5, "pad 8: pagina SETUP");
	static const int attese[8] = { CASELLA_CLICK, CASELLA_CLICK_LIVELLO, CASELLA_CLOCK, CASELLA_REC, CASELLA_QUANT, CASELLA_PASSI, CASELLA_VUOTA, CASELLA_VOLUME };
	for (int e = 0; e < 8; e++) CONTROLLA(pannello_casella(p, e) == attese[e], "SETUP: casella E%d", e + 1);
	// E5 QUANT: 1/16 -> 1/8 -> 1/4 e indietro, con i limiti
	pannello_encoder(p, 4, 1, 0); svuota(); CONTROLLA(s.quant == 2, "QUANT +1: %d", s.quant);
	pannello_encoder(p, 4, 1, 0); svuota(); pannello_encoder(p, 4, 1, 0); svuota(); CONTROLLA(s.quant == 4, "QUANT massimo: %d", s.quant);
	pannello_encoder(p, 4, -1, 0); svuota(); CONTROLLA(s.quant == 2, "QUANT -1: %d", s.quant);
	pannello_encoder(p, 4, -1, 0); svuota(); pannello_encoder(p, 4, -1, 0); svuota(); CONTROLLA(s.quant == 1, "QUANT minimo: %d", s.quant);
	pannello_encoder(p, 0, 1, 0); pannello_encoder(p, 1, -5, 0); pannello_encoder(p, 2, 1, 0); pannello_encoder(p, 3, 1, 0); svuota();
	CONTROLLA(s.click && s.click_livello == 3 && s.solo_interno && p.modo_rec == REC_SOVRAINCIDI && !s.sostituisci, "SETUP: click, livello, clock, modo");
	pannello_encoder(p, 0, -1, 0); pannello_encoder(p, 2, -1, 0); pannello_encoder(p, 3, -1, 0); svuota();
	CONTROLLA(!s.click && !s.solo_interno && p.modo_rec == REC_SOSTITUISCI && s.sostituisci, "SETUP: indietro");
	pad(PAD_SETUP, 20200);
	CONTROLLA(p.pagina == PAG_SEQ, "pad 8 ritoccato: torna a SEQ");
	// registrazione chiesta mentre suona: conto alla rovescia in rosso
	pad(1, 20300);
	for (int i = 0; i < 1000; i++) svuota();
	pannello_tasto(p, 1, 21000); pannello_tempo(p, 22000); pannello_tasto_su(p, 1, 22100); svuota();
	CONTROLLA(s.rec == REC_ATTESA && s.attesa_battute == 2 && s.scelta == 1, "pad tenuto mentre suona: attesa (rec %d)", s.rec);
	pannello_disegna(p, 22200);
	CONTROLLA(colore_nel_riquadro(p.display, 62, 30, 120, 14, C_ROSSO), "SEQ: conto alla rovescia della registrazione");
	printf("pagine MIX (volumi, song, CLEAR con conferma) e SETUP (metronomo, clock, modo), conto alla rovescia controllati\n");
}

int main()
{
	prova_parametri();
	prova_display();
	prova_curve();
	prova_memorie();
	prova_coerenza();
	prova_comandi();
	prova_link();
	prova_banco_b();
	prova_mix_setup();
	if (errori) { printf("FALLITA: %d errori\n", errori); return 1; }
	printf("TUTTO BENE\n");
	return 0;
}
