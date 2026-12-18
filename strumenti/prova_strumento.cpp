// prova_strumento.cpp - prove dello strumento a 16 voci: assegnazione delle voci, note rubate, pedale,
// pitch bend, "tutto spento", unisono, glide dall'ultima nota, velocity, chorus stereo, livello e saturazione
// della miscela, coda dei messaggi. Multitimbrico (8 parti): con una parte sola campioni identici alla copia
// congelata (congelato/strumento_v1), parti che suonano insieme ognuna col suo suono (= somma delle parti
// suonate da sole), note rubate fra parti, ripetizione / rilascio / pedale / bend / LFO / volume per parte.
//   prova_strumento     -> uscita 0 = bene (con le copie mutate di prova_strumento.sh deve fallire)

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <vector>
#include "strumento.h"
#include "parametri.h"
#include "coda.h"
namespace vecchio {						// lo strumento prima del multitimbrico (18/12/2026), congelato
#include "strumento_v1.h"
#include "strumento_v1.cpp"
}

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
	strumento_midi(s, 0xE0, 0x7F, 0x7F); CONTROLLA(s.parti[0].bend == 511, "bend massimo %d", s.parti[0].bend);
	strumento_midi(s, 0xE0, 0x00, 0x00); CONTROLLA(s.parti[0].bend == -512, "bend minimo %d", s.parti[0].bend);
	strumento_midi(s, 0xE0, 0x00, 0x40); CONTROLLA(s.parti[0].bend == 0, "bend al centro %d", s.parti[0].bend);
	// il bend arriva alla voce
	strumento_midi(s, 0xE0, 0x00, 0x60);
	on(s, 64); blocchi(s, 1);
	int w = voce_di(s, 64);
	CONTROLLA(w >= 0 && s.voci[w].passo_osc == 64 * 256 + s.parti[0].bend, "bend non applicato all'altezza (%d)", w >= 0 ? s.voci[w].passo_osc : -1);
	printf("pedale e pitch bend controllati\n");
}

// l'LFO (uno per tutto lo strumento, KR-106) resta pieno anche a tasti su; il ritardo riparte (ampiezza da 0)
// solo alla prima nota dopo che tutti i tasti erano su
static void prova_lfo_uscita()
{
	Suono x = suono_prova(); x.vibrato = 60; x.lfo_ritardo = 40;
	Strumento s; strumento_inizia(s, x);
	on(s, 60); blocchi(s, 30000);
	CONTROLLA(s.parti[0].lfo.stato == LFO_PIENO, "LFO non pieno con il tasto giu' (%d)", s.parti[0].lfo.stato);
	on(s, 64); blocchi(s, 1);
	CONTROLLA(s.parti[0].lfo.stato == LFO_PIENO, "LFO ripartito con un tasto ancora giu'");
	off(s, 60); off(s, 64); blocchi(s, 600);
	CONTROLLA(s.parti[0].lfo.stato == LFO_PIENO && s.parti[0].lfo.ampiezza == LFO_UNO, "LFO uscito a tasti su (%d)", s.parti[0].lfo.stato);
	on(s, 67); blocchi(s, 1);
	CONTROLLA(s.parti[0].lfo.stato == LFO_MUTO && s.parti[0].lfo.ampiezza == 0, "LFO: non ripartito (muto) alla nota dopo (%d)", s.parti[0].lfo.stato);
	printf("LFO: resta pieno a tasti su, il ritardo riparte alla prima nota dopo\n");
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
		for (int i = 0; i < 2 * VOCE_BLOCCO; i++) { alto += c[i] == 32767; basso += c[i] == -32768; }	// sinistra e destra
	}
	// un campione puo' finire esattamente a fondo scala senza essere tagliato: al massimo uno su mille
	CONTROLLA(alto > 0 && basso > 0 && s.saturazioni <= alto + basso && s.saturazioni * 1000ull >= (alto + basso) * 999ull,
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

static void prova_unisono()
{
	// spostamenti scritti a mano: simmetrici, gli estremi a +-mezzo semitono con desintonia piena
	CONTROLLA(unisono_scarto(0, 1, 127) == 0, "una voce: nessuno spostamento");
	CONTROLLA(unisono_scarto(0, 2, 127) == -128 && unisono_scarto(1, 2, 127) == 128, "2 voci: -128 / +128");
	const int q[4] = { -128, -42, 42, 128 };
	for (int k = 0; k < 4; k++) CONTROLLA(unisono_scarto(k, 4, 127) == q[k], "4 voci, voce %d: %d invece di %d", k, unisono_scarto(k, 4, 127), q[k]);
	CONTROLLA(unisono_scarto(7, 8, 64) == profondita(64, 128) && unisono_scarto(0, 8, 0) == 0, "8 voci");
	// unisono 4: una nota = 4 voci con la stessa nota, scordate e piu' basse
	Suono x = suono_prova(); x.unisono = 2; x.desintonia = 127;
	Strumento s; strumento_inizia(s, x);
	on(s, 60); blocchi(s, 2);
	CONTROLLA(strumento_voci_attive(s) == 4, "unisono 4: %d voci", strumento_voci_attive(s));
	int32_t somma = 0, minimo = 1 << 30, massimo = -(1 << 30);
	for (int i = 0; i < NUM_VOCI; i++)
		if (voce_attiva(s.voci[i])) {
			const Voce& v = s.voci[i];
			CONTROLLA(v.nota == 60 && v.guadagno == 16384, "unisono 4: voce %d nota %d guadagno %d", i, v.nota, v.guadagno);
			CONTROLLA(v.passo_osc == 60 * 256 + v.scarto_unisono, "unisono: altezza %d con spostamento %d", v.passo_osc, v.scarto_unisono);
			somma += v.scarto_unisono;
			if (v.scarto_unisono < minimo) minimo = v.scarto_unisono;
			if (v.scarto_unisono > massimo) massimo = v.scarto_unisono;
		}
	CONTROLLA(somma == 0 && minimo == -128 && massimo == 128, "unisono 4: spostamenti somma %d da %d a %d", somma, minimo, massimo);
	// 4 note = 16 voci senza rubare; la quinta ruba 4 voci (le piu' vecchie: la prima nota)
	for (int k = 1; k < 4; k++) { on(s, 60 + k); blocchi(s, 1); }
	CONTROLLA(strumento_voci_attive(s) == 16 && s.note_rubate == 0, "4 note in unisono 4: %d voci, %u rubate", strumento_voci_attive(s), s.note_rubate);
	on(s, 70);
	int con70 = 0, con60 = 0;
	for (int i = 0; i < NUM_VOCI; i++) { con70 += s.voci[i].nota == 70; con60 += s.premuta[i] && s.voci[i].nota == 60; }
	CONTROLLA(con70 == 4 && con60 == 0 && s.note_rubate == 4, "quinta nota: %d voci, nota 60 ancora su %d, rubate %u", con70, con60, s.note_rubate);
	// rilascio: tutte le voci della nota
	off(s, 70);
	for (int i = 0; i < NUM_VOCI; i++) if (s.voci[i].nota == 70) CONTROLLA(s.voci[i].env.stato == ENV_RILASCIO, "unisono: voce della nota 70 non rilasciata");
	// la desintonia girata mentre suona arriva subito alle voci
	strumento_midi(s, 0xB0, 86, 0); blocchi(s, 1);
	for (int i = 0; i < NUM_VOCI; i++) CONTROLLA(s.voci[i].scarto_unisono == 0, "desintonia 0: voce %d spostata di %d", i, s.voci[i].scarto_unisono);
	printf("unisono: spostamenti, 4 voci per nota, note rubate a gruppi, rilascio, desintonia dal vivo controllati\n");
}

static void prova_glide_e_velocita()
{
	Suono x = suono_prova(); x.glide = 60;
	Strumento s; strumento_inizia(s, x);
	strumento_midi(s, 0x90, 60, 37);
	int a = voce_di(s, 60);
	CONTROLLA(a >= 0 && s.voci[a].altezza == 60 << 16, "prima nota: niente glide (parte da %d)", a >= 0 ? s.voci[a].altezza : -1);
	CONTROLLA(a >= 0 && s.voci[a].velocita == 37, "velocity non arrivata alla voce (%d)", a >= 0 ? s.voci[a].velocita : -1);
	off(s, 60); blocchi(s, 3);
	on(s, 72);
	int b = voce_di(s, 72);
	CONTROLLA(b >= 0 && s.voci[b].altezza == 60 << 16, "glide: la nota 72 deve partire dalla 60 (%d)", b >= 0 ? s.voci[b].altezza >> 16 : -1);
	blocchi(s, 2);
	CONTROLLA(b >= 0 && s.voci[b].passo_osc > 60 * 256 && s.voci[b].passo_osc < 72 * 256, "glide: altezza %d", b >= 0 ? s.voci[b].passo_osc : -1);
	printf("glide dall'ultima nota e velocity controllati\n");
}

static void prova_chorus()
{
	// lettura frazionaria: su una rampa l'interpolazione lineare e' esatta, anche a cavallo del giro
	static Chorus c;
	for (int i = 0; i < CHORUS_LUNGHEZZA; i++) c.linea[i] = 0;
	c.scrivi = 5000;										// 5000 & 1023 = 904: la rampa passa per lo 0 della linea
	for (int k = 0; k < 900; k++) c.linea[(c.scrivi - k) & CHORUS_MASCHERA] = 1000000 - k * 1000;
	for (int32_t r = 0; r < 899 * 65536; r += 12345) {
		double atteso = 1000000 - r / 65536.0 * 1000;
		CONTROLLA(fabs(chorus_leggi(c, r) - atteso) <= 1, "lettura a %.3f campioni: %d invece di %.1f", r / 65536.0, chorus_leggi(c, r), atteso);
	}
	// spento: uscita = entrata
	int32_t in[VOCE_BLOCCO], sx[VOCE_BLOCCO], dx[VOCE_BLOCCO];
	for (int i = 0; i < VOCE_BLOCCO; i++) in[i] = i * 777 - 5000;
	chorus_blocco(c, CHORUS_SPENTO, in, sx, dx, VOCE_BLOCCO);
	for (int i = 0; i < VOCE_BLOCCO; i++) CONTROLLA(sx[i] == in[i] && dx[i] == in[i], "chorus spento: uscita diversa");
	// valori misurati sul Juno-60 vero (18/12/2026), scritti qui a parte: velocita' (Hz), centro e profondita'
	// del ritardo (ms), letture in senso opposto
	const double J_HZ[4] = { 0, 0.513, 0.862, 9.73 }, J_CENTRO[4] = { 0, 3.05, 3.05, 3.05 }, J_PROF[4] = { 0, 1.85, 1.85, 0.19 };
	const int J_OPPOSTE[4] = { 0, 1, 1, 0 };
	for (int modo = CHORUS_I; modo <= CHORUS_I_II; modo++) {
		const ModoChorusValori& v = CHORUS_VALORI[modo];
		CONTROLLA(fabs(v.inc * 48000.0 / 4294967296.0 - J_HZ[modo]) < 0.001 && fabs(v.centro / 65536.0 / 48 - J_CENTRO[modo]) < 0.001
				  && fabs(v.profondita / 65536.0 / 48 - J_PROF[modo]) < 0.001 && v.opposte == J_OPPOSTE[modo],
				  "modo %d: valori %.3f Hz, %.3f +- %.3f ms, opposte %d invece di quelli del Juno", modo, v.inc * 48000.0 / 4294967296.0,
				  v.centro / 65536.0 / 48, v.profondita / 65536.0 / 48, v.opposte);
	}
	for (int modo = CHORUS_I; modo <= CHORUS_I_II; modo++) {
		// segnale fisso: uscita = segnale + 1,38 x copia (Juno-60: niente compensazione del volume)
		static Chorus d;
		for (int i = 0; i < VOCE_BLOCCO; i++) in[i] = 1 << 20;
		for (int b = 0; b < 100; b++) chorus_blocco(d, modo, in, sx, dx, VOCE_BLOCCO);
		CONTROLLA(abs(sx[0] - (int32_t)((1 << 20) * 2.38)) <= (1 << 20) / 200 && dx[0] == sx[0], "modo %d: guadagno %.4f invece di 2,38", modo, sx[0] / (double)(1 << 20));
		// un impulso ogni 2048 campioni: dove ricompare a sinistra e a destra = ritardo delle due letture
		const ModoChorusValori& m = CHORUS_VALORI[modo];
		double centro = m.centro / 65536.0, prof = m.profondita / 65536.0;
		static Chorus e;
		double min_s = 1e9, max_s = -1e9, peggio_somma = 0, peggio_insieme = 0;
		std::vector<int32_t> L, R;
		for (int b = 0; b < 48000 * 3 / VOCE_BLOCCO; b++) {
			for (int i = 0; i < VOCE_BLOCCO; i++) in[i] = ((b * VOCE_BLOCCO + i) % 2048 == 0) ? (1 << 24) : 0;
			chorus_blocco(e, modo, in, sx, dx, VOCE_BLOCCO);
			for (int i = 0; i < VOCE_BLOCCO; i++) { L.push_back(sx[i]); R.push_back(dx[i]); }
		}
		for (size_t t0 = 2048; t0 + 400 < L.size(); t0 += 2048) {
			double ps = 0, ws = 0, pd = 0, wd = 0;				// baricentro della copia ritardata
			for (int k = 1; k < 400; k++) { ps += k * (double)L[t0 + k]; ws += L[t0 + k]; pd += k * (double)R[t0 + k]; wd += R[t0 + k]; }
			double rs = ps / ws, rd = pd / wd;
			if (rs < min_s) min_s = rs;
			if (rs > max_s) max_s = rs;
			if (fabs(rs + rd - 2 * centro) > peggio_somma) peggio_somma = fabs(rs + rd - 2 * centro);
			if (fabs(rs - rd) > peggio_insieme) peggio_insieme = fabs(rs - rd);
			CONTROLLA(rs >= centro - prof - 1 && rs <= centro + prof + 1, "modo %d: ritardo a sinistra %.2f fuori da %.1f +- %.1f", modo, rs, centro, prof);
		}
		// I e II: le due copie ricompaiono in momenti diversi e intanto il ritardo si muove: fino a ~1,3 campioni;
		// I+II: le due letture vanno insieme (stesso ritardo a sinistra e a destra)
		if (CHORUS_VALORI[modo].opposte)
			CONTROLLA(peggio_somma < 2.0, "modo %d: le due letture non vanno in senso opposto (scarto %.2f)", modo, peggio_somma);
		else
			CONTROLLA(peggio_insieme < 0.01, "modo %d: le due letture non vanno insieme (scarto %.2f)", modo, peggio_insieme);
		if (modo != CHORUS_I_II) CONTROLLA(max_s - min_s > 1.5 * prof, "modo %d: il ritardo si muove solo da %.1f a %.1f", modo, min_s, max_s);
	}
	// nello strumento: chorus acceso = sinistra e destra diversi
	Suono x = suono_prova(); x.chorus = CHORUS_II;
	Strumento s; strumento_inizia(s, x);
	on(s, 60);
	int16_t b[2 * VOCE_BLOCCO]; int diversi = 0;
	for (int n = 0; n < 3000; n++) { strumento_blocco(s, b); for (int i = 0; i < VOCE_BLOCCO; i++) diversi += b[2 * i] != b[2 * i + 1]; }
	CONTROLLA(diversi > 10000, "chorus II: sinistra e destra quasi uguali (%d campioni diversi)", diversi);
	printf("chorus (Juno-60 misurato): lettura frazionaria, spento, valori, guadagno, ritardi delle due letture, stereo controllati\n");
}

// livello: una voce con un dente di sega pieno e filtro aperto (picco ~0,527, vedi prova_voce) a volume 127.
// Era 0,567 finche' il filtro "aperto" si fermava a 21 kHz (nota 136): da quando arriva a 23,7 kHz (nota 138,
// 18/12/2026) la sovraelongazione del dente di sega e' minore.
static void prova_livello()
{
	Suono x = suono_prova(); x.vca_porta = 1; x.livello = 127;
	Strumento s; strumento_inizia(s, x); s.volume = 127;
	on(s, 45);
	int16_t b[2 * VOCE_BLOCCO]; int picco = 0;
	for (int n = 0; n < 3000; n++) { strumento_blocco(s, b); if (n > 1500) for (int i = 0; i < 2 * VOCE_BLOCCO; i++) if (abs(b[i]) > picco) picco = abs(b[i]); }
	double atteso = 0.527 * 32768;						// la velocity 100 non cambia il volume (velocita_volume = 0)
	CONTROLLA(fabs(picco - atteso) < 0.05 * atteso, "livello d'uscita: picco %d invece di ~%.0f", picco, atteso);
	printf("livello d'uscita: picco %d con una voce piena a volume 127\n", picco);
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

// ---------------------------------------------------------------- multitimbrico
static uint32_t caso = 12345;
static int a_caso(int n) { caso = caso * 1664525u + 1013904223u; return (int)((caso >> 8) % (uint32_t)n); }

static Suono suono_casuale(int chorus)
{
	Suono x;
	for (const Parametro& p : PARAMETRI) x.*p.campo = a_caso(p.max + 1);
	x.chorus = chorus;
	return x;
}

// Una parte sola (canale 1): stessi campioni dello strumento congelato, con note, accordi oltre 16 voci,
// pedale, bend, modulazione, volume, parametri dal "pannello", cambi di suono e silenzi lunghi (il chorus
// che non calcola a linea vuota deve dare gli stessi campioni).
static void prova_identica()
{
	int diversi = 0, campioni = 0, giri_silenzio = 0;
	for (int giro = 0; giro < 24; giro++) {
		int ch = giro % 4;									// tutti i modi del chorus
		Suono x = suono_casuale(ch);
		static Strumento n; static vecchio::Strumento v;
		strumento_inizia(n, x); vecchio::strumento_inizia(v, x);
		n.volume = v.volume = 40;
		for (int b = 0; b < 3000; b++) {
			int e = a_caso(100);
			uint8_t st = 0, d1 = 0, d2 = 0;
			if (e < 6) { st = 0x90; d1 = (uint8_t)(36 + a_caso(48)); d2 = (uint8_t)(1 + a_caso(127)); }
			else if (e < 11) { st = 0x80; d1 = (uint8_t)(36 + a_caso(48)); }
			else if (e < 12) { st = 0xB0; d1 = 64; d2 = (uint8_t)a_caso(128); }
			else if (e < 13) { st = 0xE0; d1 = (uint8_t)a_caso(128); d2 = (uint8_t)a_caso(128); }
			else if (e < 14) { st = 0xB0; d1 = 1; d2 = (uint8_t)a_caso(128); }
			else if (e < 15) {								// un parametro (non il chorus: cambiarlo cambia bus)
				const Parametro& p = PARAMETRI[a_caso(NUM_PARAMETRI)];
				if (p.campo != &Suono::chorus) { st = 0xB0; d1 = p.cc; d2 = (uint8_t)a_caso(128); }
			}
			else if (e == 15 && a_caso(10) == 0) {			// cambio di suono, stesso chorus
				x = suono_casuale(ch); strumento_cambia_suono(n, 0, x); vecchio::strumento_cambia_suono(v, x);
			}
			else if (e == 16 && a_caso(20) == 0) {			// tutto giu' e un silenzio lungo (linea del chorus vuota)
				for (auto* s : { &n }) { strumento_midi(*s, 0xB0, 64, 0); strumento_midi(*s, 0xB0, 123, 0); }
				vecchio::strumento_midi(v, 0xB0, 64, 0); vecchio::strumento_midi(v, 0xB0, 123, 0);
				giri_silenzio++;
				for (int k = 0; k < 2000; k++) {
					int16_t a[2 * VOCE_BLOCCO], c[2 * VOCE_BLOCCO];
					strumento_blocco(n, a); vecchio::strumento_blocco(v, c);
					diversi += memcmp(a, c, sizeof a) != 0; campioni += VOCE_BLOCCO;
				}
			}
			if (st) { strumento_midi(n, st, d1, d2); vecchio::strumento_midi(v, st, d1, d2); }
			int16_t a[2 * VOCE_BLOCCO], c[2 * VOCE_BLOCCO];
			strumento_blocco(n, a); vecchio::strumento_blocco(v, c);
			if (memcmp(a, c, sizeof a) && diversi < 3) printf("  giro %d blocco %d: campioni diversi (%d / %d)\n", giro, b, a[0], c[0]);
			diversi += memcmp(a, c, sizeof a) != 0; campioni += VOCE_BLOCCO;
		}
		CONTROLLA(n.note_rubate == v.note_rubate && n.saturazioni == v.saturazioni, "giro %d: rubate %u/%u, saturazioni %u/%u",
				  giro, n.note_rubate, v.note_rubate, n.saturazioni, v.saturazioni);
	}
	CONTROLLA(diversi == 0, "una parte sola: %d blocchi diversi dallo strumento congelato", diversi);
	CONTROLLA(giri_silenzio > 3, "pochi silenzi lunghi provati (%d)", giri_silenzio);
	printf("una parte sola = strumento congelato: %d campioni identici (%d silenzi lunghi)\n", campioni, giri_silenzio);
}

static void note(Strumento& s, int canale, std::initializer_list<int> nn, bool giu = true)
{
	for (int x : nn) strumento_midi(s, (uint8_t)((giu ? 0x90 : 0x80) | canale), (uint8_t)x, giu ? 100 : 0);
}

// uscita di "s" per nb blocchi (premuti i primi 'tenuti' blocchi, poi rilascio)
static std::vector<int16_t> suona(Strumento& s, int nb)
{
	std::vector<int16_t> o(2 * VOCE_BLOCCO * nb);
	for (int b = 0; b < nb; b++) strumento_blocco(s, &o[2 * VOCE_BLOCCO * b]);
	return o;
}

static void prova_parti_insieme()
{
	Suono a = suono_prova(); a.forma = ONDA_SEGA; a.chorus = CHORUS_I; a.vibrato = 50; a.lfo_velocita = 90;
	Suono b = suono_prova(); b.forma = ONDA_IMPULSO; b.ottava = 2; b.chorus = CHORUS_SPENTO; b.taglio = 60; b.risonanza = 70;
	b.lfo_filtro = 80; b.lfo_velocita = 40; b.lfo_ritardo = 50;
	// A sulla parte 1, B sulla parte 2, insieme; poi ognuno da solo (sulla parte 1)
	static Strumento ab, sa, sb;
	strumento_inizia(ab, a); strumento_cambia_suono(ab, 1, b);
	strumento_inizia(sa, a); strumento_inizia(sb, b);
	ab.volume = sa.volume = sb.volume = 60;
	note(ab, 0, { 48, 55 }); note(ab, 1, { 72, 76 });
	note(sa, 0, { 48, 55 }); note(sb, 0, { 72, 76 });
	auto oab = suona(ab, 600), oa = suona(sa, 600), ob = suona(sb, 600);
	// le voci: due per parte, ognuna con il suo suono
	int p0 = 0, p1 = 0;
	for (int i = 0; i < NUM_VOCI; i++) if (voce_attiva(ab.voci[i])) (ab.parte[i] ? p1 : p0)++;
	CONTROLLA(p0 == 2 && p1 == 2, "voci per parte %d / %d", p0, p1);
	note(ab, 1, { 72, 76 }, false); note(sb, 0, { 72, 76 }, false);	// B lascia, A tiene
	auto oab2 = suona(ab, 600), oa2 = suona(sa, 600), ob2 = suona(sb, 600);
	oab.insert(oab.end(), oab2.begin(), oab2.end()); oa.insert(oa.end(), oa2.begin(), oa2.end()); ob.insert(ob.end(), ob2.begin(), ob2.end());
	int peggiore = 0; double ea = 0, eb = 0;
	for (size_t i = 0; i < oab.size(); i++) {
		int d = abs(oab[i] - (oa[i] + ob[i]));
		if (d > peggiore) peggiore = d;
		ea += (double)oa[i] * oa[i]; eb += (double)ob[i] * ob[i];
	}
	CONTROLLA(peggiore <= 2, "due parti insieme: scarto %d dalla somma delle due suonate da sole", peggiore);
	CONTROLLA(ea > 1e9 && eb > 1e9, "due parti: suonano davvero (%g %g)", ea, eb);
	CONTROLLA(ab.saturazioni == 0, "due parti: saturazioni");
	// volume della parte: a 0 la parte 2 non si sente, l'uscita e' quella di A da sola
	static Strumento m, sa3;
	strumento_inizia(m, a); strumento_cambia_suono(m, 1, b); strumento_inizia(sa3, a);
	m.volume = sa3.volume = 60;
	strumento_midi(m, 0xB1, CC_VOLUME_PARTE, 0);
	note(m, 0, { 48, 55 }); note(m, 1, { 72, 76 }); note(sa3, 0, { 48, 55 });
	auto om = suona(m, 300), os3 = suona(sa3, 300);
	CONTROLLA(om == os3, "volume della parte 2 a 0: si sente ancora");
	strumento_midi(m, 0xB1, CC_VOLUME_PARTE, 50);
	blocchi(m, 1);
	for (int i = 0; i < NUM_VOCI; i++)
		if (voce_attiva(m.voci[i]))
			CONTROLLA(m.voci[i].guadagno == (m.parte[i] ? 8192 : 32768), "volume 50 della parte %d: guadagno %d", m.parte[i] + 1, m.voci[i].guadagno);
	CONTROLLA(m.parti[1].volume == 50 && m.parti[0].volume == VOLUME_PARTE_UNO, "CC 11 sulla parte sbagliata");
	CONTROLLA(volume_parte_guadagno(127) > 52000 && volume_parte_guadagno(0) == 0, "legge del volume della parte");
	printf("parti insieme: scarto massimo %d dalla somma delle parti da sole, volume per parte controllati\n", peggiore);
}

static void prova_parti_regole()
{
	Suono a = suono_prova(), b = suono_prova(); b.rilascio = 110; b.attacco = 70; b.lfo_ritardo = 60; b.vibrato = 30;
	a.lfo_ritardo = 60; a.vibrato = 30;
	Voce rif_b; voce_imposta(rif_b, b);
	// all'inizio tutte le parti hanno il suono dato
	{
		static Strumento s; strumento_inizia(s, b);
		bool uguali = true;
		for (int pa = 0; pa < NUM_PARTI; pa++)
			for (const Parametro& q : PARAMETRI) if (s.parti[pa].suono.*q.campo != b.*q.campo) uguali = false;
		CONTROLLA(uguali, "strumento_inizia: non tutte le parti hanno il suono dato");
		note(s, 7, { 60 });
		int w = voce_di(s, 60);
		CONTROLLA(w >= 0 && s.parte[w] == 7 && s.voci[w].env.k_rilascio == rif_b.env.k_rilascio, "parte 8: voce senza il suono dato");
	}
	// stessa nota su due parti = due voci; il rilascio di una non tocca l'altra
	{
		static Strumento s; strumento_inizia(s, a); strumento_cambia_suono(s, 1, b);
		note(s, 0, { 60 }); note(s, 1, { 60 });
		int n = 0, i0 = -1, i1 = -1;
		for (int i = 0; i < NUM_VOCI; i++) if (voce_attiva(s.voci[i])) { n++; (s.parte[i] ? i1 : i0) = i; }
		CONTROLLA(n == 2 && i0 >= 0 && i1 >= 0, "stessa nota su due parti: %d voci", n);
		if (i1 >= 0) CONTROLLA(s.voci[i1].env.k_rilascio == rif_b.env.k_rilascio && s.voci[i1].env.k_attacco == rif_b.env.k_attacco,
							   "la voce della parte 2 non ha il suono della parte 2");
		note(s, 1, { 60 }, false);
		CONTROLLA(i0 >= 0 && s.premuta[i0] && i1 >= 0 && !s.premuta[i1], "rilascio sul canale 2: tocca la parte 1");
		// pedale della parte 1: tiene solo le sue note
		strumento_midi(s, 0xB0, 64, 127);
		note(s, 1, { 64 }); note(s, 1, { 64 }, false); note(s, 0, { 60 }, false);
		int i64 = -1; for (int i = 0; i < NUM_VOCI; i++) if (voce_attiva(s.voci[i]) && s.voci[i].nota == 64) i64 = i;
		CONTROLLA(i0 >= 0 && s.tenuta[i0], "pedale della parte 1: nota non tenuta");
		CONTROLLA(i64 >= 0 && !s.tenuta[i64] && !s.premuta[i64], "pedale della parte 1: tiene anche la parte 2");
		// pedale giu' anche sulla parte 2, con una sua nota tenuta: alzare quello della parte 1 non la lascia
		strumento_midi(s, 0xB1, 64, 127);
		note(s, 1, { 67 }); note(s, 1, { 67 }, false);
		int i67 = -1; for (int i = 0; i < NUM_VOCI; i++) if (voce_attiva(s.voci[i]) && s.voci[i].nota == 67) i67 = i;
		strumento_midi(s, 0xB0, 64, 0);
		CONTROLLA(i0 >= 0 && !s.tenuta[i0], "pedale alzato: nota ancora tenuta");
		CONTROLLA(i67 >= 0 && s.tenuta[i67], "pedale della parte 1 alzato: ha lasciato la nota della parte 2");
		strumento_midi(s, 0xB1, 64, 0);
		CONTROLLA(i67 >= 0 && !s.tenuta[i67], "pedale della parte 2 alzato: nota ancora tenuta");
		// bend e "tutto spento" della parte 2 non toccano la parte 1
		note(s, 0, { 50 }); note(s, 1, { 70 });
		strumento_midi(s, 0xE1, 0x7F, 0x7F);
		blocchi(s, 1);
		for (int i = 0; i < NUM_VOCI; i++)
			if (voce_attiva(s.voci[i]) && s.premuta[i]) CONTROLLA(s.voci[i].scarto == (s.parte[i] ? 511 : 0), "bend della parte 2 sulla voce della parte %d", s.parte[i] + 1);
		strumento_midi(s, 0xB1, 123, 0);
		int giu0 = 0, giu1 = 0;
		for (int i = 0; i < NUM_VOCI; i++) if (s.premuta[i]) (s.parte[i] ? giu1 : giu0)++;
		CONTROLLA(giu0 == 1 && giu1 == 0, "tutto spento sulla parte 2: giu' %d / %d", giu0, giu1);
	}
	// LFO per parte: la nota della parte 2 non fa ripartire il ritardo della parte 1
	{
		static Strumento s; strumento_inizia(s, a); strumento_cambia_suono(s, 1, b);
		note(s, 0, { 48 });
		blocchi(s, 30000);
		CONTROLLA(s.parti[0].lfo.stato == LFO_PIENO, "LFO della parte 1 non pieno (%d)", s.parti[0].lfo.stato);
		note(s, 1, { 72 });
		CONTROLLA(s.parti[0].lfo.stato == LFO_PIENO, "nota della parte 2: e' ripartito l'LFO della parte 1");
		CONTROLLA(s.parti[1].lfo.stato == LFO_MUTO, "nota della parte 2: il suo LFO non riparte (%d)", s.parti[1].lfo.stato);
	}
	// oltre 16 voci si ruba la piu' vecchia di qualunque parte; la voce rubata prende il suono della parte nuova
	{
		static Strumento s; strumento_inizia(s, a); strumento_cambia_suono(s, 1, b);
		for (int k = 0; k < NUM_VOCI; k++) note(s, 0, { 40 + k });
		int vecchia = voce_di(s, 40);
		note(s, 1, { 90 });
		CONTROLLA(s.note_rubate == 1, "note rubate %u invece di 1", s.note_rubate);
		int w = voce_di(s, 90);
		CONTROLLA(w >= 0 && w == vecchia && s.parte[w] == 1, "rubata la voce %d (parte %d) invece della piu' vecchia %d", w, w >= 0 ? s.parte[w] : -1, vecchia);
		if (w >= 0) CONTROLLA(s.voci[w].env.k_rilascio == rif_b.env.k_rilascio, "la voce rubata non ha il suono della parte 2");
		note(s, 0, { 40 }, false);
		CONTROLLA(w >= 0 && s.premuta[w], "il rilascio della nota rubata (parte 1) ha spento la nota della parte 2");
		// cambio di suono della parte 1: non tocca la voce della parte 2
		Suono c = a; c.rilascio = 5;
		strumento_cambia_suono(s, 0, c);
		if (w >= 0) CONTROLLA(s.voci[w].env.k_rilascio == rif_b.env.k_rilascio, "cambio di suono della parte 1 sulla voce della parte 2");
		// parametro sul canale 2: solo il suono della parte 2
		strumento_midi(s, 0xB1, PARAMETRI[parametro_per_cc(PARAMETRI[0].cc)].cc, 127);
		CONTROLLA(s.parti[1].suono.*PARAMETRI[0].campo == PARAMETRI[0].max && s.parti[0].suono.*PARAMETRI[0].campo == c.*PARAMETRI[0].campo,
				  "parametro sul canale 2 finito sulla parte sbagliata");
		// i canali 9-16 ripetono le parti 1-8
		strumento_midi(s, 0xB9, CC_VOLUME_PARTE, 33);
		CONTROLLA(s.parti[1].volume == 33, "canale 10 -> parte 2");
	}
	printf("parti: stessa nota, rilascio, pedale, bend, tutto spento, LFO, note rubate, cambio di suono per parte controllati\n");
}

int main()
{
	prova_assegnazione();
	prova_rotazione_e_ripetizione();
	prova_pedale_e_bend();
	prova_saturazione();
	prova_lfo_uscita();
	prova_unisono();
	prova_glide_e_velocita();
	prova_chorus();
	prova_livello();
	prova_coda();
	prova_identica();
	prova_parti_insieme();
	prova_parti_regole();
	if (errori) { printf("FALLITA: %d errori\n", errori); return 1; }
	printf("TUTTO BENE\n");
	return 0;
}
