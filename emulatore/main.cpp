// main.cpp - emulatore di PSYNTH per Windows (Win32 + GDI + winmm), come l'emulatore del PPS3.
//
// Il firmware vero (firmware/motore + firmware/strumento) gira sul PC; qui c'e' solo lo strato hardware:
//  - "core 0" = thread audio: riempie i buffer di waveOut (48 kHz, stereo, 16 bit) come il DMA dell'I2S;
//    se Windows trova tutti i buffer gia' suonati conta un BLOCCO MANCATO;
//  - "core 1" = thread della finestra: pannello (encoder + display a colori), messaggi MIDI, tastiera del PC;
//  - MIDI: ingresso di Windows (MPK mini mk3). Le manopole K1-K8 (CC 70-77, modo assoluto) fanno da
//    encoder E1-E8; i pad in modo CC (canale 10, CC 20-27) scelgono la pagina (pad 1-7 = pagine 1-7) e
//    non arrivano allo strumento (gli stessi CC regolano i parametri!); i pad in modo PROG CHANGE scelgono il
//    suono; tutto il resto va allo strumento come arriverebbe dall'USB-MIDI.
//
// Pannello: rotella del mouse o trascinamento su un encoder = girarlo; clic senza muovere = premerlo
// (E8 pagina dopo, E1 pagina prima). Tasti: Z S X D C... e Q 2 W 3 E... = note; Pag su/giu' o tastierino 1-8 = suoni
// (anche PROG CHANGE della MPK); Tab pagina;
// F5 registra; F9 finestra tecnica; F12 esci.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <mmsystem.h>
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
static std::string nome_midi = "(nessuno)";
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

static void midi_arrivato(uint8_t st, uint8_t d1, uint8_t d2)
{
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
	if (st == 0xB9 && d1 >= 20 && d1 <= 27) {				// pad della MPK in modo CC, canale 10
		if (d2 > 0) pannello_vai_pagina(pannello, d1 - 20);	// premuto (rilasciato = valore 0)
		return;
	}
	da_fuori(st, d1, d2);
}

static void CALLBACK ricevi_midi(HMIDIIN, UINT msg, DWORD_PTR, DWORD_PTR p1, DWORD_PTR)
{
	if (msg != MIM_DATA) return;
	uint8_t st = p1 & 0xFF;
	if (st < 0x80 || st >= 0xF0) return;					// niente messaggi di sistema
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
	if (scelto < 0) { nome_midi = "nessuna tastiera MIDI"; return; }
	if (midiInOpen(&midi_in, (UINT)scelto, (DWORD_PTR)ricevi_midi, 0, CALLBACK_FUNCTION) != MMSYSERR_NOERROR) {
		nome_midi += " (occupata da un altro programma)";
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
static const int LARGHEZZA = 1250, ALTEZZA = 880;
static const int TFT_X = 50, TFT_Y = 125, TFT_SCALA = 2;		// display 320x240 -> 640x480
// encoder 2 x 4 a destra del display, ogni riga all'altezza della sua riga di caselle (y 136-187 e 188-239)
static const int ENC_X0 = 815, ENC_DX = 120, ENC_Y0 = TFT_Y + 2 * 162, ENC_DY = 2 * 52, ENC_R = 36;
static double angolo_encoder[NUM_ENCODER];						// solo per disegnarli: girano davvero
static const int NOTA_BASSA = 36, NOTA_ALTA = 96;
static RECT r_tastiera = { 40, 710, 1210, 860 };
static int nota_mouse = -1;
static int encoder_preso = -1, trascinato = 0, y_preso = 0, resto_trascinamento = 0;

static POINT centro_encoder(int e) { return { ENC_X0 + (e % 4) * ENC_DX, ENC_Y0 + (e / 4) * ENC_DY }; }

static int encoder_nel_punto(int x, int y)
{
	for (int e = 0; e < NUM_ENCODER; e++) {
		POINT c = centro_encoder(e);
		if ((x - c.x) * (x - c.x) + (y - c.y) * (y - c.y) <= (ENC_R + 6) * (ENC_R + 6)) return e;
	}
	return -1;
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

static void disegna_pannello(HDC dc)
{
	static HFONT logo = font(46, FW_HEAVY, "Segoe UI"), sotto = font(15, FW_SEMIBOLD, "Segoe UI");
	static HFONT etich = font(14, FW_BOLD, "Segoe UI"), piccolo = font(15, FW_NORMAL, "Consolas");
	SetBkMode(dc, TRANSPARENT);
	DWORD ora = GetTickCount();
	RECT cornice = { TFT_X - 14, TFT_Y - 14, TFT_X + DISPLAY_L * TFT_SCALA + 14, TFT_Y + DISPLAY_A * TFT_SCALA + 14 };

	// parti fisse (corpo in alluminio spazzolato, scritte, cornice del display): disegnate una volta sola
	static HDC sfondo = nullptr;
	if (!sfondo) {
		sfondo = CreateCompatibleDC(dc);
		SelectObject(sfondo, CreateCompatibleBitmap(dc, LARGHEZZA, ALTEZZA));
		SetBkMode(sfondo, TRANSPARENT);
		riempi_rett(sfondo, { 0, 0, LARGHEZZA, ALTEZZA }, RGB(24, 24, 28));
		RECT corpo = { 20, 20, LARGHEZZA - 20, 660 };
		riempi_rett(sfondo, corpo, RGB(58, 60, 66));
		for (int y = corpo.top; y < corpo.bottom; y += 3)
			linea(sfondo, corpo.left, y, corpo.right, y, (y / 3) % 2 ? RGB(62, 64, 70) : RGB(55, 57, 63), 1);
		riempi_rett(sfondo, { corpo.left, corpo.top, corpo.right, corpo.top + 8 }, RGB(210, 95, 35));
		bordo(sfondo, corpo, RGB(20, 20, 22));
		testo(sfondo, 50, 40, "PSYNTH", RGB(235, 235, 238), logo);
		testo(sfondo, 52, 92, "SINTETIZZATORE POLIFONICO  -  16 VOCI", RGB(190, 190, 195), sotto);
		riempi_rett(sfondo, cornice, RGB(12, 12, 14));
		bordo(sfondo, cornice, RGB(90, 92, 98));
		testo(sfondo, TFT_X, cornice.bottom + 8, "TFT 2,8\"  320 x 240  (ILI9341)", RGB(150, 150, 155), etich);
		const char* aiuto[] = { "ENCODER: ogni riga regola la riga di caselle accanto", "girare: rotella o trascinare;  premere: clic",
								"E1 premuto = pagina prima, E8 premuto = pagina dopo", "PAGINE: pad della MPK in modo CC (pad 1-7), Tab",
								"SUONI: pagina 1 + encoder, pad in modo PROG CHANGE,", "Pag su / Pag giu, tastierino 1-8" };
		for (int i = 0; i < 6; i++) testo(sfondo, ENC_X0 - 45, 160 + i * 22, aiuto[i], RGB(150, 150, 155), sotto);
	}
	BitBlt(dc, 0, 0, LARGHEZZA, ALTEZZA, sfondo, 0, 0, SRCCOPY);

	// LED: acceso, MIDI (lampeggia con i messaggi), satura (ultimo secondo), registrazione
	static uint32_t saturazioni_prima = 0, ms_saturazione = 0;
	if (psynth.strumento.saturazioni != saturazioni_prima) { saturazioni_prima = psynth.strumento.saturazioni; ms_saturazione = ora; }
	led(dc, 960, 55, true, RGB(60, 220, 80), "ACCESO", etich);
	led(dc, 1030, 55, ora - ms_ultimo_midi < 80, RGB(240, 200, 40), "MIDI", etich);
	led(dc, 1100, 55, ora - ms_saturazione < 1000 && ms_saturazione, RGB(240, 50, 40), "SATURA", etich);
	led(dc, 1170, 55, registra && (ora / 500) % 2, RGB(240, 50, 40), "REC", etich);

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

	// encoder 2 x 4: manopola zigrinata con indice che gira davvero
	for (int e = 0; e < NUM_ENCODER; e++) {
		POINT c = centro_encoder(e);
		bool vuoto = pannello_casella(pannello, e) == CASELLA_VUOTA;
		bool attivo = pannello.toccato == e && ora - pannello.ms_toccato < 2000;
		cerchio(dc, c.x + 3, c.y + 4, ENC_R + 4, RGB(30, 30, 34), RGB(30, 30, 34));		// ombra
		cerchio(dc, c.x, c.y, ENC_R + 4, RGB(35, 35, 38), RGB(15, 15, 15));				// ghiera
		static HPEN zigrinatura = CreatePen(PS_SOLID, 2, RGB(20, 20, 22));
		HGDIOBJ vp = SelectObject(dc, zigrinatura);
		for (int k = 0; k < 24; k++) {													// zigrinatura
			double a = k * 2 * 3.14159265 / 24 + angolo_encoder[e];
			MoveToEx(dc, c.x + (int)(cos(a) * (ENC_R - 2)), c.y + (int)(sin(a) * (ENC_R - 2)), nullptr);
			LineTo(dc, c.x + (int)(cos(a) * (ENC_R + 3)), c.y + (int)(sin(a) * (ENC_R + 3)));
		}
		SelectObject(dc, vp);
		cerchio(dc, c.x, c.y, ENC_R - 4, attivo ? RGB(95, 95, 102) : RGB(78, 78, 84), RGB(25, 25, 28));
		double a = angolo_encoder[e] - 3.14159265 / 2;
		linea(dc, c.x + (int)(cos(a) * 8), c.y + (int)(sin(a) * 8),
			  c.x + (int)(cos(a) * (ENC_R - 8)), c.y + (int)(sin(a) * (ENC_R - 8)), vuoto ? RGB(110, 110, 110) : RGB(240, 130, 60), 4);
		char nome[4]; snprintf(nome, sizeof nome, "E%d", e + 1);
		testo(dc, c.x, c.y + ENC_R + 8, nome, RGB(200, 200, 205), etich, TA_CENTER);
	}
	if (!audio.errore.empty()) testo(dc, ENC_X0 - 45, 620, audio.errore.c_str(), RGB(255, 90, 90), piccolo);

	// tastiera MIDI sotto lo strumento
	char t[160];
	snprintf(t, sizeof t, "TASTIERA MIDI: %s   (anche tastiera del PC: Z S X D C... = Do3, Q 2 W 3 E... = Do4)   F9 = finestra tecnica", nome_midi.c_str());
	testo(dc, 40, 680, t, RGB(160, 160, 165), sotto);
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
	testo(dc, 20, 12, "VOCI (luminosita' = livello dell'inviluppo)", RGB(160, 160, 170), medio);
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
	snprintf(b, sizeof b, "buchi nell'audio  %u", (unsigned)audio.buchi); riga(b, audio.buchi > 0);
	snprintf(b, sizeof b, "saturazioni       %u", (unsigned)s.saturazioni); riga(b, s.saturazioni > 0);
	snprintf(b, sizeof b, "note rubate       %u", (unsigned)s.note_rubate); riga(b, false);
	snprintf(b, sizeof b, "messaggi persi    %u", (unsigned)psynth.coda.persi); riga(b, psynth.coda.persi > 0);
	snprintf(b, sizeof b, "voci attive       %d / %d", strumento_voci_attive(s), NUM_VOCI); riga(b, false);
	snprintf(b, sizeof b, "carico del PC     %.1f%%  (indicativo: non e' il Pico)", carico_pc_x10 / 10.0); riga(b, false);
	snprintf(b, sizeof b, "uscita            %s, buffer %d campioni (%.0f ms), periodo %.0f ms", audio.uscita.c_str(),
			 audio.buffer_campioni, audio.buffer_campioni * 1000.0 / FREQ_CAMPIONAMENTO, audio.periodo_campioni * 1000.0 / FREQ_CAMPIONAMENTO); riga(b, false);
	snprintf(b, sizeof b, "campioni dati %llu, suonati %llu", (unsigned long long)audio.campioni_dati, (unsigned long long)audio.campioni_suonati); riga(b, false);
	snprintf(b, sizeof b, "pitch bend %+d/256 semitono  modulazione %d  pedale %s  volume %d", s.bend, s.modulazione, s.pedale ? "giu'" : "su", s.volume); riga(b, false);
	snprintf(b, sizeof b, "suono %d (%s)  pagina %d", psynth.suono + 1, suono_fabbrica(psynth.suono).nome, pannello.pagina + 1); riga(b, false);
	if (!ultimo_file.empty()) { snprintf(b, sizeof b, "registrazione: %s", ultimo_file.c_str()); riga(b, false); }
	y += 6;
	snprintf(b, sizeof b, "MIDI: %s, %u messaggi. Manopole K1-K8 (CC 70-77; A assoluta, R relativa):", nome_midi.c_str(), messaggi_midi); riga(b, false);
	char m[120] = "  ";
	static const char* modi[4] = { "?", "A", "R", "R64" };
	for (int k = 0; k < 8; k++) { char x[16]; snprintf(x, sizeof x, " %d%s", manopole[k].ultimo, modi[manopole[k].modo]); strcat(m, x); }
	riga(m, false);
	riga("ultimi messaggi (stato d1 d2):", false);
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
		if (wp >= VK_NUMPAD1 && wp < VK_NUMPAD1 + NUM_SUONI) { da_fuori(0xC0, (uint8_t)(wp - VK_NUMPAD1), 0); return true; }
		if (wp == VK_F5) { cambia_registrazione(); return true; }
		if (wp == VK_TAB) { pannello_pulsante(pannello, 7, GetTickCount()); return true; }
		if (wp == VK_F9) {
			ShowWindow(finestra_tecnica, IsWindowVisible(finestra_tecnica) ? SW_HIDE : SW_SHOWNOACTIVATE);
			return true;
		}
	}
	int n = nota_da_tasto(wp);
	if (n >= 0) da_fuori(giu ? 0x90 : 0x80, (uint8_t)n, giu ? 100 : 0);
	(void)w;
	return n >= 0;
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
		pannello_disegna(pannello, GetTickCount());		// il core 1 ridisegna il display (~30 volte al secondo)
		scrivi_registrazione();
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
		SetCapture(w);
		encoder_preso = encoder_nel_punto(x, y);
		if (encoder_preso >= 0) { y_preso = y; trascinato = 0; resto_trascinamento = 0; return 0; }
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
// --foto-pagina N file.bmp: lo stesso con la pagina N (1-4) del display.
// Serve a controllare l'aspetto senza aprire la finestra.
static void foto(const char* nome, int pagina = 1)
{
	pannello.pagina = (pagina - 1) % NUM_PAGINE;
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
	pannello_inizia(pannello, verso_core0, nullptr);
	if (strncmp(riga_comando, "--foto ", 7) == 0) { foto(riga_comando + 7); return 0; }
	if (strncmp(riga_comando, "--foto-pagina ", 14) == 0 && riga_comando[14] && riga_comando[15] == ' ') {
		foto(riga_comando + 16, riga_comando[14] - '0');
		return 0;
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

	finestra_pannello = crea(ist, "psynth_pannello", proc_pannello, "PSYNTH - emulatore", LARGHEZZA, ALTEZZA, CW_USEDEFAULT, CW_USEDEFAULT);
	finestra_tecnica = crea(ist, "psynth_tecnica", proc_tecnica, "PSYNTH - finestra tecnica (F9)", 640, 420, 60, 60);
	ShowWindow(finestra_pannello, SW_SHOW);
	apri_midi();
	SetTimer(finestra_pannello, 1, 33, nullptr);

	MSG msg;
	while (GetMessage(&msg, nullptr, 0, 0)) { TranslateMessage(&msg); DispatchMessage(&msg); }

	if (registra) { registra = false; salva_richiesta = true; Sleep(100); scrivi_registrazione(); }
	if (midi_in) { midiInStop(midi_in); midiInClose(midi_in); }
	fine = true;
	audio.join();
	timeEndPeriod(1);
	return 0;
}
