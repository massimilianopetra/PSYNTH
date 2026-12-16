// inviluppo.h - inviluppo ADSR (attacco, decadimento, sostegno, rilascio) con curve "a condensatore":
// ogni campione il livello si avvicina al bersaglio di una frazione fissa (vedi genera_tabelle.py).
// Livelli in Q30 (1,0 = 2^30). Solo interi.
//
// - Nota premuta: attacco dal livello in cui si trova (anche a meta' di un rilascio: niente scatti),
//   puntando a 1,5 e fermandosi a 1,0; poi decadimento verso il sostegno, dove resta finche' il tasto e'
//   premuto (il sostegno si puo' cambiare mentre suona).
// - Nota rilasciata: rilascio verso 0; sotto ENV_SOGLIA_FINE (-72 dB) il livello va a 0 e la voce e' libera.

#pragma once
#include <stdint.h>
#include "tabelle.h"

enum StatoInviluppo : int32_t { ENV_FERMO, ENV_ATTACCO, ENV_DECADIMENTO, ENV_RILASCIO };

struct Inviluppo {
	int32_t livello = 0;
	int32_t stato = ENV_FERMO;
	// coefficienti e sostegno, dai parametri 0-127 (inviluppo_imposta)
	int32_t k_attacco = 0, k_decadimento = 0, k_rilascio = 0;
	int32_t sostegno = 0;
};

inline void inviluppo_imposta(Inviluppo& e, int a, int d, int s, int r)
{
	e.k_attacco = env_attacco[a & 127];
	e.k_decadimento = env_calo[d & 127];
	e.k_rilascio = env_calo[r & 127];
	e.sostegno = (int32_t)(((int64_t)(s & 127) * ENV_UNO) / 127);
}

inline void inviluppo_premi(Inviluppo& e) { e.stato = ENV_ATTACCO; }
inline void inviluppo_rilascia(Inviluppo& e) { if (e.stato != ENV_FERMO) e.stato = ENV_RILASCIO; }

inline int32_t inviluppo_verso(int32_t livello, int32_t bersaglio, int32_t k)
{
	// lo spostamento a destra di un negativo arrotonda verso -infinito: scendendo si arriva esattamente
	// al bersaglio (salendo ci si fermerebbe poco sotto: per questo l'attacco punta oltre 1,0)
	return livello + (int32_t)(((int64_t)(bersaglio - livello) * k) >> 31);
}

inline int32_t inviluppo_campione(Inviluppo& e)
{
	switch (e.stato) {
	case ENV_ATTACCO:
		e.livello = inviluppo_verso(e.livello, ENV_PICCO_ATTACCO, e.k_attacco);
		if (e.livello >= ENV_UNO) { e.livello = ENV_UNO; e.stato = ENV_DECADIMENTO; }
		break;
	case ENV_DECADIMENTO:
		e.livello = inviluppo_verso(e.livello, e.sostegno, e.k_decadimento);
		break;
	case ENV_RILASCIO:
		e.livello = inviluppo_verso(e.livello, 0, e.k_rilascio);
		if (e.livello < ENV_SOGLIA_FINE) { e.livello = 0; e.stato = ENV_FERMO; }
		break;
	default:
		break;
	}
	return e.livello;
}
