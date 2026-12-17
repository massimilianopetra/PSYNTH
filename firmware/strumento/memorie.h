// memorie.h - le 64 memorie dei suoni (8 banchi da 8, numeri 11-88), con nome. Portabile.
//
// All'accensione contengono i suoni di fabbrica (suoni.h); il pannello ci salva sopra (pulsante ENTER).
// Le memorie stanno nel firmware (Psynth) e le usano i due lati: il core 1 (pannello) le scrive quando si
// salva, il core 0 (audio) le legge al cambio di programma. Il pannello scrive PRIMA di mandare il cambio di
// programma attraverso la coda, quindi il core 0 legge sempre una memoria finita.
//
// Per conservarle (file sul PC, flash sul Pico) si scrivono in un blocco di byte che non dipende dalla
// disposizione di Suono in memoria: firma "PSM1", numero di parametri, poi per ogni memoria il nome
// (LUNGO_NOME + 1 byte) e un byte per parametro nell'ordine di PARAMETRI. Un blocco con meno parametri
// (scritto da un firmware piu' vecchio) si legge lo stesso: quelli mancanti restano al valore iniziale.

#pragma once
#include <stdint.h>
#include <string.h>
#include "suoni.h"

struct Memoria { char nome[LUNGO_NOME + 1]; Suono s; };
struct Memorie { Memoria m[NUM_SUONI]; };

// caratteri ammessi nei nomi (la ruota delle lettere del pannello li scorre in quest'ordine)
static const char CARATTERI_NOME[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-+./'";
constexpr int NUM_CARATTERI_NOME = (int)sizeof CARATTERI_NOME - 1;

inline int carattere_indice(char c)
{
	for (int i = 0; i < NUM_CARATTERI_NOME; i++) if (CARATTERI_NOME[i] == c) return i;
	return 0;
}

// copia un nome tenendo solo i caratteri ammessi (gli altri diventano spazi), al massimo LUNGO_NOME
inline void nome_pulito(const char* da, char* a)
{
	int k = 0;
	for (; da[k] && k < LUNGO_NOME; k++) a[k] = CARATTERI_NOME[carattere_indice(da[k])];
	a[k] = 0;
}

inline void memorie_fabbrica(Memorie& mm)
{
	for (int n = 0; n < NUM_SUONI; n++) {
		SuonoFabbrica f = suono_fabbrica(n);
		nome_pulito(f.nome, mm.m[n].nome);
		mm.m[n].s = f.s;
	}
}

constexpr uint32_t MEMORIE_INTESTAZIONE = 8;
constexpr uint32_t MEMORIE_BYTE = MEMORIE_INTESTAZIONE + NUM_SUONI * (LUNGO_NOME + 1 + NUM_PARAMETRI);

inline void memorie_scrivi(const Memorie& mm, uint8_t* b)
{
	memset(b, 0, MEMORIE_BYTE);
	b[0] = 'P'; b[1] = 'S'; b[2] = 'M'; b[3] = '1'; b[4] = (uint8_t)NUM_PARAMETRI;
	uint8_t* q = b + MEMORIE_INTESTAZIONE;
	for (const Memoria& m : mm.m) {
		memcpy(q, m.nome, strlen(m.nome));
		q += LUNGO_NOME + 1;
		for (int i = 0; i < NUM_PARAMETRI; i++) *q++ = (uint8_t)(m.s.*PARAMETRI[i].campo);
	}
}

// false (e memorie non toccate) se il blocco non e' valido; i valori oltre il massimo si fermano al massimo
inline bool memorie_leggi(Memorie& mm, const uint8_t* b, uint32_t byte)
{
	if (byte < MEMORIE_INTESTAZIONE || b[0] != 'P' || b[1] != 'S' || b[2] != 'M' || b[3] != '1') return false;
	int np = b[4];
	if (np < 1 || np > NUM_PARAMETRI || byte < MEMORIE_INTESTAZIONE + (uint32_t)NUM_SUONI * (LUNGO_NOME + 1 + np)) return false;
	const uint8_t* q = b + MEMORIE_INTESTAZIONE;
	for (Memoria& m : mm.m) {
		char nome[LUNGO_NOME + 1];
		memcpy(nome, q, LUNGO_NOME);
		nome[LUNGO_NOME] = 0;
		nome_pulito(nome, m.nome);
		q += LUNGO_NOME + 1;
		m.s = Suono();
		for (int i = 0; i < np; i++, q++) m.s.*PARAMETRI[i].campo = *q > PARAMETRI[i].max ? PARAMETRI[i].max : *q;
	}
	return true;
}
