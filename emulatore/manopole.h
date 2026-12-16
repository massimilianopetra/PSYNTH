// manopole.h - le manopole K1-K8 della MPK mini mk3 come encoder E1-E8 (solo emulatore).
//
// La MPK puo' mandare le manopole in due modi (si sceglie per manopola con il Program Editor di Akai):
//  - ASSOLUTO: il valore e' la posizione 0-127. Si usa la differenza tra due valori, ma a 0 o a 127 la
//    manopola non manda piu' niente e il parametro resta bloccato a meta'.
//  - RELATIVO: ogni scatto manda solo il verso, come un encoder vero: niente blocchi, niente salti.
//    Due codifiche comuni: "complemento a due" (1, 2... = avanti; 127, 126... = indietro) e "spostamento
//    di 64" (65, 66... = avanti; 63, 62... = indietro). MPK mini mk3 dell'utente (monitor, 16/12/2026):
//    complemento a due, 1 = verso destra, 127 = verso sinistra (VERSO = +1).
//
// Il modo si riconosce da solo, manopola per manopola:
//  - 0, 64, 16-48, 80-112: impossibili in relativo (passi cosi' grandi non arrivano) -> ASSOLUTO per sempre;
//  - 1-15, 113-127: complemento a due -> RELATIVO;
//  - 49-79 (escluso 64): puo' essere un assoluto a meta' corsa o lo spostamento di 64. L'assoluto non ripete
//    mai lo stesso valore (manda solo i cambiamenti), il relativo si': al primo valore ripetuto -> RELATIVO_64;
//    finche' non si sa, si tratta come assoluto (il comportamento di prima).

#pragma once

constexpr int MANOPOLE_VERSO = 1;

enum ModoManopola { MANOPOLA_SCONOSCIUTA, MANOPOLA_ASSOLUTA, MANOPOLA_RELATIVA, MANOPOLA_RELATIVA_64 };

struct Manopola {
	int modo = MANOPOLA_SCONOSCIUTA;
	int ultimo = -1;			// ultimo valore arrivato (-1 = nessuno)
};

// un valore arrivato dalla manopola -> passi dell'encoder (> 0 = orario)
inline int manopola_passi(Manopola& m, int v)
{
	int prima = m.ultimo;
	m.ultimo = v;
	if (m.modo == MANOPOLA_SCONOSCIUTA) {
		if (v == 0 || v == 64 || (v >= 16 && v <= 48) || (v >= 80 && v <= 112)) m.modo = MANOPOLA_ASSOLUTA;
		else if (v <= 15 || v >= 113) m.modo = MANOPOLA_RELATIVA;
		else if (v == prima) m.modo = MANOPOLA_RELATIVA_64;
	}
	switch (m.modo) {
	case MANOPOLA_RELATIVA:    return MANOPOLE_VERSO * (v < 64 ? v : v - 128);
	case MANOPOLA_RELATIVA_64: return MANOPOLE_VERSO * (v - 64);
	default:                   return prima >= 0 ? v - prima : 0;		// assoluta (o non ancora capita)
	}
}
