// pannello.cpp - vedi pannello.h

#include "pannello.h"
#include "grafica.h"

const char* const TITOLI_PAGINE[NUM_PAGINE] = { "PLAY", "OSCILLATOR", "FILTERS", "FILTER ENV", "AMP ENV", "LFO", "MODE", "SAVE", "SEQUENCER", "MIX",
												 "SETUP" };

// colori delle pagine: chiaro (linee, testo, barre) e scuro (riempimenti, casella evidenziata)
const uint8_t COLORE_PAGINA[NUM_PAGINE][2] = {
	{ C_VIOLA, C_VIOLA_SCURO }, { C_ARANCIO, C_ARANCIO_SCURO }, { C_AZZURRO, C_AZZURRO_SCURO }, { C_AZZURRO, C_AZZURRO_SCURO },
	{ C_VERDE, C_VERDE_SCURO }, { C_GIALLO, C_GIALLO_SCURO }, { C_ROSSO, C_ROSSO_SCURO }, { C_ROSA, C_ROSA_SCURO },
	{ C_VERDE, C_VERDE_SCURO }, { C_GIALLO, C_GIALLO_SCURO }, { C_ARANCIO, C_ARANCIO_SCURO } };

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
		static const int seq[8] = { CASELLA_PATTERN, CASELLA_BPM, CASELLA_QUANT, CASELLA_REC, CASELLA_BANCO, CASELLA_SUONO, CASELLA_PAUSA, CASELLA_VOLUME };
		return seq[e];
	}
	case PAG_MIX:
		if (e < SEQ_TRACCE) return CASELLA_VOL_TRACCIA - e;
		return e == 6 ? CASELLA_SONG : CASELLA_CANCELLA;
	case PAG_SETUP: {
		static const int setup[8] = { CASELLA_CLICK, CASELLA_CLICK_LIVELLO, CASELLA_CLOCK, CASELLA_REC, CASELLA_QUANT, CASELLA_PASSI, CASELLA_VUOTA, CASELLA_VOLUME };
		return setup[e];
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
	case CASELLA_PATTERN: return "TRACK";
	case CASELLA_BPM: return "BPM";
	case CASELLA_PASSI: return "STEPS";
	case CASELLA_REC: return "REC";
	case CASELLA_PAUSA: return "REST";
	case CASELLA_SONG: return "SONG";
	case CASELLA_CANCELLA: return "CLEAR";
	case CASELLA_CLICK: return "CLICK";
	case CASELLA_CLICK_LIVELLO: return "CLK VOL";
	case CASELLA_CLOCK: return "CLOCK";
	case CASELLA_QUANT: return "QUANT";
	default:
		if (c <= CASELLA_VOL_TRACCIA && c > CASELLA_VOL_TRACCIA - SEQ_TRACCE) {
			static const char* const VOL[SEQ_TRACCE] = { "VOL 1", "VOL 2", "VOL 3", "VOL 4", "VOL 5", "VOL 6" };
			return VOL[CASELLA_VOL_TRACCIA - c];
		}
		return PARAMETRI[c].corto;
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

static void scegli_traccia(Pannello& p, int k);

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

// griglia QUANT del sequencer (in passi da 1/16)
static const char* quant_testo(int q) { return q >= 4 ? "1/4" : q >= 2 ? "1/8" : "1/16"; }

// giro forte su una casella che e' un pulsante (CLEAR, REST): orario = premuto, antiorario = annulla
static void gesto(Pannello& p, int e, int passi, uint32_t ms)
{
	if (p.ms_gesto_fatto && ms - p.ms_gesto_fatto < MS_GESTO) return;	// il resto del giro appena fatto non conta
	if (e != p.gesto_e || ms - p.ms_gesto > MS_GESTO || (passi > 0) != (p.gesto_passi > 0)) {
		p.gesto_e = e; p.gesto_passi = 0; p.ms_gesto = ms;
	}
	p.gesto_passi += passi;
	if (p.gesto_passi > -GESTO_PASSI && p.gesto_passi < GESTO_PASSI) return;
	const bool premi = p.gesto_passi > 0;
	p.gesto_passi = 0;
	p.ms_gesto_fatto = ms ? ms : 1;
	if (premi) pannello_pulsante(p, e, ms);
	else if (pannello_casella(p, e) == CASELLA_CANCELLA) p.ms_cancella = 0;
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
		if (p.seq) scegli_traccia(p, limita(p.seq->scelta + passi, 0, SEQ_TRACCE - 1));
		return;
	case CASELLA_BPM:
		if (p.seq) manda(p, 0xF4, SC_BPM, (uint8_t)limita(seq_song(*p.seq).bpm + passi, SEQ_BPM_MIN, SEQ_BPM_MAX));
		return;
	case CASELLA_PASSI:
		if (p.seq) manda(p, 0xF4, SC_LUNGHEZZA, (uint8_t)limita(seq_song(*p.seq).lunghezza + passi, 1, SEQ_PASSI));
		return;
	case CASELLA_REC: {
		int m = limita(p.modo_rec + passi, REC_SOSTITUISCI, REC_A_PASSI);
		if (m == p.modo_rec) return;
		p.modo_rec = m;
		if (m != REC_A_PASSI) manda(p, 0xF4, SC_SOSTITUISCI, m == REC_SOSTITUISCI);
		return;
	}
	case CASELLA_PAUSA:
	case CASELLA_CANCELLA:
		gesto(p, e, passi, ms);
		return;
	case CASELLA_SONG:
		if (p.seq) {
			int ora = p.seq->prossima >= 0 ? p.seq->prossima : p.seq->corrente;
			manda(p, 0xF4, SC_SONG, (uint8_t)limita(ora + passi, 0, SEQ_SONG - 1));
		}
		return;
	case CASELLA_CLICK:
		if (p.seq) manda(p, 0xF4, SC_CLICK, passi > 0);
		return;
	case CASELLA_CLICK_LIVELLO:
		if (p.seq) manda(p, 0xF4, SC_CLICK_LIVELLO, (uint8_t)limita(p.seq->click_livello + passi, 0, SEQ_CLICK_LIVELLO_MAX));
		return;
	case CASELLA_CLOCK:
		if (p.seq) manda(p, 0xF4, SC_CLOCK, passi > 0);
		return;
	case CASELLA_QUANT:								// 1/16 -> 1/8 -> 1/4 (1, 2, 4 passi)
		if (p.seq) manda(p, 0xF4, SC_QUANT, (uint8_t)(passi > 0 ? (p.seq->quant >= 2 ? 4 : 2) : (p.seq->quant <= 2 ? 1 : 2)));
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
		if (c <= CASELLA_VOL_TRACCIA) {
			const int t = CASELLA_VOL_TRACCIA - c;
			if (p.seq) manda(p, 0xF4, (uint8_t)(SC_VOLUME_TRACCIA + t), (uint8_t)limita(seq_song(*p.seq).traccia[t].volume + passi, 0, 127));
			return;
		}
		cambia_parametro(p, c, p.suono.*PARAMETRI[c].campo + passi);
	}
}

void pannello_pulsante(Pannello& p, int e, uint32_t ms)
{
	int c = pannello_casella(p, e);
	if (c == CASELLA_PAUSA) { p.toccato = e; p.ms_toccato = ms; manda(p, 0xF4, SC_PAUSA, 0); return; }
	if (c == CASELLA_CANCELLA && p.seq) {	// CLEAR: il primo tocco chiede conferma, il secondo svuota la traccia scelta
		p.toccato = e; p.ms_toccato = ms;
		if (p.ms_cancella && ms - p.ms_cancella < MS_CANCELLA) { manda(p, 0xF4, SC_CANCELLA, (uint8_t)p.seq->scelta); p.ms_cancella = 0; }
		else p.ms_cancella = ms ? ms : 1;
		return;
	}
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

// pad 1-6 = tracce, pad 7-8 = pagine MIX e SETUP
int pannello_stato_pad(const Pannello& p, int k)
{
	if (k == PAD_MIX) return p.pagina == PAG_MIX ? 5 : 0;
	if (k == PAD_SETUP) return p.pagina == PAG_SETUP ? 5 : 0;
	if (!p.seq || k < 0 || k >= SEQ_TRACCE) return 0;
	const Sequencer& s = *p.seq;
	if (k == s.scelta && (s.rec != REC_NO || s.stato == SEQ_A_PASSI)) return 4;
	if (s.cambio[k]) return 2;
	if (s.accesa[k] && seq_gira(s)) return 3;
	return seq_vuota(seq_song(s).traccia[k]) ? 0 : 1;
}

// traccia scelta: la suona la tastiera e il pannello mostra il suo suono
static void scegli_traccia(Pannello& p, int k)
{
	if (!p.seq || k == p.seq->scelta) return;
	manda(p, 0xF4, SC_SCEGLI, (uint8_t)k);
	p.numero_suono = seq_song(*p.seq).traccia[k].suono % NUM_SUONI;
	p.suono = p.memorie->m[p.numero_suono].s;
}

// tocco breve su un pad: accende / spegne la traccia; a passi, ritoccare il pad della traccia in scrittura = fine
static void tocca_pad(Pannello& p, int k)
{
	if (k == PAD_MIX) { p.pagina = p.pagina == PAG_MIX ? PAG_SEQ : PAG_MIX; p.toccato = -1; return; }
	if (k == PAD_SETUP) { p.pagina = p.pagina == PAG_SETUP ? PAG_SEQ : PAG_SETUP; p.toccato = -1; return; }
	if (k >= SEQ_TRACCE) return;
	if (p.seq && p.seq->stato == SEQ_A_PASSI && p.seq->scelta == k) manda(p, 0xF4, SC_A_PASSI, 0);
	else manda(p, 0xF4, SC_TRACCIA, (uint8_t)k);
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
	// song cambiata (dal pannello o a fine giro): il pannello mostra il suono della traccia scelta nella song nuova
	if (p.seq && (p.seq->corrente != p.song_vista || p.seq->rifatte != p.rifatte_viste)) {
		p.song_vista = p.seq->corrente;
		p.rifatte_viste = p.seq->rifatte;
		p.numero_suono = seq_song(*p.seq).traccia[p.seq->scelta].suono % NUM_SUONI;
		p.suono = p.memorie->m[p.numero_suono].s;
	}
	if (p.ms_cancella && ms - p.ms_cancella >= MS_CANCELLA) p.ms_cancella = 0;
	if (p.pad_giu < 0 || p.pad_usato || ms - p.ms_pad < MS_PAD_TENUTO) return;
	p.pad_usato = true;
	if (p.pad_giu >= SEQ_TRACCE || !p.seq) return;
	// pad tenuto: sceglie la traccia e accende (o spegne) la registrazione o la scrittura a passi
	scegli_traccia(p, p.pad_giu);
	if (p.modo_rec == REC_A_PASSI) manda(p, 0xF4, SC_A_PASSI, p.seq->stato != SEQ_A_PASSI);
	else manda(p, 0xF4, SC_REGISTRA, p.seq->rec == REC_NO);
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
	// tutto quello che arriva da fuori va alla traccia scelta (psynth), quella che il pannello mostra: ogni canale
	if ((stato & 0xF0) == 0xB0 && d1 == CC_VOLUME) { p.volume = d2 & 127; return; }
	if ((stato & 0xF0) == 0xC0) {
		p.numero_suono = d1 % NUM_SUONI;
		p.suono = p.memorie->m[p.numero_suono].s;
	} else if ((stato & 0xF0) == 0xB0) {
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
	case CASELLA_PATTERN: v = p.seq ? p.seq->scelta : 0; max = SEQ_TRACCE - 1; numero_testo(v + 1, valore); break;
	case CASELLA_BPM:
		v = p.seq ? seq_song(*p.seq).bpm - SEQ_BPM_MIN : 0; max = SEQ_BPM_MAX - SEQ_BPM_MIN;
		numero_testo(v + SEQ_BPM_MIN, valore);
		break;
	case CASELLA_PASSI: v = p.seq ? seq_song(*p.seq).lunghezza - 1 : 0; max = SEQ_PASSI - 1; numero_testo(v + 1, valore); break;
	case CASELLA_REC: {
		static const char* const MODI[3] = { "REPL", "OVER", "STEP" };
		v = p.modo_rec; max = 2; strcpy(valore, MODI[p.modo_rec]);
		break;
	}
	case CASELLA_PAUSA: v = 0; max = 0; strcpy(valore, "PUSH"); break;
	case CASELLA_SONG:
		v = p.seq ? (p.seq->prossima >= 0 ? p.seq->prossima : p.seq->corrente) : 0; max = SEQ_SONG - 1; numero_testo(v + 1, valore);
		break;
	case CASELLA_CANCELLA: v = 0; max = 0; strcpy(valore, p.ms_cancella ? "SURE?" : "PUSH"); break;
	case CASELLA_CLICK: v = p.seq && p.seq->click; max = 1; strcpy(valore, v ? "ON" : "OFF"); break;
	case CASELLA_CLICK_LIVELLO: v = p.seq ? p.seq->click_livello : 0; max = SEQ_CLICK_LIVELLO_MAX; numero_testo(v, valore); break;
	case CASELLA_CLOCK: v = p.seq && p.seq->solo_interno; max = 1; strcpy(valore, v ? "INT" : "AUTO"); break;
	case CASELLA_QUANT: v = p.seq ? (p.seq->quant >= 4 ? 2 : p.seq->quant - 1) : 0; max = 2; strcpy(valore, quant_testo(p.seq ? p.seq->quant : 1)); break;
	case CASELLA_LETTERA:
		v = carattere_indice(p.nome[p.cursore]); max = NUM_CARATTERI_NOME - 1;
		valore[0] = p.nome[p.cursore] == ' ' ? '_' : p.nome[p.cursore]; valore[1] = 0;
		break;
	default:
		if (c <= CASELLA_VOL_TRACCIA) {
			v = p.seq ? seq_song(*p.seq).traccia[CASELLA_VOL_TRACCIA - c].volume : 0; max = 127; numero_testo(v, valore);
			break;
		}
		v = p.suono.*PARAMETRI[c].campo; max = PARAMETRI[c].max; parametro_testo(PARAMETRI[c], v, valore); break;
	}
	display_testo(p.display, x + 7, y + 7, pannello_nome_casella(p, e), evidenziata ? chiaro : C_SPENTO);
	int fine = display_testo(p.display, x + 7, y + 18, valore, c == CASELLA_CANCELLA && p.ms_cancella ? C_ROSSO : C_TESTO, 2);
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

// SEQ: traccia scelta, stato, tempo e passi della song, i 6 pad delle tracce, sotto la griglia dei passi della
// traccia scelta (note come barre lunghe quanto la durata), il passo che suona e quello in scrittura (a passi)
// fino a 32 passi colonne da 9 pixel; oltre (fino a 64, 4 battute) da 4, centrate nello stesso spazio
constexpr int SEQ_GX = 14, SEQ_GY = 64, SEQ_GA = 64, SEQ_LARGA = 32 * 9;
static void pagina_seq(Pannello& p, uint32_t ms)
{
	Display& d = p.display;
	if (!p.seq) return;
	const Sequencer& s = *p.seq;
	const int k = s.scelta;
	const Song& song = seq_song(s);
	const Traccia& pat = song.traccia[k];
	const int visti = song.lunghezza > 32 ? SEQ_PASSI : 32, SEQ_COL = visti > 32 ? 4 : 9;
	const int SEQ_X = SEQ_GX + (SEQ_LARGA - visti * SEQ_COL) / 2;
	char t[16];
	display_testo(d, 10, 30, "TRACK", C_SPENTO);
	numero_testo(k + 1, t);
	display_testo(d, 18, 42, t, C_VERDE, 2);
	const bool questo = s.accesa[k];
	const char* stato = "STOP";
	uint8_t col = C_SPENTO;
	if (questo && s.stato == SEQ_SUONA) { stato = "PLAY"; col = C_VERDE; }
	if (s.rec == REC_SI) { stato = "REC"; col = C_ROSSO; }
	if (s.stato == SEQ_A_PASSI) { stato = "STEP REC"; col = C_ROSSO; }
	if (s.cambio[k]) { stato = "NEXT"; col = (ms / 250) % 2 ? C_GIALLO : C_SPENTO; }
	char conto[12];
	if (s.rec == REC_ATTESA) {			// conto alla rovescia dei tempi che mancano alla registrazione
		int tempi = (seq_tick_attesa(s) + 23) / 24;
		if (tempi < 1) tempi = 1;
		strcpy(conto, "REC IN ");
		numero_testo(tempi, conto + 7);
		stato = conto; col = C_ROSSO;
	}
	display_testo(d, 62, 30, stato, col, 2);
	int bpm = song.bpm;
	const bool esterno = seq_esterno(s) && s.periodo_esterno;
	if (esterno) bpm = (int)(((uint64_t)SEQ_TICK_BPM << 16) / s.periodo_esterno);
	numero_testo(bpm, t);
	int x = display_testo(d, 62, 48, t, esterno ? C_GIALLO : C_TESTO);
	x = display_testo(d, x + 4, 48, esterno ? "BPM MIDI CLOCK" : "BPM", C_SPENTO);
	numero_testo(song.lunghezza, t);
	x = display_testo(d, x + 12, 48, t, C_TESTO);
	display_testo(d, x + 4, 48, "STEPS", C_SPENTO);
	// i 6 pad delle tracce: colore dello stato, cornice sulla traccia scelta
	static const uint8_t COLORI_PAD[5] = { C_CASELLA, C_GRIGLIA, C_GIALLO_SCURO, C_VERDE, C_ROSSO };
	for (int j = 0; j < SEQ_TRACCE; j++) {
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
	for (int i = 0; i < visti; i++) {
		int cx = SEQ_X + i * SEQ_COL;
		uint8_t fondo = i >= song.lunghezza ? C_NERO : (i / 4) % 2 ? C_CASELLA : C_FONDO;
		display_rettangolo(d, cx, SEQ_GY, SEQ_COL - 1, SEQ_GA, fondo);
	}
	// il passo che suona (passo e' quello del prossimo tick) e il cursore della scrittura a passi
	if (seq_gira(s) && !s.attesa) {
		int ora = s.tick ? s.passo : (s.passo + song.lunghezza - 1) % song.lunghezza;
		display_rettangolo(d, SEQ_X + ora * SEQ_COL, SEQ_GY, SEQ_COL - 1, SEQ_GA, C_VERDE_SCURO);
	}
	if (s.stato == SEQ_A_PASSI) display_cornice(d, SEQ_X + s.passo * SEQ_COL - 1, SEQ_GY - 1, SEQ_COL + 1, SEQ_GA + 2, C_ROSSO);
	for (int i = 0; i < visti; i++)
		for (const NotaSeq& n : pat.passo[i]) {
			if (!n.velocity) continue;
			int lx = SEQ_X + i * SEQ_COL, l = n.durata * SEQ_COL / SEQ_TICK_PASSO - 1;
			if (l < 2) l = 2;
			if (lx + l > SEQ_X + visti * SEQ_COL) l = SEQ_X + visti * SEQ_COL - lx;
			display_rettangolo(d, lx, gy + (alta - n.nota) * ra, l, ra > 1 ? ra - 1 : 1, i < song.lunghezza ? C_VERDE : C_SPENTO);
		}
}

// MIX: i volumi delle 6 tracce come cursori (verdi se la traccia suona), con il suono di ognuna; a destra la song
constexpr int MIX_X = 14, MIX_PASSO = 40, MIX_Y = 34, MIX_A = 62;
static void pagina_mix(Pannello& p, uint32_t ms)
{
	Display& d = p.display;
	if (!p.seq) return;
	const Sequencer& s = *p.seq;
	const Song& song = seq_song(s);
	char t[8];
	for (int j = 0; j < SEQ_TRACCE; j++) {
		const int x = MIX_X + j * MIX_PASSO;
		const bool suona = s.accesa[j] && seq_gira(s);
		const int alto = song.traccia[j].volume * MIX_A / 127;
		display_rettangolo(d, x + 8, MIX_Y, 12, MIX_A, C_GRIGLIA);
		display_rettangolo(d, x + 8, MIX_Y + MIX_A - alto, 12, alto, suona ? C_VERDE : C_GIALLO_SCURO);
		if (j == s.scelta) display_cornice(d, x + 6, MIX_Y - 2, 16, MIX_A + 4, C_BIANCO);
		t[0] = (char)('1' + j); t[1] = 0;
		display_testo(d, x + 11, MIX_Y + MIX_A + 4, t, j == s.scelta ? C_BIANCO : C_TESTO);
		numero_suono_testo(song.traccia[j].suono % NUM_SUONI, t);
		display_testo(d, x + 8, MIX_Y + MIX_A + 16, t, C_SPENTO);
	}
	display_testo(d, 262, 32, "SONG", C_SPENTO);
	numero_testo(s.corrente + 1, t);
	display_testo(d, 268, 46, t, C_GIALLO, 4);
	if (s.prossima >= 0) {
		strcpy(t, "NEXT ");
		numero_testo(s.prossima + 1, t + 5);
		display_testo(d, 258, 90, t, (ms / 250) % 2 ? C_GIALLO : C_SPENTO);
	}
	if (p.ms_cancella) display_testo(d, 230, 112, "CLEAR TRACK?", C_ROSSO);
}

// SETUP: le impostazioni generali del sequencer, una per riga
static void pagina_setup(Pannello& p)
{
	Display& d = p.display;
	if (!p.seq) return;
	const Sequencer& s = *p.seq;
	char t[8];
	numero_testo(s.click_livello, t);
	char passi[16];
	numero_testo(seq_song(s).lunghezza, passi);
	strcat(passi, " STEPS");
	struct { const char* nome; const char* valore; uint8_t colore; } righe[] = {
		{ "METRONOME", s.click ? "ON" : "OFF", s.click ? C_VERDE : C_SPENTO },
		{ "CLICK LEVEL", t, C_TESTO },
		{ "CLOCK", s.solo_interno ? "INTERNAL" : seq_esterno(s) ? "AUTO/MIDI" : "AUTO/INT", seq_esterno(s) && !s.solo_interno ? C_GIALLO : C_TESTO },
		{ "REC MODE", p.modo_rec == REC_A_PASSI ? "STEP" : p.modo_rec == REC_SOVRAINCIDI ? "OVERDUB" : "REPLACE", C_TESTO },
		{ "QUANTIZE", quant_testo(s.quant), C_TESTO },
		{ "SONG LENGTH", passi, C_TESTO },
	};
	for (int i = 0; i < 6; i++) {
		display_testo(d, 14, 28 + 17 * i, righe[i].nome, C_SPENTO, 2);
		display_testo(d, 170, 28 + 17 * i, righe[i].valore, righe[i].colore, 2);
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
	char n[2] = { p.pagina >= PAG_SEQ ? 'B' : (char)('1' + p.pagina), 0 };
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
	case PAG_MIX: pagina_mix(p, ms); break;
	case PAG_SETUP: pagina_setup(p); break;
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
