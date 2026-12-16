// suoni.h - suoni di fabbrica (provvisori: si sceglieranno a orecchio). Portabile.
#pragma once
#include "voce.h"

struct SuonoFabbrica { const char* nome; Suono s; };

constexpr int NUM_SUONI = 3;

inline SuonoFabbrica suono_fabbrica(int n)
{
	Suono s;
	switch (n) {
	default:
	case 0:		// pluck: dente di sega, filtro chiuso che l'inviluppo apre e richiude subito
		s.taglio = 30; s.risonanza = 45; s.inviluppo_filtro = 95; s.tastiera = 64;
		s.attacco = 0; s.decadimento = 62; s.sostegno = 0; s.rilascio = 62;
		return { "PLUCK", s };
	case 1:		// archi: sega + impulso con PWM dall'LFO, attacco morbido, vibrato in ritardo
		s.impulso = 1; s.larghezza = 100; s.larghezza_lfo = 1; s.vibrato = 10; s.passa_alto = 1;
		s.taglio = 75; s.risonanza = 10; s.inviluppo_filtro = 25; s.tastiera = 40;
		s.attacco = 55; s.decadimento = 90; s.sostegno = 110; s.rilascio = 78;
		s.lfo_velocita = 62; s.lfo_ritardo = 70;
		return { "ARCHI", s };
	case 2:		// clavi: impulso stretto + sub, risonanza media
		s.sega = 0; s.impulso = 1; s.larghezza = 70; s.sub = 70;
		s.taglio = 50; s.risonanza = 70; s.inviluppo_filtro = 60; s.tastiera = 80;
		s.attacco = 0; s.decadimento = 55; s.sostegno = 35; s.rilascio = 50;
		return { "CLAVI", s };
	}
}
