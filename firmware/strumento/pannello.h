// pannello.h - il pannello: 8 encoder con pulsante e display a colori 320x240 a pagine. Lato "core 1", portabile.
//
// Pagine: 1 SUONI (elenco degli strumenti: qualsiasi encoder sceglie), 2 OSCILLATORE, 3 FILTRI, 4 INV. FILTRO,
// 5 INV. VOLUME, 6 LFO, 7 MODO (unisono, chorus, volume generale). Ogni parametro sa la sua pagina e casella
// (parametri.h). Nelle pagine dei parametri: sopra la curva della pagina, sotto 2 righe x 4 caselle come gli
// encoder (E1-E4 sopra, E5-E8 sotto):
// ogni encoder regola il parametro della casella nella stessa posizione. Pulsante di E8 = pagina dopo,
// pulsante di E1 = pagina prima. La casella appena toccata resta evidenziata (colorata) per 2 secondi.
//
// Il pannello tiene una COPIA del suono: la cambia subito (il display risponde senza aspettare) e manda
// allo strumento il messaggio MIDI equivalente (CC del parametro, cambio di programma, volume). Osserva
// anche i messaggi che arrivano da fuori (USB-MIDI), cosi' la copia resta uguale al suono vero.

#pragma once
#include <stdint.h>
#include "display.h"
#include "parametri.h"
#include "suoni.h"

constexpr int NUM_ENCODER = 8;
constexpr int NUM_PAGINE = 7;
constexpr int PAGINA_SUONI = 0;

typedef void (*FunzioneMidi)(void* chi, uint8_t stato, uint8_t d1, uint8_t d2);

struct Pannello {
	Suono suono;					// copia del suono in uso
	int numero_suono = 0;
	int volume = 100;
	int pagina = 0;
	int toccato = -1;				// encoder appena girato (-1 = nessuno)
	uint32_t ms_toccato = 0;
	Display display;
	FunzioneMidi manda = nullptr;	// verso lo strumento (la coda del core 0)
	void* chi = nullptr;
};

void pannello_inizia(Pannello& p, FunzioneMidi manda, void* chi);
void pannello_encoder(Pannello& p, int e, int passi, uint32_t ms);	// e = 0-7, passi > 0 = orario
void pannello_pulsante(Pannello& p, int e, uint32_t ms);
void pannello_vai_pagina(Pannello& p, int pagina);				// salto diretto (pad della MPK); fuori limite = niente
void pannello_osserva(Pannello& p, uint8_t stato, uint8_t d1, uint8_t d2);	// messaggio arrivato da fuori
void pannello_disegna(Pannello& p, uint32_t ms);
// che cosa regola l'encoder e nella pagina attuale: indice in PARAMETRI, oppure uno di questi
constexpr int CASELLA_SUONO = -2, CASELLA_VOLUME = -3, CASELLA_VUOTA = -1;
int pannello_casella(const Pannello& p, int e);
