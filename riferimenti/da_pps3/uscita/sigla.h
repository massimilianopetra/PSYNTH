/*
 * sigla.h
 *
 * Sigla d'avvio della scheda video (16/12/2026, richiesta dell'utente): un breve motivo sul YM3812 emulato
 * (Emulator/src/video/opl2.cpp, le stesse regole della scheda), suonato UNA volta all'accensione del Pico e
 * di nuovo col tasto s. Arpeggio sol-do-mi-sol che sale e accordo finale di do maggiore con il basso:
 * circa 1,3 s di note e 0,6 s di coda. Si ferma subito se arriva il flusso di pps3 (main.cpp).
 * Parte PORTABILE: la stessa classe produce l'anteprima WAV sul PC (test/sigla_wav.cpp).
 */
#pragma once
#include <stdint.h>
#include "opl2.h"

class Sigla
{
public:
	void avvia();						// dall'inizio
	void ferma() { attiva_ = false; }
	bool attiva() const { return attiva_; }
	int32_t campione();					// un campione a 49 716 Hz (0 a sigla finita)

private:
	Opl2 fm;
	uint32_t t = 0;						// campioni dall'inizio
	int prossimo = 0;					// prossimo evento della partitura
	bool attiva_ = false;
};
