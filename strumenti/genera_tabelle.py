"""
genera_tabelle.py - tabelle COSTANTI del motore di PSYNTH: scrive ../firmware/motore/tabelle.h

Regola del progetto (dal PPS3): il motore usa solo interi e tabelle costanti nel sorgente, uguali sul PC e
sul Pico. Esponenziali, tangenti e logaritmi si calcolano qui una volta sola; il programma non usa mai
exp/pow/tan, che su librerie diverse potrebbero arrotondare in modo diverso. Per ogni valore arrotondato si
controlla che la parte frazionaria non sia troppo vicina a 0,5 (risultato indipendente dalla libreria).

Unità usate dal motore (le stesse scritte come commento nel file generato):
  - frequenza di campionamento 48 000 Hz;
  - altezza ("passo") in 1/256 di semitono: nota MIDI n = n * 256 (la 69 = 440 Hz);
  - fase degli oscillatori e degli LFO a 32 bit: un giro = 2^32;
  - livelli dell'inviluppo in Q30 (1,0 = 2^30), coefficienti in Q31.

Si lancia dalla cartella strumenti:
    "/c/Program Files/KiCad/10.0/bin/python.exe" -I genera_tabelle.py
"""

import math
import os
import sys

QUI = os.path.dirname(os.path.abspath(__file__))
USCITA = os.path.join(QUI, "..", "firmware", "motore", "tabelle.h")

FC = 48000					# frequenza di campionamento
MARGINE = 1e-6				# distanza minima della parte frazionaria da 0,5
vicini = []


def arrotonda(v, nome):
	"""Come lround() del C per valori positivi (meta' verso l'alto), con il controllo del margine."""
	f = v - math.floor(v)
	if abs(f - 0.5) < MARGINE:
		vicini.append("%s = %.12f" % (nome, v))
	return int(math.floor(v + 0.5))


def tabella(nome_c, tipo, valori, commento, per_riga=8):
	righe = ["// " + r for r in commento.split("\n")]
	righe.append("static const %s %s[%d] = {" % (tipo, nome_c, len(valori)))
	for i in range(0, len(valori), per_riga):
		righe.append("\t" + ", ".join(str(x) for x in valori[i:i + per_riga]) + ",")
	righe.append("};")
	return "\n".join(righe) + "\n"


def freq_nota(n):
	"""Frequenza della nota MIDI n (anche frazionaria), accordatura La = 440 Hz."""
	return 440.0 * 2.0 ** ((n - 69) / 12.0)


def tempo(v, t_min, t_max):
	"""Valore di manopola 0-127 -> tempo, in scala esponenziale da t_min a t_max."""
	return t_min * (t_max / t_min) ** (v / 127.0)


# ------------------------------------------------------------------ altezza -> incremento di fase
# Una sola ottava, la piu' alta (note 120-131,996), in 1/256 di semitono: 12 * 256 = 3072 valori.
# Le ottave sotto si ottengono spostando a destra: incremento = fase_ottava[p % 3072] >> (10 - p / 3072),
# per p da 0 (nota 0) a 132 * 256 - 1. Il valore massimo (~16,7 kHz) sta in 32 bit senza segno.
NOTA_ALTA = 120
fase_ottava = []
for i in range(12 * 256):
	inc = freq_nota(NOTA_ALTA + i / 256.0) * 2.0 ** 32 / FC
	fase_ottava.append(arrotonda(inc, "fase_ottava[%d]" % i))
assert fase_ottava[-1] < 2 ** 32

# ------------------------------------------------------------------ curve dei cursori (come Hera)
# Dal 17/12/2026 (fase 2, decisione dell'utente) le curve dei cursori sono quelle di Hera
# (github.com/jpcima/Hera, emulazione del Juno-60, GPL-3.0-or-later; curve in parte da pendragon-andyh/junox):
# se ne prendono SOLO i numeri (5 punti a cursore 0, 1/4, 1/2, 3/4, 1, interpolati linearmente, come fa
# Hera); il codice e' nostro. Sono stime (fit), non misure di un Juno vero.
def punti(v, p):
	"""Cursore 0-127 -> valore, interpolando linearmente fra i punti p presi a distanze uguali su 0-1."""
	x = v / 127.0 * (len(p) - 1)
	k = min(int(x), len(p) - 2)
	return p[k] + (p[k + 1] - p[k]) * (x - k)


# ------------------------------------------------------------------ inviluppo ADSR
# Ogni campione: livello += ((int64_t)(bersaglio - livello) * k) >> 31  (avvicinamento esponenziale).
# Con k = 1 - e^(-1 / (tau * FC)) il livello dopo n campioni e' esattamente quello di una curva RC.
# Come Hera: l'attacco punta a 1 + 0,632 e arriva a 1,0 esattamente nel tempo del cursore
#   (tau = T / ln(1,632 / 0,632)); decadimento e rilascio hanno tau = T / ln(1,025 / 0,025) = T / ln 41
#   (nel tempo del cursore resta il 2,4% della distanza).
ATT_PUNTI = [0.001, 0.03, 0.24, 0.65, 3.25]			# secondi (Hera: attacco)
CALO_PUNTI = [0.002, 0.096, 0.984, 4.449, 19.783]	# secondi (Hera: decadimento e rilascio)
ATT_PICCO = 1.632
LN_ATT = math.log(ATT_PICCO / 0.632)
LN_CALO = math.log(1.025 / 0.025)


def coeff(tau, nome):
	return arrotonda((1.0 - math.exp(-1.0 / (tau * FC))) * 2.0 ** 31, nome)


env_attacco = [coeff(punti(v, ATT_PUNTI) / LN_ATT, "env_attacco[%d]" % v) for v in range(128)]
env_calo = [coeff(punti(v, CALO_PUNTI) / LN_CALO, "env_calo[%d]" % v) for v in range(128)]

# ------------------------------------------------------------------ LFO
# Velocita' (Hera): 0,3 - 22,22 Hz -> incremento di fase a 32 bit.
# Ritardo (Hera): l'LFO resta a 0 per il tempo di ATTESA, poi ENTRA con una curva RC che punta a 1,03 e
# arriva a 1,0 nel tempo d'entrata (tau = T / ln(1,03 / 0,03)); il coefficiente e' per un blocco di 16
# campioni (l'LFO si aggiorna una volta per blocco). Quando tutti i tasti sono rilasciati l'LFO ESCE in
# 0,1 s (tau = 0,1 / ln 41, verso -0,025, fermandosi a 0).
LFO_PUNTI = [0.3, 0.85, 3.39, 11.49, 22.22]			# Hz
ATTESA_PUNTI = [0.0, 0.0639, 0.85, 1.2, 2.685]		# secondi
ENTRATA_PUNTI = [0.001, 0.053, 0.188, 0.348, 1.15]	# secondi
BLOCCO = 16
lfo_fase = [arrotonda(punti(v, LFO_PUNTI) * 2.0 ** 32 / FC, "lfo_fase[%d]" % v) for v in range(128)]
lfo_attesa = [arrotonda(punti(v, ATTESA_PUNTI) * FC, "lfo_attesa[%d]" % v) for v in range(128)]
lfo_entrata = [arrotonda((1.0 - math.exp(-BLOCCO * math.log(1.03 / 0.03) / (punti(v, ENTRATA_PUNTI) * FC))) * 2.0 ** 31,
						 "lfo_entrata[%d]" % v) for v in range(128)]
LFO_USCITA_K = arrotonda((1.0 - math.exp(-BLOCCO * LN_CALO / (0.1 * FC))) * 2.0 ** 31, "LFO_USCITA_K")

# ------------------------------------------------------------------ livello del VCA
# Hera: guadagno = 0,1 * 10^x (x = cursore 0-1): da -20 dB a 0 dB, lineare in dB. Q15 (1,0 = 32768).
livello_guadagno = [arrotonda(0.1 * 10.0 ** (v / 127.0) * 32768, "livello_guadagno[%d]" % v) for v in range(128)]

# ------------------------------------------------------------------ taglio del filtro
# Hera: taglio = 7,8 Hz * 2^(x * 200/12 ottave): cursore 0-1 = 200 semitoni sopra 7,8 Hz (oltre ~0,7 il
# filtro e' tutto aperto). TAGLIO_ZERO = altezza di 7,8 Hz in 1/256 di semitono (negativa).
TAGLIO_ZERO = -arrotonda(-(69 + 12 * math.log2(7.8 / 440.0)) * 256, "TAGLIO_ZERO")

# ------------------------------------------------------------------ filtro
# Coefficiente G = g / (1 + g), g = tan(pi * fc / Ff), di un passa-basso a un polo "senza ritardo"
# (trapezoidale): i 4 poli del filtro lo usano tutti. Il taglio e' un'altezza come quella delle note
# (stesse unita': 1/256 di semitono), cosi' inviluppo, LFO e tastiera si sommano come nei sintetizzatori
# analogici (convertitore esponenziale). Tabella in passi di 1/8 di semitono (32 unita'), note 0-136
# (8,2 Hz - 21,1 kHz): il motore interpola linearmente tra due valori.
# Due versioni: a 48 kHz e a 96 kHz (filtro sovracampionato x2); si sceglie misurando.
NOTA_FILTRO_MAX = 136


def tab_filtro(ff, nome):
	val = []
	for j in range(NOTA_FILTRO_MAX * 8 + 1):
		g = math.tan(math.pi * freq_nota(j / 8.0) / ff)
		val.append(arrotonda(g / (1.0 + g) * 2.0 ** 31, "%s[%d]" % (nome, j)))
	return val


filtro_g48 = tab_filtro(FC, "filtro_g48")
filtro_g96 = tab_filtro(2 * FC, "filtro_g96")

# ------------------------------------------------------------------ saturazione
# tanh(x) per x = 0-4 in passi di 1/64 (Q30), per la saturazione morbida del filtro; simmetrica
# (tanh(-x) = -tanh(x)), interpolata linearmente; oltre 4 vale circa 1.
satura = [arrotonda(math.tanh(i / 64.0) * 2.0 ** 30, "satura[%d]" % i) for i in range(257)]

# ------------------------------------------------------------------ seno
# Un giro di seno in 1024 passi (+1 per interpolare senza controlli), Q30. L'oscillatore interpola
# linearmente: errore massimo ~5e-6 (-106 dB).
seno = [arrotonda(math.sin(2 * math.pi * i / 1024) * 2.0 ** 30 + 2.0 ** 31, "seno[%d]" % i) - 2 ** 31 for i in range(1025)]

# ------------------------------------------------------------------ glide (portamento)
# Una volta per blocco (FC / 16 = 3000 volte al secondo) l'altezza si avvicina alla nota di una frazione
# fissa, come l'inviluppo: altezza += ((nota - altezza) * k) >> 31. Manopola 0 = niente glide (k massimo,
# la nota si raggiunge subito), 1-127 = 99% del percorso in 10 ms - 4 s.
GLIDE_MIN, GLIDE_MAX = 0.010, 4.0
glide_k = [2 ** 31 - 1]
for v in range(1, 128):
	t = GLIDE_MIN * (GLIDE_MAX / GLIDE_MIN) ** ((v - 1) / 126.0)
	glide_k.append(arrotonda((1.0 - math.exp(-math.log(100.0) / (t * FC / BLOCCO))) * 2.0 ** 31, "glide_k[%d]" % v))

# ------------------------------------------------------------------ scrittura

testa = """// tabelle.h - GENERATO da strumenti/genera_tabelle.py: non modificare a mano.
// Tabelle costanti del motore di PSYNTH (stesse su PC e Pico). Spiegazioni nel generatore.
#pragma once
#include <stdint.h>

constexpr int32_t FREQ_CAMPIONAMENTO = %d;
constexpr int32_t PASSI_SEMITONO     = 256;				// unita' di altezza: 1/256 di semitono
constexpr int32_t PASSO_MAX          = 132 * 256 - 1;	// limite superiore dell'altezza degli oscillatori
constexpr int32_t ENV_UNO            = 1 << 30;			// livello 1,0 dell'inviluppo (Q30)
constexpr int32_t ENV_PICCO_ATTACCO  = %d;		// l'attacco punta a 1,632 e si ferma a 1,0 (Hera)
constexpr int32_t ENV_SOGLIA_FINE    = 1 << 18;			// sotto questo livello (-72 dB) il rilascio finisce
constexpr int32_t FILTRO_PASSO_MAX   = %d * 256;		// limite superiore del taglio del filtro
constexpr int32_t TAGLIO_ZERO        = %d;			// cursore FREQ a 0 = 7,8 Hz (Hera), in 1/256 di semitono
constexpr int32_t LFO_USCITA_K       = %d;		// uscita dell'LFO in 0,1 s, coefficiente Q31 per blocco di 16
constexpr int32_t LFO_BLOCCO         = %d;				// campioni per blocco dell'LFO (lfo_entrata, LFO_USCITA_K)
""" % (FC, arrotonda(ATT_PICCO * 2 ** 30, "ENV_PICCO_ATTACCO"), NOTA_FILTRO_MAX, TAGLIO_ZERO, LFO_USCITA_K, BLOCCO)

corpo = "\n".join([
	tabella("fase_ottava", "uint32_t", fase_ottava,
			"incremento di fase (giro = 2^32) delle note 120-131,996 in 1/256 di semitono;\n"
			"altezza p (0 - PASSO_MAX): fase_ottava[p % 3072] >> (10 - p / 3072)"),
	tabella("env_attacco", "int32_t", env_attacco,
			"coefficiente Q31 dell'attacco (Hera), cursore 0-127 = %s s nei punti 0, 1/4, 1/2, 3/4, 1 (da 0 a 1 puntando a 1,632)"
			% ATT_PUNTI),
	tabella("env_calo", "int32_t", env_calo,
			"coefficiente Q31 di decadimento e rilascio (Hera), cursore 0-127 = %s s (tau = T / ln 41)" % CALO_PUNTI),
	tabella("lfo_fase", "uint32_t", lfo_fase,
			"incremento di fase dell'LFO (Hera), cursore 0-127 = %s Hz" % LFO_PUNTI),
	tabella("lfo_attesa", "uint32_t", lfo_attesa,
			"ritardo dell'LFO (Hera): campioni di attesa a 0, cursore 0-127 = %s s" % ATTESA_PUNTI),
	tabella("lfo_entrata", "int32_t", lfo_entrata,
			"ritardo dell'LFO (Hera): coefficiente Q31 per blocco di 16 dell'entrata (verso 1,03, ferma a 1,0), %s s"
			% ENTRATA_PUNTI),
	tabella("livello_guadagno", "int32_t", livello_guadagno,
			"LEVEL del VCA (Hera): guadagno Q15 = 0,1 * 10^(v / 127), da -20 dB a 0 dB"),
	tabella("filtro_g48", "int32_t", filtro_g48,
			"G = g/(1+g) Q31, g = tan(pi fc / 48000), fc = nota j/8 (taglio in passi da 32 unita' di altezza)"),
	tabella("filtro_g96", "int32_t", filtro_g96,
			"come filtro_g48 ma per il filtro sovracampionato a 96000 Hz"),
	tabella("satura", "int32_t", satura, "tanh(i / 64) in Q30, i = 0-256 (x da 0 a 4)"),
	tabella("seno", "int32_t", seno, "sin(2 pi i / 1024) in Q30, i = 0-1024 (un giro + 1 per interpolare)"),
	tabella("glide_k", "int32_t", glide_k,
			"coefficiente Q31 del glide per blocco di %d campioni, manopola 0 = spento, 1-127 = %g ms - %g s (99%%)"
			% (BLOCCO, GLIDE_MIN * 1000, GLIDE_MAX)),
])

if vicini:
	print("ATTENZIONE: valori troppo vicini a mezzo (l'arrotondamento dipende dalla libreria):")
	for v in vicini:
		print("  " + v)
	sys.exit(1)

os.makedirs(os.path.dirname(USCITA), exist_ok=True)
with open(USCITA, "w", encoding="utf-8", newline="\n") as f:
	f.write(testa + "\n" + corpo)
print("tabelle.h scritto (%d byte di tabelle); nessun valore vicino a mezzo (margine %g)" % (
	4 * (len(fase_ottava) + len(env_attacco) + len(env_calo) + len(lfo_fase) + len(lfo_attesa) + len(lfo_entrata) + len(livello_guadagno)
		 + len(filtro_g48) + len(filtro_g96) + len(satura) + len(seno) + len(glide_k)), MARGINE))
