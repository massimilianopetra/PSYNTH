/*
 * ricampiona.h
 *
 * I generatori sonori della scheda (AY-3-8910, SCC, YM3812) calcolano UN CAMPIONE ALLA VOLTA, con
 * soli numeri interi, a 3 579 545 / 72 = 49 716 Hz: il ritmo del YM3812, che per AY (clock / 2) e
 * SCC (clock) e' un numero intero di colpi (4,5 tick dell'AY, 72 colpi dell'SCC). E' la funzione
 * campione_chip() di ogni chip, la stessa nel firmware del Pico 2 (che suona direttamente a quel
 * ritmo con il PWM) e nell'emulatore.
 *
 * L'emulatore suona a 44 100 Hz: questa classe porta i campioni del chip a 44 100 Hz per
 * interpolazione lineare e li SOMMA a quelli gia' nel vettore (l'uscita della scheda e' la somma
 * dei chip). Il tempo si misura in cicli della CPU del PPS3 (clock hz).
 */

#ifndef __RICAMPIONA_H
#define __RICAMPIONA_H

#include <stdint.h>
#include <vector>

struct Ricampiona
{
	static const uint32_t CLOCK = 3579545;		// clock dei chip (AY: diviso 2)
	static const uint32_t CAMPIONI = 44100;		// uscita dell'emulatore
	static const uint64_t T = 72ull * CAMPIONI;	// durata di un campione del chip, in 1/(CLOCK x CAMPIONI) s

	uint64_t campione;		// campioni d'uscita gia' prodotti (indice assoluto dal ciclo 0)
	uint64_t tick;			// campioni del chip gia' calcolati
	int32_t prec, ora;		// ultimi due campioni del chip

	Ricampiona() : campione(0), tick(0), prec(0), ora(0) {}

	// il prossimo campione d'uscita e' quello del ciclo c
	void allinea(uint64_t c, uint32_t hz)
	{
		campione = c * CAMPIONI / hz;
		tick = campione * CLOCK / T;
	}

	// Somma ai campioni di out (dall'indice da; oltre la fine li aggiunge) quelli del chip fino al
	// ciclo c; calcola() da' un campione del chip
	template <class F> void avanza(uint64_t c, uint32_t hz, std::vector<int16_t> &out, size_t da, F calcola)
	{
		uint64_t fine = c * CAMPIONI / hz;
		for (size_t i = da; campione < fine; i++, campione++)
		{
			uint64_t t = campione * CLOCK;		// istante del campione d'uscita
			while (tick == 0 || (tick - 1) * T < t)		// l'ultimo campione del chip (ora) non e' prima di t
			{
				prec = ora;
				ora = calcola();
				tick++;
			}
			double frac = (double)(t - (tick - 2) * T) / T;
			if (tick < 2)
				frac = 1;
			double s = prec + (ora - prec) * frac;
			if (i < out.size())
				s += out[i];
			if (s > 32767) s = 32767;
			if (s < -32768) s = -32768;
			int16_t w = (int16_t)s;
			if (i < out.size())
				out[i] = w;
			else
				out.push_back(w);
		}
	}
};

#endif
