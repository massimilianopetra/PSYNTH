"""
genera_grafica.py - tabelle per le curve del display di PSYNTH: scrive ../firmware/strumento/grafica_tabelle.h

Come per il motore, sul Pico niente exp/log all'avvio: le forme delle curve sono tabelle costanti.

- CURVA_ATTACCO: forma dell'attacco dell'ADSR, normalizzata sul suo tempo: l'inviluppo punta a 1,76 e si
  ferma a 1,0 (Juno-60 misurato, inviluppo.h), quindi livello(t) = 1,76 (1 - (0,76/1,76)^t) per t = 0..1.
  65 punti, Q15 (1,0 = 32768).
- CURVA_CALO: forma indicativa di decadimento e rilascio (curve RC): resto(t) = (1/41)^t.
  65 punti, Q15. Lo stesso disegno vale per ogni tempo: cambia solo la larghezza sul display.
- PASSO_xxx_HZ: altezze (1/256 di semitono, La = nota 69 = 440 Hz) delle righe della griglia del filtro.

    "/c/Program Files/KiCad/10.0/bin/python.exe" -I genera_grafica.py
"""

import math
import os

QUI = os.path.dirname(os.path.abspath(__file__))
USCITA = os.path.join(QUI, "..", "firmware", "strumento", "grafica_tabelle.h")
PUNTI = 64


def q15(v):
	return int(math.floor(v * 32768 + 0.5))


PICCO = 1.76		# come ENV_PICCO in genera_tabelle.py
attacco = [q15(PICCO * (1 - ((PICCO - 1) / PICCO) ** (i / PUNTI))) for i in range(PUNTI + 1)]
calo = [q15((1 / 41) ** (i / PUNTI)) for i in range(PUNTI + 1)]
assert attacco[0] == 0 and attacco[-1] == 32768 and calo[0] == 32768


def passo(f):
	return int(math.floor((69 + 12 * math.log2(f / 440.0)) * 256 + 0.5))


def tabella(nome, valori, commento):
	r = ["// " + commento, "static const int32_t %s[%d] = {" % (nome, len(valori))]
	for i in range(0, len(valori), 13):
		r.append("\t" + ", ".join(str(v) for v in valori[i:i + 13]) + ",")
	r.append("};")
	return "\n".join(r) + "\n"


testo = """// grafica_tabelle.h - GENERATO da strumenti/genera_grafica.py: non modificare a mano.
// Forme delle curve del display (spiegazioni nel generatore).
#pragma once
#include <stdint.h>

constexpr int CURVA_PUNTI = %d;
constexpr int32_t PASSO_100_HZ = %d, PASSO_1_KHZ = %d, PASSO_10_KHZ = %d;

""" % (PUNTI, passo(100), passo(1000), passo(10000))
testo += tabella("CURVA_ATTACCO", attacco, "livello dell'attacco 1,76 (1 - (0,76/1,76)^t), t = i / CURVA_PUNTI, Q15") + "\n"
testo += tabella("CURVA_CALO", calo, "resto del decadimento o del rilascio (1/41)^t, t = i / CURVA_PUNTI, Q15")

with open(USCITA, "w", newline="\n") as f:
	f.write(testo)
print("scritto", os.path.normpath(USCITA))
