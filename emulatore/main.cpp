// main.cpp - emulatore di PSYNTH per Windows (Win32 + GDI + winmm), come l'emulatore del PPS3.
//
// Il firmware vero (firmware/motore + firmware/strumento) gira sul PC; qui c'e' solo lo strato hardware:
//  - "core 0" = thread audio: riempie i buffer di waveOut (48 kHz, stereo, 16 bit) come il DMA dell'I2S;
//    se Windows trova tutti i buffer gia' suonati conta un BLOCCO MANCATO;
//  - "core 1" = thread della finestra: pannello (encoder + display a colori), messaggi MIDI, tastiera del PC;
//  - MIDI: ingresso di Windows (MPK mini mk3). Le manopole K1-K8 (CC 70-77, modo assoluto) fanno da
//    encoder E1-E8; i pad in modo CC (canale 10) sono gli 8 pulsanti del pannello e non arrivano allo
//    strumento: col banco A dei pad (CC 16-23) il pannello va in BANK A, col banco B (CC 24-31) in BANK B
//    (pad dei pattern del sequencer); i pad in modo PROG CHANGE scelgono il suono; il clock MIDI (0xF8,
//    start, continue, stop) va al sequencer;
//    tutto il resto va allo strumento come arriverebbe dall'USB-MIDI.
//  - memorie: all'avvio si leggono da memorie.psy (se c'e'), a ogni salvataggio dal pannello si riscrive;
//    le 8 song del sequencer da song.psq (se manca, il pattern.psq del mini sequencer diventa la song 1),
//    riscritto quando cambia (non mentre si registra).
//
// Pannello: rotella del mouse o trascinamento su un encoder = girarlo; clic senza muovere = premerlo
// (il parametro torna al valore salvato); clic su un pulsante o F1-F8 = pulsanti 1-8 (in BANK B i pad:
// tenuti 1 s registrano); pulsante A/B a destra dei pulsanti o F10 = BANK A/B.
// Tasti: Z S X D C... e Q 2 W 3 E... = note; Pag su/giu' = suono dopo/prima (11-88), tastierino 1-8 = suono
// nel banco (anche PROG CHANGE della MPK); F11 registra; F9 finestra tecnica; F12 esci.
// Memorie: Ctrl+O importa un banco JSON (formato Juno-60 0-127, banchi_json.h), Ctrl+S esporta le 64 memorie
// in quel formato (con la sezione PSYNTH), Ctrl+R = reset di fabbrica: si sceglie suoni, song o tutto (chiede conferma).

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <mmsystem.h>
#include <commdlg.h>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "psynth.h"
#include "pannello.h"
#include "wav.h"
#include "audio_pc.h"
#include "manopole.h"
#include "banchi_json.h"

// ------------------------------------------------------------------ stato condiviso
static Psynth psynth;				// core 0
static Pannello pannello;			// core 1
static std::atomic<bool> fine{false};

// audio
static StatoAudio audio;					// uscita, buchi, campioni (audio_pc.cpp)
static std::atomic<uint32_t> carico_pc_x10{0};
static const int CAMPIONI_BUFFER = 256;		// per --foto e --misura
static bool rallenta = false;				// --prova-audio-lenta: guasto apposta per provare il contatore dei buchi

// registrazione
static std::atomic<bool> registra{false};
static std::atomic<bool> salva_richiesta{false};
static std::mutex registrazione_m;
static std::vector<int16_t> registrazione_pronta;
static bool registrazione_da_scrivere = false;
static std::string ultimo_file;

// MIDI
static HMIDIIN midi_in = nullptr;
static std::string nome_midi = "(none)";
static uint32_t messaggi_midi = 0, ms_ultimo_midi = 0;
static Manopola manopole[8];		// K1-K8: modo (assoluto o relativo, riconosciuto da solo) e ultimo valore
static char ultimi_midi[8][64];
static int pos_ultimi = 0;

static HWND finestra_pannello = nullptr, finestra_tecnica = nullptr;
static const UINT WM_MIDI = WM_APP + 1;

// ------------------------------------------------------------------ core 0: audio
// chiamata dal thread audio ogni volta che Windows ha posto (come l'interrupt del DMA sul Pico)
static void riempi_audio(int16_t* uscita, int campioni)
{
	static std::vector<int16_t> reg;
	static LARGE_INTEGER freq = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return f; }();
	LARGE_INTEGER a, b;
	QueryPerformanceCounter(&a);
	psynth_riempi(psynth, uscita, campioni);
	static int chiamate = 0;
	if (rallenta && ++chiamate % 50 == 0) Sleep(40);		// un calcolo che ogni tanto dura 40 ms
	QueryPerformanceCounter(&b);
	double durata = (double)campioni / FREQ_CAMPIONAMENTO;
	carico_pc_x10 = (uint32_t)((double)(b.QuadPart - a.QuadPart) / freq.QuadPart / durata * 1000);
	if (registra) reg.insert(reg.end(), uscita, uscita + campioni * 2);
	if (salva_richiesta) {
		std::lock_guard<std::mutex> g(registrazione_m);
		registrazione_pronta.swap(reg);
		reg.clear();
		registrazione_da_scrivere = true;
		salva_richiesta = false;
	}
}

static void thread_audio() { thread_audio_pc(riempi_audio, audio, fine); }

// ------------------------------------------------------------------ core 1: messaggi e pannello
// il pannello manda i suoi messaggi qui: verso la coda del core 0
static void verso_core0(void*, uint8_t st, uint8_t d1, uint8_t d2) { psynth_messaggio(psynth, st, d1, d2); }

// un messaggio "da fuori" (MIDI, tastiera del PC): il pannello lo osserva, lo strumento lo riceve
static void da_fuori(uint8_t st, uint8_t d1, uint8_t d2)
{
	pannello_osserva(pannello, st, d1, d2);
	psynth_messaggio(psynth, st, d1, d2);
}

static void gira(int e, int passi);		// encoder girato (disegno + pannello), piu' sotto
static void premi_tasto(int t);				// pulsante premuto, piu' sotto

// memorie su file: un blocco di byte come quello che andra' nella flash del Pico (memorie.h)
static const char* const FILE_MEMORIE = "memorie.psy";
static uint32_t salvataggi_scritti = 0;

static bool leggi_memorie()
{
	static uint8_t b[MEMORIE_BYTE];
	FILE* f = fopen(FILE_MEMORIE, "rb");
	if (!f) return false;
	size_t n = fread(b, 1, sizeof b, f);
	fclose(f);
	return memorie_leggi(psynth.memorie, b, (uint32_t)n);
}

static void scrivi_memorie();

// le memorie sono cambiate tutte insieme (import, reset): file, pannello e strumento ricaricano il suono in uso
static void memorie_cambiate()
{
	scrivi_memorie();
	da_fuori(0xC0, (uint8_t)pannello.numero_suono, 0);
}

static std::string scegli_file(HWND w, bool salva)
{
	char nome[MAX_PATH] = "";
	if (salva) strcpy(nome, "psynth60_bank.json");
	OPENFILENAMEA o{};
	o.lStructSize = sizeof o; o.hwndOwner = w; o.lpstrFilter = "JSON bank (*.json)\0*.json\0All files\0*.*\0";
	o.lpstrFile = nome; o.nMaxFile = sizeof nome; o.lpstrDefExt = "json";
	o.Flags = OFN_NOCHANGEDIR | (salva ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
	if (!(salva ? GetSaveFileNameA(&o) : GetOpenFileNameA(&o))) return "";
	return nome;
}

static void importa_json(HWND w)
{
	std::string nome = scegli_file(w, false);
	if (nome.empty()) return;
	FILE* f = fopen(nome.c_str(), "rb");
	if (!f) { MessageBoxA(w, "Cannot open the file.", "Import JSON bank", MB_ICONERROR); return; }
	std::string testo;
	char b[4096];
	for (size_t n; (n = fread(b, 1, sizeof b, f)) > 0;) testo.append(b, n);
	fclose(f);
	std::string errore;
	int n = banco_json_importa(testo, psynth.memorie, errore);
	if (n < 0) { MessageBoxA(w, ("Not imported: " + errore).c_str(), "Import JSON bank", MB_ICONERROR); return; }
	memorie_cambiate();
	MessageBoxA(w, (std::to_string(n) + " patches imported (the others are unchanged).").c_str(), "Import JSON bank", MB_ICONINFORMATION);
}

static void esporta_json(HWND w)
{
	std::string nome = scegli_file(w, true);
	if (nome.empty()) return;
	std::string testo = banco_json_esporta(psynth.memorie, "PSYNTH-60 memories");
	FILE* f = fopen(nome.c_str(), "wb");
	bool ok = f && fwrite(testo.data(), 1, testo.size(), f) == testo.size();
	if (f) fclose(f);
	MessageBoxA(w, ok ? "64 patches exported." : "Cannot write the file.", "Export JSON bank", ok ? MB_ICONINFORMATION : MB_ICONERROR);
}

// reset di fabbrica: si sceglie che cosa (i 64 suoni, le 8 song o tutto), poi si conferma. Le song le riporta il
// core 0 (comando SC_FABBRICA: si fermano anche se suonano); le impostazioni di SETUP restano
enum { RESET_SUONI = 1, RESET_SONG, RESET_TUTTO };
static void reset_fabbrica(HWND w, int cosa)
{
	static const char* const DOMANDA[4] = { "",
		"Restore the 64 memories to the factory patches?\nYour saved patches will be lost.",
		"Restore the 8 songs to the factory songs?\nYour recorded songs will be lost.",
		"Restore the 64 patches AND the 8 songs to factory?\nYour saved patches and songs will be lost." };
	if (cosa < RESET_SUONI || cosa > RESET_TUTTO) return;
	if (MessageBoxA(w, DOMANDA[cosa], "Factory reset", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return;
	if (cosa != RESET_SONG) { memorie_fabbrica(psynth.memorie); memorie_cambiate(); }
	if (cosa != RESET_SUONI) psynth_comando_seq(psynth, SC_FABBRICA, 0);	// il file si riscrive da solo
}

// il menu della scelta (Ctrl+R e la voce del menu): sotto il pulsante con le tre stanghette
static void menu_reset(HWND w)
{
	HMENU m = CreatePopupMenu();
	AppendMenuA(m, MF_STRING, RESET_SUONI, "Factory reset: patches...");
	AppendMenuA(m, MF_STRING, RESET_SONG, "Factory reset: songs...");
	AppendMenuA(m, MF_STRING, RESET_TUTTO, "Factory reset: everything...");
	POINT p = { 960, 62 };
	ClientToScreen(w, &p);
	int cosa = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTALIGN | TPM_TOPALIGN | TPM_NONOTIFY, p.x, p.y, 0, w, nullptr);
	DestroyMenu(m);
	reset_fabbrica(w, cosa);
}

static void scrivi_memorie()
{
	static uint8_t b[MEMORIE_BYTE];
	memorie_scrivi(psynth.memorie, b);
	FILE* f = fopen(FILE_MEMORIE, "wb");
	if (f) { fwrite(b, 1, sizeof b, f); fclose(f); }
}

// song del sequencer su file (sequencer.h): lette all'avvio, riscritte quando cambiano, con in fondo le
// impostazioni di SETUP (metronomo, volume del click, clock, REPL / OVER): anche loro si salvano da sole. Il file
// del mini sequencer (pattern.psq, 8 pattern) si legge solo se song.psq non c'e' ancora: diventa la song 1.
static const char* const FILE_PATTERN = "song.psq";
static const char* const FILE_PATTERN_VECCHIO = "pattern.psq";
static uint8_t pattern_scritti[SEQ_BYTE];

static void leggi_pattern()
{
	static uint8_t b[SEQ_BYTE];
	FILE* f = fopen(FILE_PATTERN, "rb");
	if (!f) f = fopen(FILE_PATTERN_VECCHIO, "rb");
	if (f) { size_t n = fread(b, 1, sizeof b, f); fclose(f); seq_leggi(psynth.seq, b, (uint32_t)n); }
	seq_scrivi(psynth.seq, pattern_scritti);
	// suoni e volumi delle tracce allo strumento; il pannello mostra il suono della traccia scelta
	psynth_comando_seq(psynth, SC_ANNUNCIA, 0);
	pannello.numero_suono = seq_song(psynth.seq).traccia[psynth.seq.scelta].suono % NUM_SUONI;
	pannello.suono = psynth.memorie.m[pannello.numero_suono].s;
	pannello.modo_rec = psynth.seq.sostituisci ? REC_SOSTITUISCI : REC_SOVRAINCIDI;	// REPL / OVER salvato nel file
}

static void scrivi_pattern_se_cambiati()
{
	if (psynth.seq.rec != REC_NO) return;				// a registrazione finita
	static uint8_t b[SEQ_BYTE];
	seq_scrivi(psynth.seq, b);							// (letti dal core 1 mentre il core 0 puo' scrivere:
	if (!memcmp(b, pattern_scritti, SEQ_BYTE)) return;	//  al giro dopo si riscrive giusto)
	FILE* f = fopen(FILE_PATTERN, "wb");
	if (f) { fwrite(b, 1, sizeof b, f); fclose(f); memcpy(pattern_scritti, b, SEQ_BYTE); }
}

static void midi_arrivato(uint8_t st, uint8_t d1, uint8_t d2)
{
	if (st >= 0xF8) { da_fuori(st, 0, 0); return; }		// clock MIDI: al sequencer, senza far lampeggiare il LED
	messaggi_midi++;
	ms_ultimo_midi = GetTickCount();
	snprintf(ultimi_midi[pos_ultimi], sizeof ultimi_midi[0], "%02X %3d %3d", st, d1, d2);
	pos_ultimi = (pos_ultimi + 1) % 8;
	if ((st & 0xF0) == 0xB0 && d1 >= 70 && d1 <= 77) {		// manopola della MPK = encoder
		int k = d1 - 70;
		int passi = manopola_passi(manopole[k], d2);
		if (passi) gira(k, passi);
		return;
	}
	if (st == 0xB9 && d1 >= 16 && d1 <= 31) {				// pad della MPK in modo CC, canale 10
		int k = (d1 - 16) % NUM_TASTI;
		pannello_banco(pannello, d1 >= 24);						// banco dei pad della MPK = BANK A/B
		if (d2 > 0) premi_tasto(k);								// premuto (rilasciato = valore 0)
		else pannello_tasto_su(pannello, k, GetTickCount());
		return;
	}
	da_fuori(st, d1, d2);
}

static void CALLBACK ricevi_midi(HMIDIIN, UINT msg, DWORD_PTR, DWORD_PTR p1, DWORD_PTR)
{
	if (msg != MIM_DATA) return;
	uint8_t st = p1 & 0xFF;
	if (st < 0x80 || (st >= 0xF0 && st != 0xF8 && st != 0xFA && st != 0xFB && st != 0xFC)) return;	// di sistema: solo il clock
	PostMessage(finestra_pannello, WM_MIDI, (WPARAM)p1, 0);	// al "core 1"
}

static void apri_midi()
{
	for (Manopola& m : manopole) m = Manopola();
	UINT n = midiInGetNumDevs();
	int scelto = -1;
	for (UINT i = 0; i < n; i++) {
		MIDIINCAPSA c;
		if (midiInGetDevCapsA(i, &c, sizeof c) != MMSYSERR_NOERROR) continue;
		if (scelto < 0 || strstr(c.szPname, "MPK")) { scelto = (int)i; nome_midi = c.szPname; }
	}
	if (scelto < 0) { nome_midi = "no MIDI keyboard"; return; }
	if (midiInOpen(&midi_in, (UINT)scelto, (DWORD_PTR)ricevi_midi, 0, CALLBACK_FUNCTION) != MMSYSERR_NOERROR) {
		nome_midi += " (busy: used by another program)";
		midi_in = nullptr;
		return;
	}
	midiInStart(midi_in);
}

// ------------------------------------------------------------------ disegno: strumenti di base
static void riempi_rett(HDC dc, RECT r, COLORREF c) { HBRUSH b = CreateSolidBrush(c); FillRect(dc, &r, b); DeleteObject(b); }
static void bordo(HDC dc, RECT r, COLORREF c) { HBRUSH b = CreateSolidBrush(c); FrameRect(dc, &r, b); DeleteObject(b); }
static void testo(HDC dc, int x, int y, const char* s, COLORREF c, HFONT f, UINT allinea = TA_LEFT)
{
	SelectObject(dc, f); SetTextColor(dc, c); SetTextAlign(dc, allinea);
	TextOutA(dc, x, y, s, (int)strlen(s));
	SetTextAlign(dc, TA_LEFT);
}
static void cerchio(HDC dc, int cx, int cy, int r, COLORREF pieno, COLORREF linea)
{
	HBRUSH b = CreateSolidBrush(pieno); HPEN p = CreatePen(PS_SOLID, 1, linea);
	HGDIOBJ vb = SelectObject(dc, b), vp = SelectObject(dc, p);
	Ellipse(dc, cx - r, cy - r, cx + r + 1, cy + r + 1);
	SelectObject(dc, vb); SelectObject(dc, vp); DeleteObject(b); DeleteObject(p);
}
static void linea(HDC dc, int x0, int y0, int x1, int y1, COLORREF c, int spessore)
{
	HPEN p = CreatePen(PS_SOLID, spessore, c); HGDIOBJ v = SelectObject(dc, p);
	MoveToEx(dc, x0, y0, nullptr); LineTo(dc, x1, y1);
	SelectObject(dc, v); DeleteObject(p);
}
static HFONT font(int altezza, int peso, const char* nome)
{
	return CreateFontA(altezza, 0, 0, 0, peso, 0, 0, 0, ANSI_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, nome);
}

// ------------------------------------------------------------------ il pannello
// Come lo strumento vero: in alto le strisce PetraBit (rosso, bianco, blu, rosso) e il nome; a sinistra il
// display, a destra gli 8 encoder (2 x 4, ogni riga all'altezza della sua riga di caselle), sotto gli
// 8 pulsanti con il LED (acceso = pagina in uso), poi la tastiera.
static const int LARGHEZZA = 1000, ALTEZZA = 655;
static const int TFT_X = 66, TFT_Y = 88, TFT_SCALA = 1;		// display 320x240 a pixel veri (1:1)
static const int ENC_X0 = 493, ENC_DX = 133, ENC_Y0 = 190, ENC_DY = 100, ENC_R = 28;
static const int TASTI_Y = 432, TASTO_L = 50;					// centro dei pulsanti
static double angolo_encoder[NUM_ENCODER];						// solo per disegnarli: girano davvero
static const int TASTO_AB = NUM_TASTI;							// il pulsante BANK A/B, a destra degli 8
static DWORD ms_tasto[NUM_TASTI + 1];							// ultimo clic su un pulsante (si vede premuto)
static const int NOTA_BASSA = 36, NOTA_ALTA = 96;
static RECT r_tastiera = { 40, 522, 960, 645 };
static int nota_mouse = -1, tasto_mouse = -1;
static int encoder_preso = -1, trascinato = 0, y_preso = 0, resto_trascinamento = 0;
static const char* const SCRITTE_TASTI[NUM_TASTI] = { "PLAY", "OSCILLATOR", "FILTERS", "FILTER ENV", "AMP ENV", "LFO", "MODE", "ENTER / SAVE" };

static POINT centro_encoder(int e) { return { ENC_X0 + (e % 4) * ENC_DX, ENC_Y0 + (e / 4) * ENC_DY }; }
static POINT centro_tasto(int t) { return t == TASTO_AB ? POINT{ 912, TASTI_Y } : POINT{ 40 + (2 * t + 1) * 830 / 16, TASTI_Y }; }

static int encoder_nel_punto(int x, int y)
{
	for (int e = 0; e < NUM_ENCODER; e++) {
		POINT c = centro_encoder(e);
		if ((x - c.x) * (x - c.x) + (y - c.y) * (y - c.y) <= (ENC_R + 6) * (ENC_R + 6)) return e;
	}
	return -1;
}

static int tasto_nel_punto(int x, int y)
{
	for (int t = 0; t <= TASTO_AB; t++) {
		POINT c = centro_tasto(t);
		if (abs(x - c.x) <= TASTO_L / 2 + 4 && abs(y - c.y) <= TASTO_L / 2 + 4) return t;
	}
	return -1;
}

static void premi_tasto(int t)
{
	if (t < 0) return;
	ms_tasto[t] = GetTickCount();
	if (t == TASTO_AB) pannello_ab(pannello);
	else pannello_tasto(pannello, t, ms_tasto[t]);
}

static void gira(int e, int passi)
{
	if (e < 0 || passi == 0) return;
	angolo_encoder[e] += passi * (2 * 3.14159265 / 24);		// 24 scatti al giro, come un encoder comune
	pannello_encoder(pannello, e, passi, GetTickCount());
}

static bool nera(int n) { int k = n % 12; return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; }

static RECT rett_tasto(int n)
{
	int bianchi = 0;
	for (int k = NOTA_BASSA; k <= NOTA_ALTA; k++) if (!nera(k)) bianchi++;
	double lb = (double)(r_tastiera.right - r_tastiera.left) / bianchi;
	int pos = 0;
	for (int k = NOTA_BASSA; k < n; k++) if (!nera(k)) pos++;
	RECT r;
	if (!nera(n)) {
		r.left = r_tastiera.left + (int)(pos * lb); r.right = r_tastiera.left + (int)((pos + 1) * lb);
		r.top = r_tastiera.top; r.bottom = r_tastiera.bottom;
	} else {
		int c = r_tastiera.left + (int)(pos * lb);
		r.left = c - (int)(lb * 0.32); r.right = c + (int)(lb * 0.32);
		r.top = r_tastiera.top; r.bottom = r_tastiera.top + (r_tastiera.bottom - r_tastiera.top) * 62 / 100;
	}
	return r;
}

static int nota_nel_punto(int x, int y)
{
	for (int pass = 0; pass < 2; pass++)
		for (int n = NOTA_BASSA; n <= NOTA_ALTA; n++) {
			if (nera(n) != (pass == 0)) continue;
			RECT r = rett_tasto(n);
			if (x >= r.left && x < r.right && y >= r.top && y < r.bottom) return n;
		}
	return -1;
}

static void led(HDC dc, int x, int y, bool acceso, COLORREF colore, const char* etichetta, HFONT f)
{
	cerchio(dc, x, y, 7, acceso ? colore : RGB(50, 45, 45), RGB(20, 20, 20));
	if (acceso) cerchio(dc, x - 2, y - 2, 2, RGB(255, 255, 230), RGB(255, 255, 230));
	testo(dc, x, y + 12, etichetta, RGB(170, 170, 175), f, TA_CENTER);
}

// un colore della tavolozza del display, per i LED e le scritte del pannello
static COLORREF colore_tavolozza(uint8_t i)
{
	uint32_t c = TAVOLOZZA[i], r5 = c >> 11, g6 = (c >> 5) & 63, b5 = c & 31;
	return RGB(r5 << 3 | r5 >> 2, g6 << 2 | g6 >> 4, b5 << 3 | b5 >> 2);
}

// riquadro di una sezione del pannello: piu' scuro, con il bordo azzurro-grigio
static void sezione(HDC dc, RECT r)
{
	riempi_rett(dc, r, RGB(30, 31, 35));
	bordo(dc, r, RGB(78, 104, 128));
	bordo(dc, { r.left + 1, r.top + 1, r.right - 1, r.bottom - 1 }, RGB(18, 18, 20));
}

// pulsante del menu (tre stanghette) in alto a destra, alla fine delle strisce: import/export JSON, reset
static const RECT MENU_RETT = { 922, 30, 960, 60 };
enum { MENU_IMPORTA = 1, MENU_ESPORTA, MENU_RESET, MENU_TECNICA, MENU_REGISTRA };

static void disegna_pannello(HDC dc)
{
	static HFONT logo = font(46, FW_HEAVY, "Segoe UI"), sotto = font(13, FW_SEMIBOLD, "Segoe UI");
	static HFONT marchio = font(24, FW_BOLD, "Segoe UI");
	static HFONT etich = font(14, FW_BOLD, "Segoe UI"), piccolo = font(15, FW_NORMAL, "Consolas");
	static HFONT scritta_enc = font(14, FW_BOLD, "Segoe UI");
	SetBkMode(dc, TRANSPARENT);
	DWORD ora = GetTickCount();
	RECT cornice = { TFT_X - 8, TFT_Y - 8, TFT_X + DISPLAY_L * TFT_SCALA + 8, TFT_Y + DISPLAY_A * TFT_SCALA + 8 };

	// parti fisse (corpo, strisce, nome, sezioni, cornice del display): disegnate una volta sola
	static HDC sfondo = nullptr;
	if (!sfondo) {
		sfondo = CreateCompatibleDC(dc);
		SelectObject(sfondo, CreateCompatibleBitmap(dc, LARGHEZZA, ALTEZZA));
		SetBkMode(sfondo, TRANSPARENT);
		riempi_rett(sfondo, { 0, 0, LARGHEZZA, ALTEZZA }, RGB(20, 20, 24));
		RECT corpo = { 20, 20, LARGHEZZA - 20, 492 };
		riempi_rett(sfondo, corpo, RGB(44, 45, 50));
		for (int y = corpo.top; y < corpo.bottom; y += 2)					// lamiera verniciata, appena rigata
			linea(sfondo, corpo.left, y, corpo.right, y, (y / 2) % 2 ? RGB(46, 47, 52) : RGB(42, 43, 48), 1);
		bordo(sfondo, corpo, RGB(12, 12, 14));
		// strisce PetraBit: rosso, bianco, blu, rosso
		const COLORREF strisce[4] = { RGB(206, 32, 41), RGB(238, 238, 240), RGB(28, 72, 168), RGB(206, 32, 41) };
		for (int k = 0; k < 4; k++) riempi_rett(sfondo, { 40, 34 + k * 7, MENU_RETT.left - 12, 34 + k * 7 + 3 }, strisce[k]);
		// pulsante del menu: tre stanghette chiare su un tasto scuro
		riempi_rett(sfondo, MENU_RETT, RGB(30, 31, 36));
		bordo(sfondo, MENU_RETT, RGB(90, 92, 98));
		for (int k = 0; k < 3; k++)
			riempi_rett(sfondo, { MENU_RETT.left + 10, MENU_RETT.top + 8 + k * 6, MENU_RETT.right - 10, MENU_RETT.top + 8 + k * 6 + 3 }, RGB(220, 220, 226));
		sezione(sfondo, { 40, 66, 412, 372 });								// display
		sezione(sfondo, { 426, 66, 960, 372 });								// nome, LED, encoder
		sezione(sfondo, { 40, 384, 960, 482 });								// pulsanti
		testo(sfondo, 944, 72, "PSYNTH-60", RGB(236, 236, 240), logo, TA_RIGHT);
		{	// marchio piu' piccolo prima del nome, come il logo di petrabit.pages.dev: "Petra" bianco, "Bit" arancione
			SelectObject(sfondo, logo);
			SIZE sp; GetTextExtentPoint32A(sfondo, "PSYNTH-60", 9, &sp);
			TEXTMETRICA tm; GetTextMetricsA(sfondo, &tm);
			int base = 72 + tm.tmAscent, x = 944 - sp.cx - 14;
			SelectObject(sfondo, marchio);
			SIZE sb; GetTextExtentPoint32A(sfondo, "Bit", 3, &sb);
			testo(sfondo, x, base, "Bit", RGB(255, 90, 54), marchio, TA_RIGHT | TA_BASELINE);
			testo(sfondo, x - sb.cx, base, "Petra", RGB(242, 242, 242), marchio, TA_RIGHT | TA_BASELINE);
		}
		testo(sfondo, 942, 120, "POLYPHONIC SYNTHESIZER  -  16 VOICES", RGB(170, 172, 180), sotto, TA_RIGHT);
		riempi_rett(sfondo, cornice, RGB(8, 8, 10));
		bordo(sfondo, cornice, RGB(90, 92, 98));
	}
	BitBlt(dc, 0, 0, LARGHEZZA, ALTEZZA, sfondo, 0, 0, SRCCOPY);

	// LED: acceso, MIDI (lampeggia con i messaggi), satura (ultimo secondo), registrazione
	static uint32_t saturazioni_prima = 0, ms_saturazione = 0;
	if (psynth.strumento.saturazioni != saturazioni_prima) { saturazioni_prima = psynth.strumento.saturazioni; ms_saturazione = ora; }
	led(dc, 452, 90, true, RGB(60, 220, 80), "POWER", etich);
	led(dc, 512, 90, ora - ms_ultimo_midi < 80, RGB(240, 200, 40), "MIDI", etich);
	led(dc, 572, 90, ora - ms_saturazione < 1000 && ms_saturazione, RGB(240, 50, 40), "CLIP", etich);
	led(dc, 632, 90, registra && (ora / 500) % 2, RGB(240, 50, 40), "REC", etich);

	// display: le righe passano per la stessa conversione in RGB565 del Pico, poi in RGB a 8 bit, ingrandite
	static uint32_t tft[DISPLAY_A * TFT_SCALA][DISPLAY_L * TFT_SCALA];
	uint16_t riga[DISPLAY_L];
	for (int y = 0; y < DISPLAY_A; y++) {
		display_riga_rgb565(pannello.display, y, riga);
		for (int x = 0; x < DISPLAY_L; x++) {
			uint32_t c = riga[x], r5 = c >> 11, g6 = (c >> 5) & 63, b5 = c & 31;
			uint32_t rgb = ((r5 << 3 | r5 >> 2) << 16) | ((g6 << 2 | g6 >> 4) << 8) | (b5 << 3 | b5 >> 2);
			for (int j = 0; j < TFT_SCALA; j++)
				for (int i = 0; i < TFT_SCALA; i++) tft[y * TFT_SCALA + j][x * TFT_SCALA + i] = rgb;
		}
	}
	BITMAPINFO bi{}; bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = DISPLAY_L * TFT_SCALA;
	bi.bmiHeader.biHeight = -DISPLAY_A * TFT_SCALA; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
	SetDIBitsToDevice(dc, TFT_X, TFT_Y, DISPLAY_L * TFT_SCALA, DISPLAY_A * TFT_SCALA, 0, 0, 0, DISPLAY_A * TFT_SCALA, tft, &bi, DIB_RGB_COLORS);

	// encoder 2 x 4: manopola zigrinata con indice che gira davvero; sotto la scritta della casella
	const COLORREF colore_pagina = colore_tavolozza(COLORE_PAGINA[pannello.pagina][0]);
	for (int e = 0; e < NUM_ENCODER; e++) {
		POINT c = centro_encoder(e);
		bool vuoto = pannello_casella(pannello, e) == CASELLA_VUOTA;
		bool attivo = pannello.toccato == e && ora - pannello.ms_toccato < 2000;
		for (int k = 0; k <= 10; k++) {												// scala attorno alla manopola
			double a = (135 + k * 27) * 3.14159265 / 180;
			linea(dc, c.x + (int)(cos(a) * (ENC_R + 7)), c.y + (int)(sin(a) * (ENC_R + 7)),
				  c.x + (int)(cos(a) * (ENC_R + 11)), c.y + (int)(sin(a) * (ENC_R + 11)), RGB(150, 152, 158), 1);
		}
		cerchio(dc, c.x + 3, c.y + 4, ENC_R + 3, RGB(22, 22, 25), RGB(22, 22, 25));		// ombra
		cerchio(dc, c.x, c.y, ENC_R + 3, RGB(28, 28, 31), RGB(10, 10, 10));				// ghiera
		static HPEN zigrinatura = CreatePen(PS_SOLID, 2, RGB(14, 14, 16));
		HGDIOBJ vp = SelectObject(dc, zigrinatura);
		for (int k = 0; k < 24; k++) {													// zigrinatura
			double a = k * 2 * 3.14159265 / 24 + angolo_encoder[e];
			MoveToEx(dc, c.x + (int)(cos(a) * (ENC_R - 2)), c.y + (int)(sin(a) * (ENC_R - 2)), nullptr);
			LineTo(dc, c.x + (int)(cos(a) * (ENC_R + 2)), c.y + (int)(sin(a) * (ENC_R + 2)));
		}
		SelectObject(dc, vp);
		cerchio(dc, c.x, c.y, ENC_R - 5, attivo ? RGB(72, 72, 78) : RGB(52, 52, 57), RGB(18, 18, 20));
		double a = angolo_encoder[e] - 3.14159265 / 2;
		linea(dc, c.x + (int)(cos(a) * 6), c.y + (int)(sin(a) * 6),
			  c.x + (int)(cos(a) * (ENC_R - 8)), c.y + (int)(sin(a) * (ENC_R - 8)), vuoto ? RGB(110, 110, 110) : RGB(236, 236, 240), 3);
		char nome[24]; snprintf(nome, sizeof nome, "E%d  %s", e + 1, pannello_nome_casella(pannello, e));
		testo(dc, c.x, c.y + ENC_R + 10, nome, vuoto ? RGB(110, 112, 118) : (attivo ? colore_pagina : RGB(215, 215, 220)), scritta_enc, TA_CENTER);
	}
	if (!audio.errore.empty()) testo(dc, 440, 352, audio.errore.c_str(), RGB(255, 90, 90), piccolo);

	// 8 pulsanti: LED del colore della pagina (acceso = pagina in uso; ENTER acceso in SALVA), tasto quadrato;
	// in BANK B i pad 1-6 sono le tracce: LED verde = suona, giallo lampeggiante = in coda, rosso = registra,
	// grigio = ha note; pad 7 MIX e 8 SETUP: LED bianco = pagina aperta. Ultimo a destra il pulsante A/B (LED
	// verde = BANK B)
	for (int t = 0; t <= TASTO_AB; t++) {
		POINT c = centro_tasto(t);
		bool acceso = pannello.pagina == t || (t == TASTO_ENTER && pannello.pagina == PAG_SALVA);
		bool premuto = ora - ms_tasto[t] < 150 || tasto_mouse == t || (pannello.banco_b && pannello.pad_giu == t);
		COLORREF col = t == TASTO_AB ? colore_tavolozza(C_VERDE) : colore_tavolozza(COLORE_PAGINA[t == TASTO_ENTER ? PAG_SALVA : t][0]);
		if (t == TASTO_AB) acceso = pannello.banco_b;
		else if (pannello.banco_b) {
			static const uint8_t COL_PAD[6] = { C_NERO, C_SPENTO, C_GIALLO, C_VERDE, C_ROSSO, C_BIANCO };
			int st = pannello_stato_pad(pannello, t);
			acceso = st > 0 && !(st == 2 && (ora / 250) % 2);
			col = colore_tavolozza(COL_PAD[st]);
		}
		cerchio(dc, c.x, c.y - TASTO_L / 2 - 14, 6, acceso ? col : RGB(48, 44, 44), RGB(10, 10, 10));
		if (acceso) cerchio(dc, c.x - 2, c.y - TASTO_L / 2 - 16, 2, RGB(255, 255, 235), RGB(255, 255, 235));
		int s = premuto ? 2 : 0;
		RECT ombra = { c.x - TASTO_L / 2 + 3, c.y - TASTO_L / 2 + 4, c.x + TASTO_L / 2 + 3, c.y + TASTO_L / 2 + 4 };
		RECT r = { c.x - TASTO_L / 2 + s, c.y - TASTO_L / 2 + s, c.x + TASTO_L / 2 + s, c.y + TASTO_L / 2 + s };
		riempi_rett(dc, ombra, RGB(16, 16, 18));
		riempi_rett(dc, r, RGB(14, 14, 16));
		riempi_rett(dc, { r.left + 4, r.top + 4, r.right - 4, r.bottom - 4 }, premuto ? RGB(46, 46, 50) : RGB(36, 36, 40));
		bordo(dc, { r.left + 4, r.top + 4, r.right - 4, r.bottom - 4 }, RGB(64, 64, 70));
		char scritta[32];
		if (t == TASTO_AB) snprintf(scritta, sizeof scritta, "BANK %s", pannello.banco_b ? "B" : "A");
		else if (pannello.banco_b && t == PAD_MIX) snprintf(scritta, sizeof scritta, "7  MIX");
		else if (pannello.banco_b && t == PAD_SETUP) snprintf(scritta, sizeof scritta, "8  SETUP");
		else if (pannello.banco_b) snprintf(scritta, sizeof scritta, "TRACK %d", t + 1);
		else snprintf(scritta, sizeof scritta, "%d  %s", t + 1, SCRITTE_TASTI[t]);
		testo(dc, c.x, c.y + TASTO_L / 2 + 6, scritta, acceso ? col : RGB(200, 200, 206), etich, TA_CENTER);
	}

	// tastiera MIDI sotto lo strumento (niente scritte di aiuto sopra: utente, 18/12/2026)
	const Strumento& s = psynth.strumento;
	int stato_nota[128] = {};
	for (int i = 0; i < NUM_VOCI; i++) {
		const Voce& v = s.voci[i];
		if (!voce_attiva(v) || v.nota < 0 || v.nota > 127) continue;
		int st = (s.premuta[i] || s.tenuta[i]) ? 2 : 1;
		if (st > stato_nota[v.nota]) stato_nota[v.nota] = st;
	}
	for (int pass = 0; pass < 2; pass++)
		for (int n = NOTA_BASSA; n <= NOTA_ALTA; n++) {
			if (nera(n) != (pass == 1)) continue;
			RECT r = rett_tasto(n);
			COLORREF c = nera(n) ? RGB(20, 20, 20) : RGB(235, 235, 230);
			if (stato_nota[n] == 2) c = RGB(235, 120, 40);
			else if (stato_nota[n] == 1) c = nera(n) ? RGB(110, 60, 30) : RGB(240, 190, 150);
			riempi_rett(dc, r, c);
			bordo(dc, r, RGB(60, 60, 60));
			if (n % 12 == 0) { char nb[8]; snprintf(nb, sizeof nb, "C%d", n / 12 - 1); testo(dc, r.left + 4, r.bottom - 18, nb, RGB(120, 120, 120), piccolo); }
		}
}

// ------------------------------------------------------------------ finestra tecnica
static void disegna_tecnica(HDC dc)
{
	static HFONT medio = font(18, FW_SEMIBOLD, "Segoe UI"), piccolo = font(15, FW_NORMAL, "Consolas");
	SetBkMode(dc, TRANSPARENT);
	riempi_rett(dc, { 0, 0, 640, 420 }, RGB(28, 28, 32));
	const Strumento& s = psynth.strumento;
	testo(dc, 20, 12, "VOICES (brightness = envelope level)", RGB(160, 160, 170), medio);
	for (int i = 0; i < NUM_VOCI; i++) {
		const Voce& v = s.voci[i];
		int liv = voce_attiva(v) ? (int)((int64_t)(v.env.livello > v.porta.livello ? v.env.livello : v.porta.livello) * 255 / ENV_UNO) : 0;
		if (liv > 255) liv = 255;
		RECT r = { 20 + i * 37, 40, 20 + i * 37 + 30, 70 };
		riempi_rett(dc, r, RGB(40 + liv * 215 / 255, 40 + liv * 120 / 255, 40));
		bordo(dc, r, RGB(80, 80, 90));
		if (voce_attiva(v)) { char n[8]; snprintf(n, sizeof n, "%d", v.nota); testo(dc, r.left + 15, 74, n, RGB(170, 170, 170), piccolo, TA_CENTER); }
	}
	char b[200];
	int y = 105;
	auto riga = [&](const char* t, bool allarme) { testo(dc, 20, y, t, allarme ? RGB(255, 100, 90) : RGB(205, 205, 210), piccolo); y += 19; };
	snprintf(b, sizeof b, "audio dropouts    %u", (unsigned)audio.buchi); riga(b, audio.buchi > 0);
	snprintf(b, sizeof b, "clipped samples   %u", (unsigned)s.saturazioni); riga(b, s.saturazioni > 0);
	snprintf(b, sizeof b, "stolen notes      %u", (unsigned)s.note_rubate); riga(b, false);
	snprintf(b, sizeof b, "lost messages     %u", (unsigned)psynth.coda.persi); riga(b, psynth.coda.persi > 0);
	snprintf(b, sizeof b, "active voices     %d / %d", strumento_voci_attive(s), NUM_VOCI); riga(b, false);
	snprintf(b, sizeof b, "PC load           %.1f%%  (indicative: not the Pico)", carico_pc_x10 / 10.0); riga(b, false);
	snprintf(b, sizeof b, "output            %s, buffer %d samples (%.0f ms), period %.0f ms", audio.uscita.c_str(),
			 audio.buffer_campioni, audio.buffer_campioni * 1000.0 / FREQ_CAMPIONAMENTO, audio.periodo_campioni * 1000.0 / FREQ_CAMPIONAMENTO); riga(b, false);
	snprintf(b, sizeof b, "samples given %llu, played %llu", (unsigned long long)audio.campioni_dati, (unsigned long long)audio.campioni_suonati); riga(b, false);
	snprintf(b, sizeof b, "pitch bend %+d/256 semitone  modulation %d  pedal %s  volume %d", s.parti[0].bend, s.parti[0].modulazione, s.parti[0].pedale ? "down" : "up", s.volume); riga(b, false);
	snprintf(b, sizeof b, "patch %d (%s)  page %d", psynth.suono + 1, psynth.memorie.m[psynth.suono].nome, pannello.pagina + 1); riga(b, false);
	if (!ultimo_file.empty()) { snprintf(b, sizeof b, "recording: %s", ultimo_file.c_str()); riga(b, false); }
	y += 6;
	snprintf(b, sizeof b, "MIDI: %s, %u messages. Knobs K1-K8 (CC 70-77; A absolute, R relative):", nome_midi.c_str(), messaggi_midi); riga(b, false);
	char m[120] = "  ";
	static const char* modi[4] = { "?", "A", "R", "R64" };
	for (int k = 0; k < 8; k++) { char x[16]; snprintf(x, sizeof x, " %d%s", manopole[k].ultimo, modi[manopole[k].modo]); strcat(m, x); }
	riga(m, false);
	riga("last messages (status d1 d2):", false);
	for (int k = 0; k < 8; k++) {
		const char* u = ultimi_midi[(pos_ultimi + 7 - k) % 8];
		if (u[0]) testo(dc, 40 + (k % 4) * 140, y + (k / 4) * 19, u, RGB(170, 170, 180), piccolo);
	}
}

// ------------------------------------------------------------------ registrazione
static void scrivi_registrazione()
{
	std::vector<int16_t> dati;
	{
		std::lock_guard<std::mutex> g(registrazione_m);
		if (!registrazione_da_scrivere) return;
		dati.swap(registrazione_pronta);
		registrazione_da_scrivere = false;
	}
	if (dati.empty()) return;
	CreateDirectoryA("registrazioni", nullptr);
	SYSTEMTIME t; GetLocalTime(&t);
	char nome[128];
	snprintf(nome, sizeof nome, "registrazioni/psynth_%04d%02d%02d_%02d%02d%02d.wav", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
	if (scrivi_wav(nome, dati, 2, FREQ_CAMPIONAMENTO)) ultimo_file = nome;
}

static void cambia_registrazione()
{
	if (registra) { registra = false; salva_richiesta = true; }
	else registra = true;
}

// ------------------------------------------------------------------ finestre
static int nota_da_tasto(WPARAM k)
{
	static const char basso[] = "ZSXDCVGBHNJM", alto[] = "Q2W3ER5T6Y7U";
	for (int i = 0; i < 12; i++) {
		if ((int)k == basso[i]) return 48 + i;
		if ((int)k == alto[i]) return 60 + i;
	}
	if (k == VK_OEM_COMMA) return 60;
	if (k == 'I') return 72;
	return -1;
}

// disegna in un'immagine di lavoro (una per finestra, creata la prima volta) e la copia sulla finestra
static void dipingi(HWND w, int l, int a, void (*f)(HDC), HDC& mem)
{
	PAINTSTRUCT ps;
	HDC dc = BeginPaint(w, &ps);
	if (!mem) { mem = CreateCompatibleDC(dc); SelectObject(mem, CreateCompatibleBitmap(dc, l, a)); }
	f(mem);
	BitBlt(dc, 0, 0, l, a, mem, 0, 0, SRCCOPY);
	EndPaint(w, &ps);
}

// "firma" di quello che si vede sul pannello: si ridisegna solo quando cambia
static uint64_t firma_pannello()
{
	uint64_t h = 1469598103934665603ull;
	auto mescola = [&](const void* p, size_t n) { for (size_t i = 0; i < n; i++) { h ^= ((const uint8_t*)p)[i]; h *= 1099511628211ull; } };
	mescola(pannello.display.mem, sizeof pannello.display.mem);
	mescola(angolo_encoder, sizeof angolo_encoder);
	DWORD ora = GetTickCount();
	bool led[4] = { ora - ms_ultimo_midi < 80, psynth.strumento.saturazioni != 0, (bool)registra, registra && (ora / 500) % 2 };
	mescola(led, sizeof led);
	uint32_t sat = psynth.strumento.saturazioni; mescola(&sat, sizeof sat);
	for (int i = 0; i < NUM_VOCI; i++) {
		const Voce& v = psynth.strumento.voci[i];
		int stato[3] = { voce_attiva(v), v.nota, psynth.strumento.premuta[i] || psynth.strumento.tenuta[i] };
		mescola(stato, sizeof stato);
	}
	int toccato = pannello.toccato >= 0 && ora - pannello.ms_toccato < 2000 ? pannello.toccato : -1;
	mescola(&toccato, sizeof toccato);
	int stato_tasti[2 * NUM_TASTI + 4] = { pannello.pagina, pannello.banco_b, pannello.pad_giu, (int)(ora / 250) % 2 };
	for (int t = 0; t <= TASTO_AB; t++) stato_tasti[t + 3] = ora - ms_tasto[t] < 150 || tasto_mouse == t;
	for (int t = 0; t < NUM_TASTI; t++) stato_tasti[t + 4 + NUM_TASTI] = pannello_stato_pad(pannello, t);
	mescola(stato_tasti, sizeof stato_tasti);
	mescola(nome_midi.data(), nome_midi.size());
	return h;
}

static bool tasto(HWND w, WPARAM wp, LPARAM lp, bool giu)
{
	if (giu && (lp & (1 << 30))) return true;			// ripetizione automatica: ignorata
	if (giu) {
		if (wp == VK_F12) { DestroyWindow(finestra_pannello); return true; }
		if (wp == VK_PRIOR || wp == VK_NEXT) {				// Pag su / Pag giu' = suono dopo / prima
			int n = (pannello.numero_suono + (wp == VK_PRIOR ? 1 : NUM_SUONI - 1)) % NUM_SUONI;
			da_fuori(0xC0, (uint8_t)n, 0);
			return true;
		}
		if (wp >= VK_NUMPAD1 && wp < VK_NUMPAD1 + SUONI_PER_BANCO) {		// suono nel banco in uso
			da_fuori(0xC0, (uint8_t)(pannello.numero_suono / SUONI_PER_BANCO * SUONI_PER_BANCO + (wp - VK_NUMPAD1)), 0);
			return true;
		}
		if (wp == VK_F11) { cambia_registrazione(); return true; }
		if (GetKeyState(VK_CONTROL) < 0) {
			if (wp == 'O') { importa_json(finestra_pannello); return true; }
			if (wp == 'S') { esporta_json(finestra_pannello); return true; }
			if (wp == 'R') { menu_reset(finestra_pannello); return true; }
		}
		if (wp >= VK_F1 && wp < VK_F1 + NUM_TASTI) { premi_tasto((int)(wp - VK_F1)); return true; }
		if (wp == VK_F10) { premi_tasto(TASTO_AB); return true; }
		if (wp == VK_F9) {
			ShowWindow(finestra_tecnica, IsWindowVisible(finestra_tecnica) ? SW_HIDE : SW_SHOWNOACTIVATE);
			return true;
		}
	}
	if (!giu && wp >= VK_F1 && wp < VK_F1 + NUM_TASTI) { pannello_tasto_su(pannello, (int)(wp - VK_F1), GetTickCount()); return true; }
	if (!giu && wp == VK_F10) return true;
	int n = nota_da_tasto(wp);
	if (n >= 0) da_fuori(giu ? 0x90 : 0x80, (uint8_t)n, giu ? 100 : 0);
	(void)w;
	return n >= 0;
}

// menu del pulsante con le tre stanghette (le stesse cose dei tasti Ctrl+O, Ctrl+S, Ctrl+R, F9, F11)
static void apri_menu(HWND w)
{
	HMENU m = CreatePopupMenu();
	AppendMenuA(m, MF_STRING, MENU_IMPORTA, "Import JSON bank...\tCtrl+O");
	AppendMenuA(m, MF_STRING, MENU_ESPORTA, "Export JSON bank...\tCtrl+S");
	AppendMenuA(m, MF_SEPARATOR, 0, nullptr);
	AppendMenuA(m, MF_STRING, MENU_RESET, "Factory reset...\tCtrl+R");
	AppendMenuA(m, MF_SEPARATOR, 0, nullptr);
	AppendMenuA(m, MF_STRING | (registra ? MF_CHECKED : 0), MENU_REGISTRA, "Record WAV\tF11");
	AppendMenuA(m, MF_STRING | (IsWindowVisible(finestra_tecnica) ? MF_CHECKED : 0), MENU_TECNICA, "Technical window\tF9");
	POINT p = { MENU_RETT.right, MENU_RETT.bottom + 2 };
	ClientToScreen(w, &p);
	int scelta = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTALIGN | TPM_TOPALIGN | TPM_NONOTIFY, p.x, p.y, 0, w, nullptr);
	DestroyMenu(m);
	switch (scelta) {
	case MENU_IMPORTA: importa_json(w); break;
	case MENU_ESPORTA: esporta_json(w); break;
	case MENU_RESET: menu_reset(w); break;
	case MENU_REGISTRA: cambia_registrazione(); break;
	case MENU_TECNICA: ShowWindow(finestra_tecnica, IsWindowVisible(finestra_tecnica) ? SW_HIDE : SW_SHOWNOACTIVATE); break;
	}
	InvalidateRect(w, nullptr, FALSE);
}

static LRESULT CALLBACK proc_tecnica(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
	switch (m) {
	case WM_PAINT: { static HDC mem = nullptr; dipingi(w, 640, 420, disegna_tecnica, mem); return 0; }
	case WM_ERASEBKGND: return 1;
	case WM_CLOSE: ShowWindow(w, SW_HIDE); return 0;
	case WM_KEYDOWN: case WM_SYSKEYDOWN: tasto(w, wp, lp, true); return 0;
	case WM_KEYUP: case WM_SYSKEYUP: tasto(w, wp, lp, false); return 0;
	}
	return DefWindowProcA(w, m, wp, lp);
}

static LRESULT CALLBACK proc_pannello(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
	switch (m) {
	case WM_PAINT: { static HDC mem = nullptr; dipingi(w, LARGHEZZA, ALTEZZA, disegna_pannello, mem); return 0; }
	case WM_ERASEBKGND: return 1;
	case WM_TIMER:
		pannello_tempo(pannello, GetTickCount());		// pad tenuti
		pannello_disegna(pannello, GetTickCount());		// il core 1 ridisegna il display (~30 volte al secondo)
		scrivi_registrazione();
		if (pannello.salvataggi != salvataggi_scritti) { salvataggi_scritti = pannello.salvataggi; scrivi_memorie(); }
		{
			static int conta = 0;
			if (++conta % 30 == 0) scrivi_pattern_se_cambiati();	// circa una volta al secondo
		}
		{
			static uint64_t firma_prima = 0;
			uint64_t f = firma_pannello();
			if (f != firma_prima) { firma_prima = f; InvalidateRect(w, nullptr, FALSE); }
		}
		if (IsWindowVisible(finestra_tecnica)) InvalidateRect(finestra_tecnica, nullptr, FALSE);
		return 0;
	case WM_MIDI:
		midi_arrivato((uint8_t)(wp & 0xFF), (uint8_t)((wp >> 8) & 0x7F), (uint8_t)((wp >> 16) & 0x7F));
		return 0;
	case WM_KEYDOWN: case WM_SYSKEYDOWN: if (!tasto(w, wp, lp, true) && m == WM_SYSKEYDOWN) break; return 0;
	case WM_KEYUP: case WM_SYSKEYUP: tasto(w, wp, lp, false); return 0;
	case WM_MOUSEWHEEL: {
		POINT p = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
		ScreenToClient(w, &p);
		gira(encoder_nel_punto(p.x, p.y), GET_WHEEL_DELTA_WPARAM(wp) / WHEEL_DELTA);
		return 0;
	}
	case WM_LBUTTONDOWN: {
		int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
		POINT pm = { x, y };
		if (PtInRect(&MENU_RETT, pm)) { apri_menu(w); return 0; }
		SetCapture(w);
		encoder_preso = encoder_nel_punto(x, y);
		if (encoder_preso >= 0) { y_preso = y; trascinato = 0; resto_trascinamento = 0; return 0; }
		tasto_mouse = tasto_nel_punto(x, y);
		if (tasto_mouse >= 0) { premi_tasto(tasto_mouse); return 0; }
		nota_mouse = nota_nel_punto(x, y);
		if (nota_mouse >= 0) da_fuori(0x90, (uint8_t)nota_mouse, 100);
		return 0;
	}
	case WM_MOUSEMOVE:
		if (encoder_preso >= 0 && (wp & MK_LBUTTON)) {
			int dy = y_preso - GET_Y_LPARAM(lp);				// verso l'alto = senso orario
			y_preso = GET_Y_LPARAM(lp);
			trascinato += abs(dy);
			resto_trascinamento += dy;
			int passi = resto_trascinamento / 5;				// 5 pixel = uno scatto
			resto_trascinamento -= passi * 5;
			gira(encoder_preso, passi);
		}
		return 0;
	case WM_LBUTTONUP:
		ReleaseCapture();
		if (encoder_preso >= 0 && trascinato < 3) pannello_pulsante(pannello, encoder_preso, GetTickCount());
		encoder_preso = -1;
		if (tasto_mouse >= 0 && tasto_mouse < NUM_TASTI) pannello_tasto_su(pannello, tasto_mouse, GetTickCount());
		tasto_mouse = -1;
		if (nota_mouse >= 0) { da_fuori(0x80, (uint8_t)nota_mouse, 0); nota_mouse = -1; }
		return 0;
	case WM_DESTROY:
		PostQuitMessage(0);
		return 0;
	}
	return DefWindowProcA(w, m, wp, lp);
}

static HWND crea(HINSTANCE ist, const char* classe, WNDPROC proc, const char* titolo, int l, int a, int x, int y)
{
	WNDCLASSA wc{};
	wc.lpfnWndProc = proc; wc.hInstance = ist; wc.hCursor = LoadCursor(nullptr, IDC_ARROW); wc.lpszClassName = classe;
	RegisterClassA(&wc);
	RECT r = { 0, 0, l, a };
	DWORD stile = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
	AdjustWindowRect(&r, stile, FALSE);
	return CreateWindowA(classe, titolo, stile, x, y, r.right - r.left, r.bottom - r.top, nullptr, nullptr, ist, nullptr);
}

// --foto file.bmp: disegna il pannello (con qualche nota e un encoder appena girato) in un'immagine ed esce.
// --foto-pagina N file.bmp: lo stesso con la pagina N (1-8: il pulsante N; 9 = BANK B, SEQ; 10 = MIX;
// 11 = SETUP) del display.
// Serve a controllare l'aspetto senza aprire la finestra.
static void foto(const char* nome, int pagina = 1)
{
	if (pagina >= 9) {						// SEQ, MIX, SETUP: banco B con due tracce che suonano
		pannello_banco(pannello, true);
		verso_core0(nullptr, 0xF4, SC_TRACCIA, 0);
		verso_core0(nullptr, 0xF4, SC_TRACCIA, 2);
		if (pagina == 10) pannello.pagina = PAG_MIX;
		if (pagina == 11) pannello.pagina = PAG_SETUP;
	}
	else if (pagina == 8) pannello_tasto(pannello, TASTO_ENTER, 0);
	else pannello_tasto(pannello, (pagina - 1) % NUM_PAGINE, 0);
	for (int n : { 48, 55, 60, 64 }) da_fuori(0x90, (uint8_t)n, 100);
	int16_t b[2 * CAMPIONI_BUFFER];
	for (int i = 0; i < 40; i++) psynth_riempi(psynth, b, CAMPIONI_BUFFER);
	pannello_encoder(pannello, 1, 5, GetTickCount());
	angolo_encoder[1] = 1.2;
	pannello_disegna(pannello, GetTickCount());
	HDC schermo = GetDC(nullptr);
	HDC mem = CreateCompatibleDC(schermo);
	BITMAPINFO bi{}; bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = LARGHEZZA;
	bi.bmiHeader.biHeight = -ALTEZZA; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 24;
	void* bit;
	HBITMAP bmp = CreateDIBSection(schermo, &bi, DIB_RGB_COLORS, &bit, nullptr, 0);
	SelectObject(mem, bmp);
	disegna_pannello(mem);
	GdiFlush();
	int riga = ((LARGHEZZA * 3 + 3) / 4) * 4;
	BITMAPFILEHEADER fh{}; fh.bfType = 0x4D42; fh.bfOffBits = sizeof fh + sizeof bi.bmiHeader;
	fh.bfSize = fh.bfOffBits + riga * ALTEZZA;
	FILE* f = fopen(nome, "wb");
	if (f) { fwrite(&fh, sizeof fh, 1, f); fwrite(&bi.bmiHeader, sizeof bi.bmiHeader, 1, f); fwrite(bit, riga, ALTEZZA, f); fclose(f); }
	DeleteObject(bmp); DeleteDC(mem); ReleaseDC(nullptr, schermo);
}

int WINAPI WinMain(HINSTANCE ist, HINSTANCE, LPSTR riga_comando, int)
{
	timeBeginPeriod(1);
	psynth_inizia(psynth);
	if (leggi_memorie()) strumento_cambia_suono(psynth.strumento, 0, psynth.memorie.m[psynth.suono].s);
	pannello_inizia(pannello, &psynth.memorie, verso_core0, nullptr);
	pannello.seq = &psynth.seq;
	leggi_pattern();
	if (strncmp(riga_comando, "--foto ", 7) == 0) { foto(riga_comando + 7); return 0; }
	if (strncmp(riga_comando, "--foto-pagina ", 14) == 0) {	// numero di 1 o 2 cifre, poi il file
		const char* q = riga_comando + 14;
		int n = 0;
		while (*q >= '0' && *q <= '9') n = 10 * n + (*q++ - '0');
		if (n >= 1 && n <= 11 && *q == ' ') { foto(q + 1, n); return 0; }
	}
	const char* file_prova = nullptr;
	if (strncmp(riga_comando, "--prova-audio ", 14) == 0) file_prova = riga_comando + 14;
	if (strncmp(riga_comando, "--prova-audio-lenta ", 20) == 0) { file_prova = riga_comando + 20; rallenta = true; }
	if (file_prova) {						// audio vero a volume 0: buchi e campioni
		int secondi = rallenta ? 5 : 20;
		da_fuori(0xB0, CC_VOLUME, 0);
		std::thread a(thread_audio);
		Sleep(300);
		uint64_t dati0 = audio.campioni_dati, suonati0 = audio.campioni_suonati;
		DWORD t0 = GetTickCount();
		int k = 0;
		while (GetTickCount() - t0 < (DWORD)secondi * 1000) {
			da_fuori(0x90, (uint8_t)(48 + k % 24), 100);			// accordi che cambiano, 8 note insieme
			if (k >= 8) da_fuori(0x80, (uint8_t)(48 + (k - 8) % 24), 0);
			k++;
			Sleep(60);
		}
		double ms = GetTickCount() - t0;
		uint64_t dati = audio.campioni_dati - dati0, suonati = audio.campioni_suonati - suonati0;
		fine = true;
		a.join();
		FILE* f = fopen(file_prova, "w");
		if (f) {
			fprintf(f, "uscita: %s, buffer %d campioni, periodo %d campioni %s\n", audio.uscita.c_str(), audio.buffer_campioni, audio.periodo_campioni, audio.errore.c_str());
			fprintf(f, "%.1f s: campioni dati %llu, suonati %llu, attesi %.0f; buchi %u; carico del PC %.1f%%\n",
					ms / 1000, (unsigned long long)dati, (unsigned long long)suonati, ms * FREQ_CAMPIONAMENTO / 1000, (unsigned)audio.buchi, carico_pc_x10 / 10.0);
			fclose(f);
		}
		return 0;
	}
	if (strncmp(riga_comando, "--misura ", 9) == 0) {		// tempi di disegno e di calcolo, in un file
		HDC schermo = GetDC(nullptr);
		HDC mem = CreateCompatibleDC(schermo);
		SelectObject(mem, CreateCompatibleBitmap(schermo, LARGHEZZA, ALTEZZA));
		LARGE_INTEGER fr, a, b; QueryPerformanceFrequency(&fr);
		disegna_pannello(mem);
		QueryPerformanceCounter(&a);
		for (int i = 0; i < 100; i++) { pannello_disegna(pannello, i); disegna_pannello(mem); }
		GdiFlush();
		QueryPerformanceCounter(&b);
		double ms_disegno = (b.QuadPart - a.QuadPart) * 1000.0 / fr.QuadPart / 100;
		int16_t buf[2 * CAMPIONI_BUFFER];
		QueryPerformanceCounter(&a);
		for (int i = 0; i < 1875; i++) psynth_riempi(psynth, buf, CAMPIONI_BUFFER);	// 10 s di audio, voci ferme
		QueryPerformanceCounter(&b);
		double ms_audio = (b.QuadPart - a.QuadPart) * 1000.0 / fr.QuadPart;
		FILE* f = fopen(riga_comando + 9, "w");
		if (f) { fprintf(f, "disegno del pannello: %.2f ms\naudio, 10 s con le voci ferme: %.1f ms\n", ms_disegno, ms_audio); fclose(f); }
		return 0;
	}
	std::thread audio(thread_audio);

	finestra_pannello = crea(ist, "psynth_pannello", proc_pannello, "PSYNTH-60 - emulator", LARGHEZZA, ALTEZZA, CW_USEDEFAULT, CW_USEDEFAULT);
	finestra_tecnica = crea(ist, "psynth_tecnica", proc_tecnica, "PSYNTH-60 - technical window (F9)", 640, 420, 60, 60);
	ShowWindow(finestra_pannello, SW_SHOW);
	apri_midi();
	SetTimer(finestra_pannello, 1, 33, nullptr);

	MSG msg;
	while (GetMessage(&msg, nullptr, 0, 0)) { TranslateMessage(&msg); DispatchMessage(&msg); }

	if (registra) { registra = false; salva_richiesta = true; Sleep(100); scrivi_registrazione(); }
	scrivi_pattern_se_cambiati();
	if (midi_in) { midiInStop(midi_in); midiInClose(midi_in); }
	fine = true;
	audio.join();
	timeEndPeriod(1);
	return 0;
}
