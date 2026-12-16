// display.h - disegno sul display OLED 128x64 monocromatico. Portabile (Pico ed emulatore).
//
// Il buffer ha la stessa organizzazione della memoria dei controllori SSD1306/SH1106: 8 "pagine" di 8 righe,
// 128 byte per pagina, un byte = una colonna di 8 pixel con il bit 0 in alto. Il Pico lo mandera' cosi' com'e'
// al display; l'emulatore lo disegna ingrandito. (Ordine da confermare sul datasheet del modulo scelto.)

#pragma once
#include <stdint.h>
#include <string.h>
#include "font.h"

constexpr int DISPLAY_L = 128, DISPLAY_A = 64;

struct Display {
	uint8_t mem[DISPLAY_L * DISPLAY_A / 8];
	uint32_t versione = 0;			// cresce a ogni immagine finita: chi lo mostra sa quando ridisegnare
};

inline void display_pulisci(Display& d) { memset(d.mem, 0, sizeof d.mem); }

inline void display_pixel(Display& d, int x, int y, bool acceso)
{
	if (x < 0 || x >= DISPLAY_L || y < 0 || y >= DISPLAY_A) return;
	uint8_t& b = d.mem[(y >> 3) * DISPLAY_L + x];
	uint8_t m = (uint8_t)(1u << (y & 7));
	if (acceso) b |= m; else b &= (uint8_t)~m;
}

inline bool display_legge(const Display& d, int x, int y)
{
	if (x < 0 || x >= DISPLAY_L || y < 0 || y >= DISPLAY_A) return false;
	return (d.mem[(y >> 3) * DISPLAY_L + x] >> (y & 7)) & 1;
}

inline void display_rettangolo(Display& d, int x, int y, int l, int a, bool acceso)
{
	for (int j = y; j < y + a; j++)
		for (int i = x; i < x + l; i++) display_pixel(d, i, j, acceso);
}

inline void display_cornice(Display& d, int x, int y, int l, int a, bool acceso)
{
	for (int i = x; i < x + l; i++) { display_pixel(d, i, y, acceso); display_pixel(d, i, y + a - 1, acceso); }
	for (int j = y; j < y + a; j++) { display_pixel(d, x, j, acceso); display_pixel(d, x + l - 1, j, acceso); }
}

// scrive un testo (maiuscole) con il carattere 5x7, 6 pixel per carattere; restituisce la x finale
inline int display_testo(Display& d, int x, int y, const char* s, bool acceso = true)
{
	for (; *s; s++) {
		int c = (unsigned char)*s;
		if (c >= 'a' && c <= 'z') c -= 32;
		if (c < FONT_PRIMO || c > FONT_ULTIMO) c = '?';
		const uint8_t* g = font5x7[c - FONT_PRIMO];
		for (int i = 0; i < 5; i++)
			for (int j = 0; j < 7; j++)
				if ((g[i] >> j) & 1) display_pixel(d, x + i, y + j, acceso);
		x += 6;
	}
	return x;
}

inline int display_larghezza_testo(const char* s) { return (int)strlen(s) * 6 - 1; }
