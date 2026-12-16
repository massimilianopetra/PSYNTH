// prova_manopole.cpp - le manopole della MPK (emulatore/manopole.h): modo assoluto e relativo riconosciuti da soli.
//   prova_manopole      -> uscita 0 = bene (con le copie mutate di prova_manopole.sh deve fallire)

#include <cstdio>
#include "manopole.h"

static int errori = 0;
#define CONTROLLA(cond, ...) do { if (!(cond)) { if (errori < 8) { printf("  ERRORE: "); printf(__VA_ARGS__); printf("\n"); } errori++; } } while (0)

// manda una serie di valori e somma i passi
static int somma(Manopola& m, const int* v, int n) { int s = 0; for (int i = 0; i < n; i++) s += manopola_passi(m, v[i]); return s; }

int main()
{
	// assoluta: differenze; il primo valore non muove niente
	{ Manopola m; int v[] = { 30, 31, 33, 32 }; CONTROLLA(somma(m, v, 4) == 2 && m.modo == MANOPOLA_ASSOLUTA, "assoluta: 30-31-33-32"); }
	{ Manopola m; int v[] = { 64, 65, 66 }; CONTROLLA(somma(m, v, 3) == 2 && m.modo == MANOPOLA_ASSOLUTA, "assoluta da 64"); }
	{ Manopola m; int v[] = { 0, 1, 2, 3 }; CONTROLLA(somma(m, v, 4) == 3 && m.modo == MANOPOLA_ASSOLUTA, "assoluta da 0 (non complemento a due)"); }
	{ Manopola m; int v[] = { 100, 112, 113, 120 }; CONTROLLA(somma(m, v, 4) == 20, "assoluta: resta assoluta anche oltre 112"); }
	// assoluta a meta' corsa: finche' non si ripete, come prima (differenze)
	{ Manopola m; int v[] = { 60, 61, 62, 60 }; CONTROLLA(somma(m, v, 4) == 0 && m.modo == MANOPOLA_SCONOSCIUTA, "60-61-62-60: %d", m.modo); }
	// relativa, complemento a due: 1 = avanti, 127 = indietro, mai bloccata
	{ Manopola m; int v[] = { 1, 1, 1, 2, 127, 127 }; CONTROLLA(somma(m, v, 6) == 3 * MANOPOLE_VERSO && m.modo == MANOPOLA_RELATIVA, "relativa: 1 1 1 2 127 127"); }
	{ Manopola m; int s = 0; for (int i = 0; i < 500; i++) s += manopola_passi(m, 1); CONTROLLA(s == 500 * MANOPOLE_VERSO, "relativa: 500 scatti avanti = %d", s); }
	{ Manopola m; int v[] = { 127, 113, 1 }; CONTROLLA(somma(m, v, 3) == -15 * MANOPOLE_VERSO, "relativa: 127 113 1"); }
	// relativa con spostamento di 64: riconosciuta alla prima ripetizione
	{ Manopola m; int v[] = { 65, 65, 65, 63, 66 }; int s = somma(m, v, 5);
	  CONTROLLA(m.modo == MANOPOLA_RELATIVA_64, "65 65: non riconosciuta come relativa a 64");
	  CONTROLLA(s == 3 * MANOPOLE_VERSO, "relativa 64: 65 65 65 63 66 = %d", s); }
	// confini tra i campi: 15 | 16, 48 | 49, 79 | 80, 112 | 113
	const int confine[8] = { 15, 16, 48, 49, 79, 80, 112, 113 };
	const int modo[8] = { MANOPOLA_RELATIVA, MANOPOLA_ASSOLUTA, MANOPOLA_ASSOLUTA, MANOPOLA_SCONOSCIUTA,
						  MANOPOLA_SCONOSCIUTA, MANOPOLA_ASSOLUTA, MANOPOLA_ASSOLUTA, MANOPOLA_RELATIVA };
	for (int i = 0; i < 8; i++) {
		Manopola m; int p = manopola_passi(m, confine[i]);
		CONTROLLA(m.modo == modo[i], "primo valore %d: modo %d invece di %d", confine[i], m.modo, modo[i]);
		int atteso = modo[i] == MANOPOLA_RELATIVA ? MANOPOLE_VERSO * (confine[i] < 64 ? confine[i] : confine[i] - 128) : 0;
		CONTROLLA(p == atteso, "primo valore %d: %d passi invece di %d", confine[i], p, atteso);
	}
	// una volta capito il modo non cambia piu'
	{ Manopola m; int v[] = { 1, 30 }; CONTROLLA(somma(m, v, 2) == 31 * MANOPOLE_VERSO && m.modo == MANOPOLA_RELATIVA, "relativa resta relativa"); }
	if (errori) { printf("FALLITA: %d errori\n", errori); return 1; }
	printf("manopole: assolute, relative (complemento a due e spostamento di 64) riconosciute\nTUTTO BENE\n");
	return 0;
}
