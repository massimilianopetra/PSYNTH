// pannello.cpp - vedi pannello.h

#include "pannello.h"
#include "grafica.h"

static const char* TITOLI[NUM_PAGINE] = { "SUONI", "OSCILLATORE", "FILTRI", "INV. FILTRO", "INV. VOLUME", "LFO", "MODO" };

void pannello_inizia(Pannello& p, FunzioneMidi manda, void* chi)
{
	p = Pannello();
	p.manda = manda;
	p.chi = chi;
	p.numero_suono = SUONO_INIZIALE;
	p.suono = suono_fabbrica(SUONO_INIZIALE).s;
	display_pulisci(p.display);
}

int pannello_casella(const Pannello& p, int e)
{
	if (e < 0 || e >= NUM_ENCODER) return CASELLA_VUOTA;
	if (p.pagina == PAGINA_SUONI) return CASELLA_SUONO;			// ogni encoder scorre l'elenco
	if (p.pagina == PAGINA_MODO && e == CASELLA_DEL_VOLUME) return CASELLA_VOLUME;
	for (int i = 0; i < NUM_PARAMETRI; i++)
		if (PARAMETRI[i].pagina == p.pagina && PARAMETRI[i].casella == e) return i;
	return CASELLA_VUOTA;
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

void pannello_vai_pagina(Pannello& p, int pagina)
{
	if (pagina < 0 || pagina >= NUM_PAGINE) return;
	p.pagina = pagina;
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

// colori delle pagine: chiaro (linee, testo, barre) e scuro (riempimenti, casella evidenziata)
static const uint8_t COLORE_PAGINA[NUM_PAGINE][2] = {
	{ C_VIOLA, C_VIOLA_SCURO }, { C_ARANCIO, C_ARANCIO_SCURO }, { C_AZZURRO, C_AZZURRO_SCURO }, { C_AZZURRO, C_AZZURRO_SCURO },
	{ C_VERDE, C_VERDE_SCURO }, { C_GIALLO, C_GIALLO_SCURO }, { C_ROSSO, C_ROSSO_SCURO } };

// Disposizione (320 x 240): titolo (righe 0-21), riquadro della curva (24-133), 2 x 4 caselle da 80 x 52
// (136-239) nella stessa posizione degli encoder.
constexpr int CASELLE_Y = 136, CASELLA_L = 80, CASELLA_A = 52;
static const Riquadro RIQUADRO_CURVA = { 4, 24, 312, 110 };

// una casella: nome in alto, valore grande, barra in fondo; colorata se appena toccata
static void casella(Pannello& p, int e, bool evidenziata)
{
	int x = (e % 4) * CASELLA_L, y = CASELLE_Y + (e / 4) * CASELLA_A;
	int c = pannello_casella(p, e);
	const uint8_t chiaro = COLORE_PAGINA[p.pagina][0], scuro = COLORE_PAGINA[p.pagina][1];
	display_rettangolo(p.display, x + 2, y + 2, CASELLA_L - 4, CASELLA_A - 4, evidenziata ? scuro : C_CASELLA);
	if (evidenziata) display_cornice(p.display, x + 2, y + 2, CASELLA_L - 4, CASELLA_A - 4, chiaro);
	if (c == CASELLA_VUOTA) return;
	const char* nome;
	char valore[8];
	int v, max;
	if (c == CASELLA_SUONO) { nome = "SUONO"; v = p.numero_suono; max = NUM_SUONI - 1; numero_testo(v + 1, valore); }
	else if (c == CASELLA_VOLUME) { nome = "VOLUM"; v = p.volume; max = 127; numero_testo(v, valore); }
	else { nome = PARAMETRI[c].corto; v = p.suono.*PARAMETRI[c].campo; max = PARAMETRI[c].max; parametro_testo(PARAMETRI[c], v, valore); }
	display_testo(p.display, x + 7, y + 7, nome, evidenziata ? chiaro : C_SPENTO);
	display_testo(p.display, x + 7, y + 18, valore, C_TESTO, 2);
	const int BL = CASELLA_L - 14;
	int pieno = max ? v * BL / max : 0;
	display_rettangolo(p.display, x + 7, y + 38, BL, 5, C_GRIGLIA);
	display_rettangolo(p.display, x + 7, y + 38, pieno, 5, chiaro);
}

// pagina SUONI: gli 8 suoni in 2 colonne da 4 (1-4 a sinistra, 5-8 a destra), quello in uso colorato
constexpr int ELENCO_Y = 26, ELENCO_L = 156, ELENCO_A = 53;
static void elenco_suoni(Pannello& p)
{
	Display& d = p.display;
	for (int n = 0; n < NUM_SUONI; n++) {
		int x = 4 + (n / 4) * (ELENCO_L + 4), y = ELENCO_Y + (n % 4) * ELENCO_A;
		bool scelto = n == p.numero_suono;
		display_rettangolo(d, x, y, ELENCO_L, ELENCO_A - 3, scelto ? C_VIOLA_SCURO : C_CASELLA);
		if (scelto) display_cornice(d, x, y, ELENCO_L, ELENCO_A - 3, C_VIOLA);
		char num[4]; numero_testo(n + 1, num);
		display_testo(d, x + 8, y + 18, num, scelto ? C_VIOLA : C_SPENTO, 2);
		display_testo(d, x + 36, y + 18, suono_fabbrica(n).nome, scelto ? C_BIANCO : C_TESTO, 2);
	}
}

void pannello_disegna(Pannello& p, uint32_t ms)
{
	Display& d = p.display;
	const uint8_t chiaro = COLORE_PAGINA[p.pagina][0], scuro = COLORE_PAGINA[p.pagina][1];
	display_pulisci(d, C_FONDO);
	// titolo: numero della pagina su fondo colorato, nome della pagina, nome del suono a destra
	display_rettangolo(d, 0, 0, DISPLAY_L, 22, C_CASELLA);
	display_rettangolo(d, 0, 20, DISPLAY_L, 2, chiaro);
	display_rettangolo(d, 0, 0, 22, 20, chiaro);
	char n[2] = { (char)('1' + p.pagina), 0 };
	display_testo(d, 6, 3, n, C_NERO, 2);
	display_testo(d, 30, 3, TITOLI[p.pagina], C_TESTO, 2);
	const char* nome = suono_fabbrica(p.numero_suono).nome;
	display_testo(d, DISPLAY_L - 6 - display_larghezza_testo(nome, 2), 3, nome, C_GIALLO, 2);
	if (p.pagina == PAGINA_SUONI) { elenco_suoni(p); d.versione++; return; }
	// la curva della pagina
	display_rettangolo(d, RIQUADRO_CURVA.x, RIQUADRO_CURVA.y, RIQUADRO_CURVA.l, RIQUADRO_CURVA.a, C_NERO);
	display_cornice(d, RIQUADRO_CURVA.x, RIQUADRO_CURVA.y, RIQUADRO_CURVA.l, RIQUADRO_CURVA.a, C_BORDO);
	const Suono& s = p.suono;
	switch (p.pagina) {
	case 1: grafica_oscillatore(d, RIQUADRO_CURVA, s, chiaro, scuro); break;
	case 2: grafica_filtro(d, RIQUADRO_CURVA, s, chiaro, scuro); break;
	case 3: grafica_adsr(d, RIQUADRO_CURVA, s.f_attacco, s.f_decadimento, s.f_sostegno, s.f_rilascio, false, chiaro, scuro); break;
	case 4: grafica_adsr(d, RIQUADRO_CURVA, s.attacco, s.decadimento, s.sostegno, s.rilascio, s.vca_porta, chiaro, scuro); break;
	case 5: grafica_lfo(d, RIQUADRO_CURVA, s, chiaro, scuro); break;
	default: grafica_modo(d, RIQUADRO_CURVA, s, chiaro, scuro); break;
	}
	bool recente = p.toccato >= 0 && ms - p.ms_toccato < 2000;
	for (int e = 0; e < NUM_ENCODER; e++) casella(p, e, recente && e == p.toccato);
	d.versione++;
}
