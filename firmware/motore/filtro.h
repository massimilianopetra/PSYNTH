// filtro.h - filtri della voce: passa-basso risonante a 4 poli (stile "scala" dei polifonici analogici) e
// passa-alto a un polo. Solo interi, stesso codice su PC e Pico.
//
// Passa-basso: 4 passa-basso a un polo uguali in cascata, con l'uscita riportata all'ingresso (risonanza
// k: a k = 4 il filtro oscilla da solo alla frequenza di taglio). Ogni polo e' "trapezoidale" (TPT):
//   v = G (x - s);  y = v + s;  s = y + v;   con G = g / (1 + g), g = tan(pi fc / 48000)
// e l'anello di risonanza e' risolto "senza ritardo": l'uscita y4 dipende dall'ingresso dello stesso
// campione, y4 = (G^4 x + S) / (1 + k G^4), con S = somma degli stati pesati. Cosi' il taglio e la
// risonanza restano giusti anche vicino ai 20 kHz (con un ritardo di un campione nell'anello sarebbero
// stonati). Tecnica pubblica (Zavalishin, "The Art of VA Filter Design"), scritta qui da zero a interi.
// Saturazione: l'ingresso u = x - k y4 passa per 2 tanh(u/2) (lineare per segnali piccoli, mai oltre +-2):
// limita l'auto-oscillazione e scalda un po' il suono come negli analogici.
//
// I coefficienti cambiano una volta per blocco (filtro_imposta: contiene una divisione a 64 bit);
// filtro_campione e' il lavoro per campione. Segnali in Q28 come l'oscillatore (1,0 = 2^28).

#pragma once
#include <stdint.h>
#include "tabelle.h"

// k del cursore RES: tabella risonanza_k (Juno-60 misurato); il massimo e' l'ultimo valore
#define RISONANZA_MAX (risonanza_k[127])

// taglio (stesse unita' dell'altezza: 1/256 di semitono) -> G in Q31, interpolato dalla tabella
inline int32_t filtro_g(int32_t passo)
{
	if (passo < 0) passo = 0;
	if (passo > FILTRO_PASSO_MAX - 1) passo = FILTRO_PASSO_MAX - 1;
	int32_t i = passo >> 5, f = passo & 31;
	return filtro_g48[i] + (int32_t)(((int64_t)(filtro_g48[i + 1] - filtro_g48[i]) * f) >> 5);
}

// 2 tanh(u / 2) in Q28, dalla tabella satura (tanh di 0-4 in passi di 1/64, Q30)
inline int32_t satura_q28(int32_t u)
{
	uint32_t a = u < 0 ? 0u - (uint32_t)u : (uint32_t)u;
	uint32_t i = a >> 23;							// (|u| / 2) in sessantaquattresimi
	int32_t t;
	if (i >= 256) t = satura[256];
	else {
		int32_t f = (int32_t)(a & 0x7FFFFF);
		t = satura[i] + (int32_t)(((int64_t)(satura[i + 1] - satura[i]) * f) >> 23);
	}
	t >>= 1;										// Q30 -> Q28, per 2
	return u < 0 ? -t : t;
}

struct PassaBasso {
	int32_t s[4] = { 0, 0, 0, 0 };	// stati dei 4 poli (Q28)
	// coefficienti del blocco (Q31 salvo dove detto)
	int32_t G = 0, G4 = 0;
	int32_t a[4] = { 0, 0, 0, 0 };	// pesi degli stati in S: G^3(1-G), G^2(1-G), G(1-G), (1-G)
	int32_t k = 0;					// risonanza (Q28)
	int32_t reciproco = 0;			// 1 / (1 + k G^4) in Q28
};

inline void filtro_imposta(PassaBasso& f, int32_t passo_taglio, int32_t k)
{
	const int64_t UNO = 1ll << 31;
	int32_t G = filtro_g(passo_taglio);
	int32_t G2 = (int32_t)(((int64_t)G * G) >> 31);
	int32_t G3 = (int32_t)(((int64_t)G2 * G) >> 31);
	int32_t uG = (int32_t)(UNO - G);
	f.G = G;
	f.G4 = (int32_t)(((int64_t)G2 * G2) >> 31);
	f.a[0] = (int32_t)(((int64_t)G3 * uG) >> 31);
	f.a[1] = (int32_t)(((int64_t)G2 * uG) >> 31);
	f.a[2] = (int32_t)(((int64_t)G * uG) >> 31);
	f.a[3] = uG;
	f.k = k;
	int64_t den = (1ll << 28) + (((int64_t)k * f.G4) >> 31);	// 1 + k G^4 in Q28 (da 1 a ~5,4)
	f.reciproco = (int32_t)((1ll << 56) / den);
}

inline int32_t filtro_campione(PassaBasso& f, int32_t x)
{
	// stima dell'uscita risolvendo l'anello (parte lineare)
	int64_t S = (int64_t)f.a[0] * f.s[0] + (int64_t)f.a[1] * f.s[1]
			  + (int64_t)f.a[2] * f.s[2] + (int64_t)f.a[3] * f.s[3];
	int32_t y4 = (int32_t)((((int64_t)f.G4 * x + S) >> 31) * f.reciproco >> 28);
	// x - k y4 puo' superare i 32 bit (ingresso forte + risonanza alta): si limita prima della saturazione,
	// che oltre |u| = 8 vale comunque ~2
	int64_t d = (int64_t)x - (((int64_t)f.k * y4) >> 28);
	if (d > INT32_MAX) d = INT32_MAX;
	if (d < -INT32_MAX) d = -INT32_MAX;
	int32_t u = satura_q28((int32_t)d);
	// i 4 poli
	for (int i = 0; i < 4; i++) {
		int32_t v = (int32_t)(((int64_t)(u - f.s[i]) * f.G) >> 31);
		int32_t y = v + f.s[i];
		f.s[i] = y + v;
		u = y;
	}
	return u;
}

// Blocco della componente continua all'ingresso del filtro (il condensatore C5 del Juno-60, ~1 Hz): toglie il
// valore medio dell'impulso non al 50%, che altrimenti passerebbe il passa-basso fino all'uscita.
// media in Q28 * 2^20 (cosi' il passo piccolo non si perde nell'arrotondamento); uscita = x - media.
struct BloccoContinua {
	int64_t media = 0;
};

inline int32_t blocco_continua_campione(BloccoContinua& b, int32_t x)
{
	int32_t m = (int32_t)(b.media >> 20);
	b.media += (int64_t)(x - m) * CONTINUA_K;
	return x - m;
}

// Passa-alto a un polo (TPT): uscita = ingresso - passa-basso. Taglio 0 = spento.
struct PassaAlto {
	int32_t s = 0;
	int32_t G = 0;				// 0 = spento
};

inline void passa_alto_imposta(PassaAlto& h, int32_t passo_taglio)
{
	h.G = passo_taglio > 0 ? filtro_g(passo_taglio) : 0;
}

inline int32_t passa_alto_campione(PassaAlto& h, int32_t x)
{
	if (!h.G) return x;
	int32_t v = (int32_t)(((int64_t)(x - h.s) * h.G) >> 31);
	int32_t lp = v + h.s;
	h.s = lp + v;
	return x - lp;
}
