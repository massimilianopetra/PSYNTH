// display.h - disegno sul display TFT a colori 320x240 (modulo da 2,8" con controllore ILI9341). Portabile.
//
// L'immagine sta in memoria a 8 bit per pixel (76 800 byte): ogni byte e' un indice nella TAVOLOZZA,
// colori RGB565 (5 bit di rosso, 6 di verde, 5 di blu). Il Pico la converte a strisce in RGB565
// (display_riga_rgb565) mentre la manda al display con la DMA; l'emulatore usa la stessa conversione, quindi
// mostra gli stessi colori. Display in orizzontale, (0,0) in alto a sinistra.
// Da verificare sul datasheet dell'ILI9341 nella fase hardware: ordine dei byte sull'SPI, orientamento.

#pragma once
#include <stdint.h>
#include <string.h>
#include "font.h"

constexpr int DISPLAY_L = 320, DISPLAY_A = 240;

constexpr uint16_t rgb565(int r, int g, int b) { return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)); }

// colori dello strumento: ogni pagina ha il suo (chiaro per linee e testo, scuro per i riempimenti)
enum Colore : uint8_t {
	C_NERO, C_FONDO, C_CASELLA, C_BORDO, C_GRIGLIA, C_TESTO, C_SPENTO, C_BIANCO,
	C_ARANCIO, C_ARANCIO_SCURO, C_AZZURRO, C_AZZURRO_SCURO, C_VERDE, C_VERDE_SCURO,
	C_GIALLO, C_ROSSO, C_VIOLA, C_VIOLA_SCURO, C_GIALLO_SCURO, C_ROSSO_SCURO, C_ROSA, C_ROSA_SCURO,
	NUM_COLORI
};

static const uint16_t TAVOLOZZA[256] = {
	rgb565(0, 0, 0),		rgb565(14, 17, 24),		rgb565(28, 33, 44),		rgb565(56, 64, 80),
	rgb565(36, 42, 54),		rgb565(232, 236, 242),	rgb565(130, 140, 158),	rgb565(255, 255, 255),
	rgb565(255, 140, 50),	rgb565(90, 44, 18),		rgb565(70, 180, 255),	rgb565(18, 56, 92),
	rgb565(100, 220, 120),	rgb565(24, 76, 38),		rgb565(250, 205, 60),	rgb565(240, 70, 60),
	rgb565(190, 120, 255),	rgb565(60, 36, 92),		rgb565(84, 68, 16),		rgb565(88, 24, 22),
	rgb565(255, 110, 190),	rgb565(96, 28, 66),
};

struct Display {
	uint8_t mem[DISPLAY_L * DISPLAY_A];
	uint32_t versione = 0;			// cresce a ogni immagine finita: chi lo mostra sa quando ridisegnare
};

inline void display_pulisci(Display& d, uint8_t colore = C_FONDO) { memset(d.mem, colore, sizeof d.mem); }

inline void display_pixel(Display& d, int x, int y, uint8_t colore)
{
	if (x < 0 || x >= DISPLAY_L || y < 0 || y >= DISPLAY_A) return;
	d.mem[y * DISPLAY_L + x] = colore;
}

inline uint8_t display_legge(const Display& d, int x, int y)
{
	if (x < 0 || x >= DISPLAY_L || y < 0 || y >= DISPLAY_A) return C_NERO;
	return d.mem[y * DISPLAY_L + x];
}

inline void display_rettangolo(Display& d, int x, int y, int l, int a, uint8_t colore)
{
	int x0 = x < 0 ? 0 : x, x1 = x + l > DISPLAY_L ? DISPLAY_L : x + l;
	if (x1 <= x0) return;
	for (int j = y < 0 ? 0 : y; j < y + a && j < DISPLAY_A; j++) memset(&d.mem[j * DISPLAY_L + x0], colore, (size_t)(x1 - x0));
}

inline void display_cornice(Display& d, int x, int y, int l, int a, uint8_t colore)
{
	display_rettangolo(d, x, y, l, 1, colore);
	display_rettangolo(d, x, y + a - 1, l, 1, colore);
	display_rettangolo(d, x, y, 1, a, colore);
	display_rettangolo(d, x + l - 1, y, 1, a, colore);
}

// linea qualsiasi (Bresenham, solo interi)
inline void display_linea(Display& d, int x0, int y0, int x1, int y1, uint8_t colore)
{
	int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
	int dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
	int err = dx + dy;
	for (;;) {
		display_pixel(d, x0, y0, colore);
		if (x0 == x1 && y0 == y1) return;
		int e2 = 2 * err;
		if (e2 >= dy) { err += dy; x0 += sx; }
		if (e2 <= dx) { err += dx; y0 += sy; }
	}
}

// testo (maiuscole) con il carattere 5x7 ingrandito "scala" volte: 6 * scala pixel per carattere.
// Si disegnano solo i pixel accesi (il fondo resta com'e'). Restituisce la x finale.
inline int display_testo(Display& d, int x, int y, const char* s, uint8_t colore, int scala = 1)
{
	for (; *s; s++) {
		int c = (unsigned char)*s;
		if (c >= 'a' && c <= 'z') c -= 32;
		if (c < FONT_PRIMO || c > FONT_ULTIMO) c = '?';
		const uint8_t* g = font5x7[c - FONT_PRIMO];
		for (int i = 0; i < 5; i++)
			for (int j = 0; j < 7; j++)
				if ((g[i] >> j) & 1) display_rettangolo(d, x + i * scala, y + j * scala, scala, scala, colore);
		x += 6 * scala;
	}
	return x;
}

inline int display_larghezza_testo(const char* s, int scala = 1) { return ((int)strlen(s) * 6 - 1) * scala; }

// una riga dell'immagine in RGB565, come parte verso il display
inline void display_riga_rgb565(const Display& d, int y, uint16_t* uscita)
{
	const uint8_t* r = &d.mem[y * DISPLAY_L];
	for (int x = 0; x < DISPLAY_L; x++) uscita[x] = TAVOLOZZA[r[x]];
}
