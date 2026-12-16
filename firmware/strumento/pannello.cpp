// pannello.cpp - vedi pannello.h

#include "pannello.h"

static const char* TITOLI[NUM_PAGINE] = { "OSCILLATORE", "FILTRI", "INVILUPPO" };

void pannello_inizia(Pannello& p, FunzioneMidi manda, void* chi)
{
	p = Pannello();
	p.manda = manda;
	p.chi = chi;
	p.suono = suono_fabbrica(0).s;
	display_pulisci(p.display);
}

int pannello_casella(const Pannello& p, int e)
{
	if (e < 0 || e >= NUM_ENCODER) return CASELLA_VUOTA;
	int i = p.pagina * NUM_ENCODER + e;
	if (p.pagina == 2 && e == 6) return CASELLA_SUONO;
	if (p.pagina == 2 && e == 7) return CASELLA_VOLUME;
	return i < NUM_PARAMETRI ? i : CASELLA_VUOTA;
}

static void manda(Pannello& p, uint8_t st, uint8_t d1, uint8_t d2)
{
	if (p.manda) p.manda(p.chi, st, d1, d2);
}

void pannello_encoder(Pannello& p, int e, int passi, uint32_t ms)
{
	int c = pannello_casella(p, e);
	if (c == CASELLA_VUOTA || passi == 0) return;
	p.toccato = e;
	p.ms_toccato = ms;
	if (c == CASELLA_SUONO) {
		int n = p.numero_suono + passi;
		n = n < 0 ? 0 : n >= NUM_SUONI ? NUM_SUONI - 1 : n;
		if (n == p.numero_suono) return;
		p.numero_suono = n;
		p.suono = suono_fabbrica(n).s;
		manda(p, 0xC0, (uint8_t)n, 0);
		return;
	}
	if (c == CASELLA_VOLUME) {
		int v = p.volume + passi;
		v = v < 0 ? 0 : v > 127 ? 127 : v;
		if (v == p.volume) return;
		p.volume = v;
		manda(p, 0xB0, CC_VOLUME, (uint8_t)v);
		return;
	}
	const Parametro& par = PARAMETRI[c];
	int v = p.suono.*par.campo + passi;
	v = v < 0 ? 0 : v > par.max ? par.max : v;
	if (v == p.suono.*par.campo) return;
	p.suono.*par.campo = v;
	manda(p, 0xB0, par.cc, parametro_a_cc(par, v));
}

void pannello_pulsante(Pannello& p, int e, uint32_t ms)
{
	(void)ms;
	if (e == 7) p.pagina = (p.pagina + 1) % NUM_PAGINE;
	else if (e == 0) p.pagina = (p.pagina + NUM_PAGINE - 1) % NUM_PAGINE;
	p.toccato = -1;
}

void pannello_osserva(Pannello& p, uint8_t stato, uint8_t d1, uint8_t d2)
{
	if ((stato & 0xF0) == 0xC0) {
		p.numero_suono = d1 % NUM_SUONI;
		p.suono = suono_fabbrica(p.numero_suono).s;
	} else if ((stato & 0xF0) == 0xB0) {
		if (d1 == CC_VOLUME) p.volume = d2 & 127;
		int i = parametro_per_cc(d1);
		if (i >= 0) p.suono.*PARAMETRI[i].campo = parametro_da_cc(PARAMETRI[i], d2 & 127);
	}
}

// una casella: nome in alto, valore sotto, barra in fondo; invertita se appena toccata
static void casella(Pannello& p, int e, bool evidenziata)
{
	const int L = 32, A = 26;
	int x = (e % 4) * L, y = 10 + (e / 4) * (A + 1);	// righe 10-35 e 37-62
	int c = pannello_casella(p, e);
	if (c == CASELLA_VUOTA) return;
	const char* nome;
	char valore[8];
	int v, max;
	if (c == CASELLA_SUONO) { nome = "SUONO"; v = p.numero_suono; max = NUM_SUONI - 1; numero_testo(v + 1, valore); }
	else if (c == CASELLA_VOLUME) { nome = "VOLUM"; v = p.volume; max = 127; numero_testo(v, valore); }
	else { nome = PARAMETRI[c].corto; v = p.suono.*PARAMETRI[c].campo; max = PARAMETRI[c].max; parametro_testo(PARAMETRI[c], v, valore); }
	if (evidenziata) display_rettangolo(p.display, x, y, L - 1, A, true);
	bool t = !evidenziata;
	display_testo(p.display, x + 1, y + 1, nome, t);
	display_testo(p.display, x + 1, y + 10, valore, t);
	int pieno = max ? v * 29 / max : 0;
	display_cornice(p.display, x + 1, y + 19, 30, 5, t);
	display_rettangolo(p.display, x + 1, y + 19, pieno + 1, 5, t);
}

void pannello_disegna(Pannello& p, uint32_t ms)
{
	Display& d = p.display;
	display_pulisci(d);
	// titolo invertito: numero e nome della pagina a sinistra, suono a destra
	display_rettangolo(d, 0, 0, DISPLAY_L, 9, true);
	char tit[24] = { (char)('1' + p.pagina), ' ', 0 };
	strcat(tit, TITOLI[p.pagina]);
	display_testo(d, 1, 1, tit, false);
	const char* nome = suono_fabbrica(p.numero_suono).nome;
	display_testo(d, DISPLAY_L - 1 - display_larghezza_testo(nome), 1, nome, false);
	bool recente = p.toccato >= 0 && ms - p.ms_toccato < 2000;
	for (int e = 0; e < NUM_ENCODER; e++) casella(p, e, recente && e == p.toccato);
	d.versione++;
}
