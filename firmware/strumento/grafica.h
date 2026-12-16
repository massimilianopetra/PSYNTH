// grafica.h - le curve del display: inviluppi ADSR, risposta dei filtri, forma d'onda dell'oscillatore,
// LFO, unisono e chorus.
// Portabile, solo interi (le forme delle curve sono tabelle costanti: grafica_tabelle.h). Lato core 1.
//
// Ogni curva ha una funzione che CALCOLA (provata da sola contro le formule in double) e una che DISEGNA.

#pragma once
#include <stdint.h>
#include "display.h"
#include "voce.h"

struct Riquadro { int x, y, l, a; };

// --- inviluppo: il tempo e' in scala logaritmica (come le manopole: 0-127 = tempi in scala esponenziale),
// quindi la larghezza di un tratto cresce in linea retta con il suo valore. Il sostegno ha larghezza fissa.
struct LarghezzeAdsr { int a, d, s, r; };
// (a, de, so, ri = attacco, decadimento, sostegno, rilascio 0-127: vale per i due inviluppi)
LarghezzeAdsr grafica_larghezze_adsr(int a, int de, int ri, int l);
int32_t grafica_livello_adsr(int a, int de, int so, int ri, int l, int x);	// livello in Q15 (1,0 = 32768) alla colonna x
void grafica_adsr(Display& d, Riquadro r, int a, int de, int so, int ri, bool porta, uint8_t chiaro, uint8_t scuro);

// --- filtri: risposta del passa-basso a 4 poli con risonanza (modello analogico H1^4 / (1 + k H1^4),
// H1 = 1 / (1 + jw)) e del passa-alto a un polo, per la nota 60 (la tastiera non sposta il taglio).
// Asse delle frequenze: altezze da FILTRO_GRAFICO_DA a FILTRO_GRAFICO_A (circa 20 Hz - 21 kHz).
constexpr int32_t FILTRO_GRAFICO_DA = 16 * 256, FILTRO_GRAFICO_A = 136 * 256;
int32_t log2_q16(uint64_t x);											// log2(x) in Q16, x > 0
uint32_t rapporto_q12(int32_t delta, int ottave_max);					// 2^(delta / 3072) in Q12
int32_t grafica_db_filtro(const Suono& s, int32_t passo);				// guadagno in 1/256 di dB
void grafica_filtro(Display& d, Riquadro r, const Suono& s, uint8_t chiaro, uint8_t scuro);

// --- oscillatore: due giri della miscela (forma d'onda scelta, sub, rumore) senza anti-aliasing,
// normalizzata per riempire il riquadro. fase: 0 - 2^32 = due giri.
int32_t grafica_onda(const Suono& s, uint32_t fase, uint32_t& rumore);	// -4096 ... +4096
void grafica_oscillatore(Display& d, Riquadro r, const Suono& s, uint8_t chiaro, uint8_t scuro);

// --- LFO: tre giri della forma scelta; il ritardo si vede come ampiezza che cresce (la rampa arriva piena a
// ritardo * meta' larghezza / 127). Valore di un giro: fase 0 - 2^32, giro = numero del giro (per il casuale).
int32_t grafica_lfo_valore(int forma, uint32_t fase, int giro);		// -4096 ... +4096
void grafica_lfo(Display& d, Riquadro r, const Suono& s, uint8_t chiaro, uint8_t scuro);

// --- modo: a sinistra le voci dell'unisono (una riga per voce, spostata come la sua desintonia), a destra
// il chorus (le due letture del ritardo, sinistra e destra, che si muovono in senso opposto).
int grafica_unisono_x(int k, int n, int desintonia, int meta_larghezza);	// spostamento dal centro in pixel
void grafica_modo(Display& d, Riquadro r, const Suono& s, uint8_t chiaro, uint8_t scuro);
