// prova_strumento.cpp - prove dello strumento a 16 voci: assegnazione delle voci, note rubate, pedale,
// pitch bend, "tutto spento", unisono, glide dall'ultima nota, velocity, chorus stereo, livello e saturazione
// della miscela, coda dei messaggi.
//   prova_strumento     -> uscita 0 = bene (con le copie mutate di prova_strumento.sh deve fallire)

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <vector>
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

// l'LFO (uno per tutto lo strumento) esce in 0,1 s quando tutti i tasti sono rilasciati, resta fermo con il
// pedale abbassato, e riparte (attesa da capo) alla nota dopo
static void prova_lfo_uscita()
{
	Suono x = suono_prova(); x.vibrato = 60; x.lfo_ritardo = 0;
	Strumento s; strumento_inizia(s, x);
	on(s, 60); on(s, 64); blocchi(s, 100);
	CONTROLLA(s.lfo.stato == LFO_PIENO, "LFO non pieno con i tasti giu' (%d)", s.lfo.stato);
	off(s, 60); blocchi(s, 600);
	CONTROLLA(s.lfo.stato == LFO_PIENO, "LFO uscito con un tasto ancora giu' (%d)", s.lfo.stato);
	strumento_midi(s, 0xB0, 64, 127); off(s, 64); blocchi(s, 600);
	CONTROLLA(s.lfo.stato == LFO_PIENO, "LFO uscito con il pedale giu' (%d)", s.lfo.stato);
	strumento_midi(s, 0xB0, 64, 0); blocchi(s, 290);
	CONTROLLA(s.lfo.stato == LFO_USCITA && s.lfo.ampiezza > 0, "LFO: dopo 97 ms deve stare ancora uscendo (%d)", s.lfo.stato);
	blocchi(s, 20);
	CONTROLLA(s.lfo.stato == LFO_FERMO && s.lfo.ampiezza == 0, "LFO: non uscito in 0,1 s (%d)", s.lfo.stato);
	on(s, 67); blocchi(s, 1);
	CONTROLLA(s.lfo.stato != LFO_FERMO && s.lfo.stato != LFO_USCITA, "LFO: non ripartito alla nota dopo (%d)", s.lfo.stato);
	printf("LFO: esce in 0,1 s a tasti e pedale rilasciati, riparte alla nota dopo\n");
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
	for (int modo = CHORUS_I; modo <= CHORUS_I_II; modo++) {
		// segnale fisso: uscita = 2 x 23/32 del segnale
		static Chorus d;
		for (int i = 0; i < VOCE_BLOCCO; i++) in[i] = 1 << 20;
		for (int b = 0; b < 100; b++) chorus_blocco(d, modo, in, sx, dx, VOCE_BLOCCO);
		CONTROLLA(sx[0] == (2 << 20) * 23 / 32 && dx[0] == sx[0], "modo %d: guadagno %d", modo, sx[0]);
		// un impulso ogni 2048 campioni: dove ricompare a sinistra e a destra = ritardo delle due letture
		const ModoChorusValori& m = CHORUS_VALORI[modo];
		double centro = m.centro / 65536.0, prof = m.profondita / 65536.0;
		static Chorus e;
		double min_s = 1e9, max_s = -1e9, peggio_somma = 0;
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
			CONTROLLA(rs >= centro - prof - 1 && rs <= centro + prof + 1, "modo %d: ritardo a sinistra %.2f fuori da %.1f +- %.1f", modo, rs, centro, prof);
		}
		// le due copie ricompaiono in momenti diversi e intanto il ritardo si muove: fino a ~1,3 campioni (modo II)
		CONTROLLA(peggio_somma < 2.0, "modo %d: le due letture non vanno in senso opposto (scarto %.2f)", modo, peggio_somma);
		if (modo != CHORUS_I_II) CONTROLLA(max_s - min_s > 1.5 * prof, "modo %d: il ritardo si muove solo da %.1f a %.1f", modo, min_s, max_s);
	}
	// nello strumento: chorus acceso = sinistra e destra diversi
	Suono x = suono_prova(); x.chorus = CHORUS_II;
	Strumento s; strumento_inizia(s, x);
	on(s, 60);
	int16_t b[2 * VOCE_BLOCCO]; int diversi = 0;
	for (int n = 0; n < 3000; n++) { strumento_blocco(s, b); for (int i = 0; i < VOCE_BLOCCO; i++) diversi += b[2 * i] != b[2 * i + 1]; }
	CONTROLLA(diversi > 10000, "chorus II: sinistra e destra quasi uguali (%d campioni diversi)", diversi);
	printf("chorus: lettura frazionaria, spento, guadagno, ritardi delle due letture, stereo controllati\n");
}

// livello: una voce con un dente di sega pieno e filtro aperto (picco ~0,567, vedi prova_voce) a volume 127
static void prova_livello()
{
	Suono x = suono_prova(); x.vca_porta = 1; x.livello = 127;
	Strumento s; strumento_inizia(s, x); s.volume = 127;
	on(s, 45);
	int16_t b[2 * VOCE_BLOCCO]; int picco = 0;
	for (int n = 0; n < 3000; n++) { strumento_blocco(s, b); if (n > 1500) for (int i = 0; i < 2 * VOCE_BLOCCO; i++) if (abs(b[i]) > picco) picco = abs(b[i]); }
	double atteso = 0.567 * 32768;						// la velocity 100 non cambia il volume (velocita_volume = 0)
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
	if (errori) { printf("FALLITA: %d errori\n", errori); return 1; }
	printf("TUTTO BENE\n");
	return 0;
}
