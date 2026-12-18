// pannello.cpp - vedi pannello.h

#include "pannello.h"
#include "grafica.h"

const char* const TITOLI_PAGINE[NUM_PAGINE] = { "PLAY", "OSCILLATOR", "FILTERS", "FILTER ENV", "AMP ENV", "LFO", "MODE", "SAVE", "SEQUENCER" };

// colori delle pagine: chiaro (linee, testo, barre) e scuro (riempimenti, casella evidenziata)
const uint8_t COLORE_PAGINA[NUM_PAGINE][2] = {
	{ C_VIOLA, C_VIOLA_SCURO }, { C_ARANCIO, C_ARANCIO_SCURO }, { C_AZZURRO, C_AZZURRO_SCURO }, { C_AZZURRO, C_AZZURRO_SCURO },
	{ C_VERDE, C_VERDE_SCURO }, { C_GIALLO, C_GIALLO_SCURO }, { C_ROSSO, C_ROSSO_SCURO }, { C_ROSA, C_ROSA_SCURO },
	{ C_VERDE, C_VERDE_SCURO } };

static int indice_di(int Suono::* campo)
{
	for (int i = 0; i < NUM_PARAMETRI; i++) if (PARAMETRI[i].campo == campo) return i;
	return CASELLA_VUOTA;
}

void pannello_inizia(Pannello& p, Memorie* memorie, FunzioneMidi manda, void* chi)
{
	p = Pannello();
	p.memorie = memorie;
	p.manda = manda;
	p.chi = chi;
	p.numero_suono = SUONO_INIZIALE;
	p.suono = memorie->m[SUONO_INIZIALE].s;
	display_pulisci(p.display);
}

bool pannello_modificato(const Pannello& p)
{
	const Suono& m = p.memorie->m[p.numero_suono].s;
	for (const Parametro& par : PARAMETRI) if (p.suono.*par.campo != m.*par.campo) return true;
	return false;
}

int pannello_casella(const Pannello& p, int e)
{
	if (e < 0 || e >= NUM_ENCODER) return CASELLA_VUOTA;
	switch (p.pagina) {
	case PAG_PLAY: {
		static int Suono::* const rapidi[5] = { &Suono::taglio, &Suono::risonanza, &Suono::attacco, &Suono::rilascio, &Suono::chorus };
		if (e == 0) return CASELLA_BANCO;
		if (e == 1) return CASELLA_SUONO;
		if (e == 7) return CASELLA_VOLUME;
		return indice_di(rapidi[e - 2]);
	}
	case PAG_SEQ: {
		static const int seq[8] = { CASELLA_PATTERN, CASELLA_BPM, CASELLA_PASSI, CASELLA_REC, CASELLA_BANCO, CASELLA_SUONO, CASELLA_PAUSA, CASELLA_VOLUME };
		return seq[e];
	}
	case PAG_SALVA: {
		static const int salva[4] = { CASELLA_DEST_BANCO, CASELLA_DEST_SUONO, CASELLA_POSIZIONE, CASELLA_LETTERA };
		return e < 4 ? salva[e] : CASELLA_VUOTA;
	}
	default:
		if (p.pagina == PAG_MODO && e == CASELLA_DEL_VOLUME) return CASELLA_VOLUME;
		for (int i = 0; i < NUM_PARAMETRI; i++)
			if (PARAMETRI[i].pagina == p.pagina && PARAMETRI[i].casella == e) return i;
		return CASELLA_VUOTA;
	}
}

const char* pannello_nome_casella(const Pannello& p, int e)
{
	int c = pannello_casella(p, e);
	switch (c) {
	case CASELLA_VUOTA: return "";
	case CASELLA_SUONO: case CASELLA_DEST_SUONO: return "PATCH";
	case CASELLA_BANCO: case CASELLA_DEST_BANCO: return "BANK";
	case CASELLA_VOLUME: return "VOL";
	case CASELLA_POSIZIONE: return "POS";
	case CASELLA_LETTERA: return "CHAR";
	case CASELLA_PATTERN: return "PATT";
	case CASELLA_BPM: return "BPM";
	case CASELLA_PASSI: return "STEPS";
	case CASELLA_REC: return "REC";
	case CASELLA_PAUSA: return "REST";
	default: return PARAMETRI[c].corto;
	}
}

static void manda(Pannello& p, uint8_t st, uint8_t d1, uint8_t d2)
{
	if (p.manda) p.manda(p.chi, st, d1, d2);
}

static int limita(int v, int da, int a) { return v < da ? da : v > a ? a : v; }

// carica una memoria nel pannello e nello strumento
static void carica(Pannello& p, int n)
{
	p.numero_suono = n;
	p.suono = p.memorie->m[n].s;
	manda(p, 0xC0, (uint8_t)n, 0);
}

static void imposta_e_manda(Pannello& p, int Suono::* campo, int v)
{
	for (const Parametro& par : PARAMETRI)
		if (par.campo == campo) {
			if (p.suono.*campo == v) return;
			p.suono.*campo = v;
			manda(p, 0xB0, par.cc, parametro_a_cc(par, v));
			return;
		}
}

// ENV LINK: le coppie (volume, filtro) dei due inviluppi
static int Suono::* const INV_VOLUME[4] = { &Suono::attacco, &Suono::decadimento, &Suono::sostegno, &Suono::rilascio };
static int Suono::* const INV_FILTRO[4] = { &Suono::f_attacco, &Suono::f_decadimento, &Suono::f_sostegno, &Suono::f_rilascio };

static void cambia_parametro(Pannello& p, int i, int v)
{
	const Parametro& par = PARAMETRI[i];
	v = limita(v, 0, par.max);
	if (v == p.suono.*par.campo) return;
	imposta_e_manda(p, par.campo, v);
	// con ENV LINK acceso i due inviluppi restano uguali: si muovono insieme, da tutte e due le pagine;
	// accendendolo, quello del filtro prende i valori di quello del volume (l'ADSR del Juno)
	for (int k = 0; k < 4; k++) {
		if (p.suono.inviluppo_unico && par.campo == INV_VOLUME[k]) imposta_e_manda(p, INV_FILTRO[k], v);
		if (p.suono.inviluppo_unico && par.campo == INV_FILTRO[k]) imposta_e_manda(p, INV_VOLUME[k], v);
		if (par.campo == &Suono::inviluppo_unico && v) imposta_e_manda(p, INV_FILTRO[k], p.suono.*INV_VOLUME[k]);
	}
}

void pannello_encoder(Pannello& p, int e, int passi, uint32_t ms)
{
	int c = pannello_casella(p, e);
	if (c == CASELLA_VUOTA || passi == 0) return;
	p.toccato = e;
	p.ms_toccato = ms;
	const int banco = p.numero_suono / SUONI_PER_BANCO, nel_banco = p.numero_suono % SUONI_PER_BANCO;
	switch (c) {
	case CASELLA_BANCO: {
		int n = limita(banco + passi, 0, NUM_BANCHI - 1) * SUONI_PER_BANCO + nel_banco;
		if (n != p.numero_suono) carica(p, n);
		return;
	}
	case CASELLA_SUONO: {
		int n = limita(p.numero_suono + passi, 0, NUM_SUONI - 1);
		if (n != p.numero_suono) carica(p, n);
		return;
	}
	case CASELLA_VOLUME: {
		int v = limita(p.volume + passi, 0, 127);
		if (v == p.volume) return;
		p.volume = v;
		manda(p, 0xB0, CC_VOLUME, (uint8_t)v);
		return;
	}
	case CASELLA_PATTERN:
		if (p.seq) manda(p, 0xF4, SC_SCEGLI, (uint8_t)limita(p.seq->scelto + passi, 0, SEQ_PATTERN - 1));
		return;
	case CASELLA_BPM:
		if (p.seq) manda(p, 0xF4, SC_BPM, (uint8_t)limita(p.seq->pattern[p.seq->scelto].bpm + passi, SEQ_BPM_MIN, SEQ_BPM_MAX));
		return;
	case CASELLA_PASSI:
		if (p.seq) manda(p, 0xF4, SC_LUNGHEZZA, (uint8_t)limita(p.seq->pattern[p.seq->scelto].lunghezza + passi, 1, SEQ_PASSI));
		return;
	case CASELLA_REC:
		p.modo_rec = limita(p.modo_rec + passi, REC_TEMPO_REALE, REC_A_PASSI);
		return;
	case CASELLA_PAUSA:
		return;
	case CASELLA_DEST_BANCO:
		p.destinazione = limita(p.destinazione / SUONI_PER_BANCO + passi, 0, NUM_BANCHI - 1) * SUONI_PER_BANCO
					   + p.destinazione % SUONI_PER_BANCO;
		return;
	case CASELLA_DEST_SUONO:
		p.destinazione = limita(p.destinazione + passi, 0, NUM_SUONI - 1);
		return;
	case CASELLA_POSIZIONE:
		p.cursore = limita(p.cursore + passi, 0, LUNGO_NOME - 1);
		return;
	case CASELLA_LETTERA: {		// la ruota delle lettere gira in tondo
		int k = (carattere_indice(p.nome[p.cursore]) + passi) % NUM_CARATTERI_NOME;
		p.nome[p.cursore] = CARATTERI_NOME[k < 0 ? k + NUM_CARATTERI_NOME : k];
		return;
	}
	default:
		cambia_parametro(p, c, p.suono.*PARAMETRI[c].campo + passi);
	}
}

void pannello_pulsante(Pannello& p, int e, uint32_t ms)
{
	int c = pannello_casella(p, e);
	if (c == CASELLA_PAUSA) { p.toccato = e; p.ms_toccato = ms; manda(p, 0xF4, SC_PAUSA, 0); return; }
	if (c < 0) return;
	p.toccato = e;
	p.ms_toccato = ms;
	cambia_parametro(p, c, p.memorie->m[p.numero_suono].s.*PARAMETRI[c].campo);
}

static void salva(Pannello& p, uint32_t ms)
{
	Memoria& m = p.memorie->m[p.destinazione];
	int fine = LUNGO_NOME;
	while (fine > 0 && p.nome[fine - 1] == ' ') fine--;		// niente spazi in fondo
	char nome[LUNGO_NOME + 1];
	memcpy(nome, p.nome, fine);
	nome[fine] = 0;
	if (!fine) strcpy(nome, "NO NAME");
	m.s = p.suono;
	nome_pulito(nome, m.nome);
	p.salvataggi++;
	p.ms_salvato = ms ? ms : 1;
	// il suono e' gia' quello giusto: il cambio di programma tiene il numero dello strumento uguale
	p.numero_suono = p.destinazione;
	manda(p, 0xC0, (uint8_t)p.destinazione, 0);
}

void pannello_banco(Pannello& p, bool b)
{
	if (b == p.banco_b) return;
	p.banco_b = b;
	p.pad_giu = -1;
	if (b) { p.pagina_a = p.pagina == PAG_SALVA ? p.pagina_prima : p.pagina; p.pagina = PAG_SEQ; }	// SALVA si annulla
	else p.pagina = p.pagina_a;
	p.toccato = -1;
}

int pannello_stato_pad(const Pannello& p, int k)
{
	if (!p.seq || k < 0 || k >= SEQ_PATTERN) return 0;
	const Sequencer& s = *p.seq;
	if (k == s.corrente && (s.stato == SEQ_REGISTRA || s.stato == SEQ_A_PASSI)) return 4;
	if (k == s.prossimo) return s.prossimo_registra ? 4 : 2;
	if (k == s.corrente && s.stato == SEQ_SUONA) return 3;
	for (int i = 0; i < SEQ_PASSI; i++)
		for (int j = 0; j < SEQ_NOTE; j++) if (s.pattern[k].passo[i][j].velocity) return 1;
	return 0;
}

// tocco breve su un pad: lancia (o ferma); a passi, ritoccare il pad del pattern in scrittura = fine
static void tocca_pad(Pannello& p, int k)
{
	if (p.seq && p.seq->stato == SEQ_A_PASSI && p.seq->corrente == k) manda(p, 0xF4, SC_FERMA, 0);
	else manda(p, 0xF4, SC_LANCIA, (uint8_t)k);
}

void pannello_tasto_su(Pannello& p, int t, uint32_t ms)
{
	(void)ms;
	if (!p.banco_b || t != p.pad_giu) return;
	if (!p.pad_usato) tocca_pad(p, t);
	p.pad_giu = -1;
}

void pannello_tempo(Pannello& p, uint32_t ms)
{
	if (p.pad_giu < 0 || p.pad_usato || ms - p.ms_pad < MS_PAD_TENUTO) return;
	p.pad_usato = true;
	manda(p, 0xF4, p.modo_rec == REC_A_PASSI ? SC_A_PASSI : SC_REGISTRA, (uint8_t)p.pad_giu);
}

void pannello_tasto(Pannello& p, int t, uint32_t ms)
{
	if (t < 0 || t >= NUM_TASTI) return;
	p.toccato = -1;
	if (p.banco_b) {						// un pad: si decide al rilascio (breve) o dopo 1 s (tenuto)
		p.pad_giu = t;
		p.ms_pad = ms;
		p.pad_usato = false;
		return;
	}
	if (p.pagina == PAG_SALVA) {
		if (t == TASTO_ENTER) { salva(p, ms); p.pagina = p.pagina_prima; }
		else p.pagina = t;					// PLAY o un'altra pagina: annulla
		return;
	}
	if (t == TASTO_ENTER) {					// verso SALVA: si parte dal posto e dal nome attuali
		p.pagina_prima = p.pagina;
		p.pagina = PAG_SALVA;
		p.destinazione = p.numero_suono;
		memset(p.nome, ' ', LUNGO_NOME);
		p.nome[LUNGO_NOME] = 0;
		const char* n = p.memorie->m[p.numero_suono].nome;
		memcpy(p.nome, n, strlen(n));
		p.cursore = 0;
		return;
	}
	p.pagina = t;
}

void pannello_osserva(Pannello& p, uint8_t stato, uint8_t d1, uint8_t d2)
{
	if ((stato & 0xF0) == 0xC0) {
		p.numero_suono = d1 % NUM_SUONI;
		p.suono = p.memorie->m[p.numero_suono].s;
	} else if ((stato & 0xF0) == 0xB0) {
		if (d1 == CC_VOLUME) p.volume = d2 & 127;
		int i = parametro_per_cc(d1);
		if (i >= 0) p.suono.*PARAMETRI[i].campo = parametro_da_cc(PARAMETRI[i], d2 & 127);
	}
}

// ------------------------------------------------------------------ disegno
// Disposizione (320 x 240): titolo (righe 0-21), riquadro centrale (24-133), 2 x 4 caselle da 80 x 52
// (136-239) nella stessa posizione degli encoder.
constexpr int CASELLE_Y = 136, CASELLA_L = 80, CASELLA_A = 52;
static const Riquadro RIQUADRO = { 4, 24, 312, 110 };

// lucchetto 11 x 13 con l'angolo in alto a sinistra in (x, y): chiuso (ENV LINK acceso) o aperto;
// sulle pagine degli inviluppi sta in (LUCCHETTO_X, LUCCHETTO_Y), in alto a destra nel riquadro del grafico
static void lucchetto(Display& d, int x, int y, bool chiuso, uint8_t colore)
{
	display_rettangolo(d, x, y + 6, 11, 7, colore);						// corpo
	display_rettangolo(d, x + 5, y + 8, 1, 3, C_NERO);					// buco della chiave
	int ax = chiuso ? x + 2 : x + 6;									// arco: aperto = spostato a destra
	display_rettangolo(d, ax, y, 7, 2, colore);
	display_rettangolo(d, ax, y, 2, chiuso ? 6 : 4, colore);
	display_rettangolo(d, ax + 5, y, 2, 6, colore);
}

// una casella: nome in alto, valore grande, barra in fondo; colorata se appena toccata
static void casella(Pannello& p, int e, bool evidenziata)
{
	int x = (e % 4) * CASELLA_L, y = CASELLE_Y + (e / 4) * CASELLA_A;
	int c = pannello_casella(p, e);
	const uint8_t chiaro = COLORE_PAGINA[p.pagina][0], scuro = COLORE_PAGINA[p.pagina][1];
	display_rettangolo(p.display, x + 2, y + 2, CASELLA_L - 4, CASELLA_A - 4, evidenziata ? scuro : C_CASELLA);
	if (evidenziata) display_cornice(p.display, x + 2, y + 2, CASELLA_L - 4, CASELLA_A - 4, chiaro);
	if (c == CASELLA_VUOTA) return;
	char valore[8];
	int v, max;
	switch (c) {
	case CASELLA_BANCO:      v = p.numero_suono / SUONI_PER_BANCO; max = NUM_BANCHI - 1; numero_testo(v + 1, valore); break;
	case CASELLA_SUONO:      v = p.numero_suono; max = NUM_SUONI - 1; numero_suono_testo(v, valore); break;
	case CASELLA_VOLUME:     v = p.volume; max = 127; numero_testo(v, valore); break;
	case CASELLA_DEST_BANCO: v = p.destinazione / SUONI_PER_BANCO; max = NUM_BANCHI - 1; numero_testo(v + 1, valore); break;
	case CASELLA_DEST_SUONO: v = p.destinazione; max = NUM_SUONI - 1; numero_suono_testo(v, valore); break;
	case CASELLA_POSIZIONE:  v = p.cursore; max = LUNGO_NOME - 1; numero_testo(v + 1, valore); break;
	case CASELLA_PATTERN: v = p.seq ? p.seq->scelto : 0; max = SEQ_PATTERN - 1; numero_testo(v + 1, valore); break;
	case CASELLA_BPM:
		v = p.seq ? p.seq->pattern[p.seq->scelto].bpm - SEQ_BPM_MIN : 0; max = SEQ_BPM_MAX - SEQ_BPM_MIN;
		numero_testo(v + SEQ_BPM_MIN, valore);
		break;
	case CASELLA_PASSI: v = p.seq ? p.seq->pattern[p.seq->scelto].lunghezza - 1 : 0; max = SEQ_PASSI - 1; numero_testo(v + 1, valore); break;
	case CASELLA_REC: v = p.modo_rec; max = 1; strcpy(valore, p.modo_rec == REC_A_PASSI ? "STEP" : "REAL"); break;
	case CASELLA_PAUSA: v = 0; max = 0; strcpy(valore, "PUSH"); break;
	case CASELLA_LETTERA:
		v = carattere_indice(p.nome[p.cursore]); max = NUM_CARATTERI_NOME - 1;
		valore[0] = p.nome[p.cursore] == ' ' ? '_' : p.nome[p.cursore]; valore[1] = 0;
		break;
	default:
		v = p.suono.*PARAMETRI[c].campo; max = PARAMETRI[c].max; parametro_testo(PARAMETRI[c], v, valore); break;
	}
	display_testo(p.display, x + 7, y + 7, pannello_nome_casella(p, e), evidenziata ? chiaro : C_SPENTO);
	int fine = display_testo(p.display, x + 7, y + 18, valore, C_TESTO, 2);
	if (c >= 0 && PARAMETRI[c].tipo == VAL_LINK) lucchetto(p.display, fine + 5, y + 19, v != 0, chiaro);
	const int BL = CASELLA_L - 14;
	int pieno = max ? v * BL / max : 0;
	display_rettangolo(p.display, x + 7, y + 38, BL, 5, C_GRIGLIA);
	display_rettangolo(p.display, x + 7, y + 38, pieno, 5, chiaro);
}

// PLAY: numero grande e nome del suono, il banco, sotto gli 8 suoni del banco (2 righe da 4)
constexpr int GRIGLIA_X = 8, GRIGLIA_Y = 72, GRIGLIA_L = 76, GRIGLIA_A = 30;
static void pagina_play(Pannello& p)
{
	Display& d = p.display;
	char num[4];
	numero_suono_testo(p.numero_suono, num);
	display_testo(d, 14, 31, num, C_VIOLA, 5);
	display_testo(d, 84, 31, p.memorie->m[p.numero_suono].nome, C_BIANCO, 3);
	const int banco = p.numero_suono / SUONI_PER_BANCO;
	char b[2] = { (char)('1' + banco), 0 };
	int x = display_testo(d, 84, 58, "BANK ", C_SPENTO);
	x = display_testo(d, x, 58, b, C_SPENTO);
	display_testo(d, x + 6, 58, NOMI_BANCHI[banco], C_SPENTO);
	if (pannello_modificato(p)) display_testo(d, RIQUADRO.x + RIQUADRO.l - 6 - display_larghezza_testo("EDITED"), 58, "EDITED", C_ROSSO);
	for (int k = 0; k < SUONI_PER_BANCO; k++) {
		int n = banco * SUONI_PER_BANCO + k;
		int gx = GRIGLIA_X + (k % 4) * GRIGLIA_L, gy = GRIGLIA_Y + (k / 4) * GRIGLIA_A;
		bool scelto = n == p.numero_suono;
		display_rettangolo(d, gx, gy, GRIGLIA_L - 4, GRIGLIA_A - 4, scelto ? C_VIOLA_SCURO : C_CASELLA);
		if (scelto) display_cornice(d, gx, gy, GRIGLIA_L - 4, GRIGLIA_A - 4, C_VIOLA);
		char kk[2] = { (char)('1' + k), 0 };
		display_testo(d, gx + 3, gy + 4, kk, scelto ? C_VIOLA : C_SPENTO);
		display_testo(d, gx + 3, gy + 15, p.memorie->m[n].nome, scelto ? C_BIANCO : C_TESTO);
	}
}

// SALVA: dove (numero grande) e che cosa c'e' adesso in quel posto, il nome in scrittura con il cursore
constexpr int NOME_X = 118, NOME_Y = 70, NOME_PASSO = 19;
static void pagina_salva(Pannello& p)
{
	Display& d = p.display;
	display_testo(d, 12, 32, "SAVE TO", C_ROSA, 2);
	char num[4];
	numero_suono_testo(p.destinazione, num);
	display_testo(d, 14, 56, num, C_BIANCO, 5);
	display_testo(d, NOME_X, 32, "REPLACES:", C_SPENTO);
	display_testo(d, NOME_X, 44, p.memorie->m[p.destinazione].nome, C_TESTO, 2);
	for (int k = 0; k < LUNGO_NOME; k++) {
		int x = NOME_X + k * NOME_PASSO;
		bool c = k == p.cursore;
		display_rettangolo(d, x, NOME_Y, NOME_PASSO - 2, 28, c ? C_ROSA_SCURO : C_CASELLA);
		if (c) display_cornice(d, x, NOME_Y, NOME_PASSO - 2, 28, C_ROSA);
		char t[2] = { p.nome[k], 0 };
		display_testo(d, x + 1, NOME_Y + 4, t, C_BIANCO, 3);
	}
	display_testo(d, 12, 118, "ENTER = CONFIRM    PLAY = CANCEL", C_SPENTO);
}

// SEQ: numero del pattern mostrato, stato, tempo e passi, gli 8 pad, sotto la griglia dei passi (note come
// barre lunghe quanto la durata), il passo che suona e quello in scrittura (a passi)
constexpr int SEQ_GX = 14, SEQ_GY = 64, SEQ_COL = 9, SEQ_GA = 64;
static void pagina_seq(Pannello& p, uint32_t ms)
{
	Display& d = p.display;
	if (!p.seq) return;
	const Sequencer& s = *p.seq;
	const int k = s.scelto;
	const Pattern& pat = s.pattern[k];
	char t[16];
	display_testo(d, 10, 30, "PATTERN", C_SPENTO);
	numero_testo(k + 1, t);
	display_testo(d, 18, 42, t, C_VERDE, 2);
	const bool questo = s.corrente == k;
	const char* stato = "STOP";
	uint8_t col = C_SPENTO;
	if (questo && s.stato == SEQ_SUONA) { stato = "PLAY"; col = C_VERDE; }
	if (questo && s.stato == SEQ_REGISTRA) { stato = "REC"; col = C_ROSSO; }
	if (questo && s.stato == SEQ_A_PASSI) { stato = "STEP REC"; col = C_ROSSO; }
	if (s.prossimo == k) { stato = s.prossimo_registra ? "REC NEXT" : "NEXT"; col = (ms / 250) % 2 ? C_GIALLO : C_SPENTO; }
	display_testo(d, 62, 30, stato, col, 2);
	int bpm = pat.bpm;
	const bool esterno = seq_esterno(s) && s.periodo_esterno;
	if (esterno) bpm = (int)(((uint64_t)SEQ_TICK_BPM << 16) / s.periodo_esterno);
	numero_testo(bpm, t);
	int x = display_testo(d, 62, 48, t, esterno ? C_GIALLO : C_TESTO);
	x = display_testo(d, x + 4, 48, esterno ? "BPM MIDI CLOCK" : "BPM", C_SPENTO);
	numero_testo(pat.lunghezza, t);
	x = display_testo(d, x + 12, 48, t, C_TESTO);
	display_testo(d, x + 4, 48, "STEPS", C_SPENTO);
	// gli 8 pad: colore dello stato, cornice sul pattern mostrato
	static const uint8_t COLORI_PAD[5] = { C_CASELLA, C_GRIGLIA, C_GIALLO_SCURO, C_VERDE, C_ROSSO };
	for (int j = 0; j < SEQ_PATTERN; j++) {
		int px = 192 + j * 14, py = 30;
		int st = pannello_stato_pad(p, j);
		uint8_t c = COLORI_PAD[st];
		if (st == 2 && (ms / 250) % 2) c = C_GIALLO;
		display_rettangolo(d, px, py, 12, 12, c);
		if (j == k) display_cornice(d, px - 1, py - 1, 14, 14, C_BIANCO);
		char n[2] = { (char)('1' + j), 0 };
		display_testo(d, px + 3, py + 2, n, st >= 3 ? C_NERO : C_TESTO);
	}
	// griglia: righe = note fra la piu' bassa e la piu' alta (almeno un'ottava), colonne = passi
	int bassa = 127, alta = 0;
	for (int i = 0; i < SEQ_PASSI; i++)
		for (const NotaSeq& n : pat.passo[i]) if (n.velocity) { if (n.nota < bassa) bassa = n.nota; if (n.nota > alta) alta = n.nota; }
	if (bassa > alta) { bassa = 60; alta = 72; }
	if (alta - bassa < 12) { int m = (alta + bassa) / 2; bassa = m - 6; alta = bassa + 12; }
	const int righe = alta - bassa + 1, ra = SEQ_GA / righe > 0 ? SEQ_GA / righe : 1;
	const int gy = SEQ_GY + (SEQ_GA - righe * ra);
	for (int i = 0; i < SEQ_PASSI; i++) {
		int cx = SEQ_GX + i * SEQ_COL;
		uint8_t fondo = i >= pat.lunghezza ? C_NERO : (i / 4) % 2 ? C_CASELLA : C_FONDO;
		display_rettangolo(d, cx, SEQ_GY, SEQ_COL - 1, SEQ_GA, fondo);
	}
	// il passo che suona (passo e' quello del prossimo tick) e il cursore della scrittura a passi
	if (questo && seq_gira(s)) {
		int ora = s.tick ? s.passo : (s.passo + pat.lunghezza - 1) % pat.lunghezza;
		display_rettangolo(d, SEQ_GX + ora * SEQ_COL, SEQ_GY, SEQ_COL - 1, SEQ_GA, C_VERDE_SCURO);
	}
	if (questo && s.stato == SEQ_A_PASSI) display_cornice(d, SEQ_GX + s.passo * SEQ_COL - 1, SEQ_GY - 1, SEQ_COL + 1, SEQ_GA + 2, C_ROSSO);
	for (int i = 0; i < SEQ_PASSI; i++)
		for (const NotaSeq& n : pat.passo[i]) {
			if (!n.velocity) continue;
			int lx = SEQ_GX + i * SEQ_COL, l = n.durata * SEQ_COL / SEQ_TICK_PASSO - 1;
			if (l < 2) l = 2;
			if (lx + l > SEQ_GX + SEQ_PASSI * SEQ_COL) l = SEQ_GX + SEQ_PASSI * SEQ_COL - lx;
			display_rettangolo(d, lx, gy + (alta - n.nota) * ra, l, ra > 1 ? ra - 1 : 1, i < pat.lunghezza ? C_VERDE : C_SPENTO);
		}
}

void pannello_disegna(Pannello& p, uint32_t ms)
{
	Display& d = p.display;
	const uint8_t chiaro = COLORE_PAGINA[p.pagina][0], scuro = COLORE_PAGINA[p.pagina][1];
	display_pulisci(d, C_FONDO);
	// titolo: numero del pulsante su fondo colorato, nome della pagina (o "SAVED" per 2 s; scritte del display in inglese),
	// a destra numero e nome del suono, con un pallino rosso se il suono e' modificato
	display_rettangolo(d, 0, 0, DISPLAY_L, 22, C_CASELLA);
	display_rettangolo(d, 0, 20, DISPLAY_L, 2, chiaro);
	display_rettangolo(d, 0, 0, 22, 20, chiaro);
	char n[2] = { p.pagina == PAG_SEQ ? 'B' : (char)('1' + p.pagina), 0 };
	display_testo(d, 6, 3, n, C_NERO, 2);
	if (p.ms_salvato && ms - p.ms_salvato < 2000) display_testo(d, 30, 3, "SAVED", C_VERDE, 2);
	else display_testo(d, 30, 3, TITOLI_PAGINE[p.pagina], C_TESTO, 2);
	const char* nome = p.memorie->m[p.numero_suono].nome;
	int x = DISPLAY_L - 6 - display_larghezza_testo(nome, 2);
	display_testo(d, x, 3, nome, C_GIALLO, 2);
	char num[4];
	numero_suono_testo(p.numero_suono, num);
	x -= 12 + display_larghezza_testo(num, 2);
	display_testo(d, x, 3, num, C_BIANCO, 2);
	if (pannello_modificato(p)) display_rettangolo(d, x - 9, 8, 5, 5, C_ROSSO);
	// riquadro centrale
	display_rettangolo(d, RIQUADRO.x, RIQUADRO.y, RIQUADRO.l, RIQUADRO.a, C_NERO);
	display_cornice(d, RIQUADRO.x, RIQUADRO.y, RIQUADRO.l, RIQUADRO.a, C_BORDO);
	const Suono& s = p.suono;
	switch (p.pagina) {
	case PAG_PLAY: pagina_play(p); break;
	case PAG_OSCILLATORE: grafica_oscillatore(d, RIQUADRO, s, chiaro, scuro); break;
	case PAG_FILTRI: grafica_filtro(d, RIQUADRO, s, chiaro, scuro); break;
	case PAG_INV_FILTRO: grafica_adsr(d, RIQUADRO, s.f_attacco, s.f_decadimento, s.f_sostegno, s.f_rilascio, false, chiaro, scuro); break;
	case PAG_INV_VOLUME: grafica_adsr(d, RIQUADRO, s.attacco, s.decadimento, s.sostegno, s.rilascio, s.vca_porta, chiaro, scuro); break;
	case PAG_LFO: grafica_lfo(d, RIQUADRO, s, chiaro, scuro); break;
	case PAG_MODO: grafica_modo(d, RIQUADRO, s, chiaro, scuro); break;
	case PAG_SEQ: pagina_seq(p, ms); break;
	default: pagina_salva(p); break;
	}
	// sulle due pagine degli inviluppi: "LINK" e lucchetto di ENV LINK nell'angolo in alto a destra del grafico
	if (p.pagina == PAG_INV_FILTRO || p.pagina == PAG_INV_VOLUME) {
		const bool unico = p.suono.inviluppo_unico != 0;
		const uint8_t col = unico ? C_GIALLO : C_SPENTO;
		display_testo(d, LUCCHETTO_X - 4 - display_larghezza_testo("LINK"), LUCCHETTO_Y + 5, "LINK", col);
		lucchetto(d, LUCCHETTO_X, LUCCHETTO_Y, unico, col);
	}
	bool recente = p.toccato >= 0 && ms - p.ms_toccato < 2000;
	for (int e = 0; e < NUM_ENCODER; e++) casella(p, e, recente && e == p.toccato);
	d.versione++;
}
