// suoni.h - suoni di fabbrica (provvisori: si sceglieranno a orecchio). Portabile.
#pragma once
#include "voce.h"
#include "chorus.h"

struct SuonoFabbrica { const char* nome; Suono s; };

// I primi tre restano al loro posto (i WAV di Bach portano il numero); all'accensione: ARCHI.
// Tempi indicativi: attacco 0-127 = 1 ms - 3 s, calo 0-127 = 2 ms - 12 s (scala esponenziale);
// taglio 0-127 = nota 0-136 (60 ~ 330 Hz, 75 ~ 830 Hz). Due ADSR: filtro (f_...) e volume.
constexpr int NUM_SUONI = 8;
constexpr int SUONO_INIZIALE = 1;

// i due inviluppi uguali (come quando ce n'era uno solo)
inline void stessi_inviluppi(Suono& s, int a, int d, int so, int r)
{
	s.attacco = s.f_attacco = a; s.decadimento = s.f_decadimento = d;
	s.sostegno = s.f_sostegno = so; s.rilascio = s.f_rilascio = r;
}

inline SuonoFabbrica suono_fabbrica(int n)
{
	Suono s;
	switch (n) {
	default:
	case 0:		// pluck: dente di sega, filtro chiuso che l'inviluppo apre e richiude subito; velocity sul filtro
		s.taglio = 30; s.risonanza = 45; s.inviluppo_filtro = 95; s.tastiera = 64; s.velocita_filtro = 40;
		stessi_inviluppi(s, 0, 62, 0, 62);
		return { "PLUCK", s };
	case 1:		// archi: sega + impulso con PWM dall'LFO, attacco morbido, vibrato in ritardo, chorus II
		s.forma = ONDA_SEGA_IMPULSO; s.larghezza = 100; s.pwm = PWM_LFO; s.vibrato = 10; s.passa_alto = 1;
		s.taglio = 75; s.risonanza = 10; s.inviluppo_filtro = 25; s.tastiera = 40;
		stessi_inviluppi(s, 75, 90, 110, 85);
		s.lfo_velocita = 62; s.lfo_ritardo = 70; s.chorus = CHORUS_II;
		return { "ARCHI", s };
	case 2:		// clavi: impulso stretto + sub, risonanza media, dinamico (velocity su volume e filtro)
		s.forma = ONDA_IMPULSO; s.larghezza = 70; s.sub = 70;
		s.taglio = 50; s.risonanza = 70; s.inviluppo_filtro = 60; s.tastiera = 80; s.velocita_filtro = 50;
		stessi_inviluppi(s, 0, 55, 35, 50);
		s.velocita_volume = 60;
		return { "CLAVI", s };
	case 3:		// pad: sega + impulso con PWM lento, due voci per nota appena scordate, chorus I
		s.forma = ONDA_SEGA_IMPULSO; s.larghezza = 90; s.pwm = PWM_LFO; s.passa_alto = 1;
		s.taglio = 62; s.risonanza = 30; s.inviluppo_filtro = 35; s.lfo_filtro = 18; s.tastiera = 50;
		stessi_inviluppi(s, 100, 110, 110, 100); s.livello = 90;
		s.lfo_velocita = 35; s.unisono = 1; s.desintonia = 40; s.chorus = CHORUS_I;
		return { "PAD", s };
	case 4:		// ottoni: il filtro si apre un po' dopo il volume e si riposa sotto, vibrato che arriva tardi
		s.taglio = 42; s.risonanza = 25; s.inviluppo_filtro = 80; s.tastiera = 60; s.velocita_filtro = 50;
		s.f_attacco = 58; s.f_decadimento = 75; s.f_sostegno = 85; s.f_rilascio = 55;
		s.attacco = 45; s.decadimento = 75; s.sostegno = 110; s.rilascio = 55;
		s.vibrato = 8; s.lfo_velocita = 65; s.lfo_ritardo = 80;
		return { "OTTONI", s };
	case 5:		// organo: quadra + sub, volume acceso finche' il tasto e' giu', filtro fermo, chorus veloce
		s.forma = ONDA_QUADRA; s.sub = 60;
		s.taglio = 88; s.tastiera = 70; s.vca_porta = 1; s.rilascio = s.f_rilascio = 20; s.livello = 42;	// forte: senza filtro
		s.vibrato = 4; s.lfo_velocita = 75; s.chorus = CHORUS_I_II;
		return { "ORGANO", s };
	case 6:		// basso: sega + sub forte, filtro basso e risonante che l'inviluppo apre e richiude
		s.sub = 100; s.taglio = 30; s.risonanza = 60; s.inviluppo_filtro = 75; s.tastiera = 30;
		s.f_attacco = 0; s.f_decadimento = 60; s.f_sostegno = 40; s.f_rilascio = 40;
		s.attacco = 0; s.decadimento = 60; s.sostegno = 90; s.rilascio = 30; s.livello = 110;
		s.velocita_volume = 40;
		return { "BASSO", s };
	case 7:		// solista: sega risonante, due voci per nota, il taglio segue la nota, vibrato in ritardo
		s.taglio = 55; s.risonanza = 75; s.inviluppo_filtro = 55; s.tastiera = 80;
		stessi_inviluppi(s, 10, 70, 100, 50);
		s.vibrato = 12; s.lfo_velocita = 70; s.lfo_ritardo = 75; s.unisono = 1; s.desintonia = 25;
		return { "SOLISTA", s };
	}
}
