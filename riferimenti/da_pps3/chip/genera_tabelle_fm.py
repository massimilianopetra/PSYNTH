"""
genera_tabelle_fm.py - tabelle COSTANTI dei chip FM: opl2_tab.h (YM3812) e opll_tab.h (YM2413).

Regola del progetto: emulatore e firmware del Pico usano gli stessi file con la stessa matematica dei
chip, solo interi e tabelle costanti nel sorgente. Le tabelle di logaritmi ed esponenziali si calcolano
qui una volta sola; il programma non usa piu' sin, log2 e pow all'avvio, che su librerie matematiche
diverse (PC, Pico) potrebbero arrotondare in modo diverso.

Per ogni valore arrotondato si controlla anche che la parte frazionaria non sia troppo vicina a 0,5:
cosi' il risultato non dipende dall'ultimo bit della libreria con cui lo si calcola.

Da Emulator/src/video:
    "/c/Program Files/KiCad/10.0/bin/python.exe" -I genera_tabelle_fm.py
"""

import math
import os
import sys

QUI = os.path.dirname(os.path.abspath(__file__))
MARGINE = 1e-6			# distanza minima della parte frazionaria da 0,5
vicini = []


def arrotonda(v, nome):
	"""Come lround() del C per valori positivi (meta' verso l'alto), con il controllo del margine."""
	f = v - math.floor(v)
	if abs(f - 0.5) < MARGINE:
		vicini.append("%s = %.12f" % (nome, v))
	return int(math.floor(v + 0.5))


def tabella(nome_c, tipo, valori, per_riga=16, commento=None):
	"""Testo C di una tabella (anche a 2 dimensioni: lista di liste)."""
	righe = []
	if commento:
		righe.append("// " + commento)
	if isinstance(valori[0], list):
		dim = "[%d][%d]" % (len(valori), len(valori[0]))
		righe.append("static const %s %s%s = {" % (tipo, nome_c, dim))
		for riga in valori:
			righe.append("\t{")
			for i in range(0, len(riga), per_riga):
				righe.append("\t\t" + ", ".join(str(x) for x in riga[i:i + per_riga]) + ",")
			righe.append("\t},")
	else:
		righe.append("static const %s %s[%d] = {" % (tipo, nome_c, len(valori)))
		for i in range(0, len(valori), per_riga):
			righe.append("\t" + ", ".join(str(x) for x in valori[i:i + per_riga]) + ",")
	righe.append("};")
	return "\n".join(righe) + "\n"


def scrivi(nome_file, testa, corpo):
	testo = ("// %s - GENERATO da genera_tabelle_fm.py: non modificare a mano.\n"
			 "// %s\n\n" % (nome_file, testa)) + corpo
	with open(os.path.join(QUI, nome_file), "w", encoding="utf-8", newline="\n") as f:
		f.write(testo)


def log_seno(x, nome):
	"""-log2(sin) del quarto di sinusoide, in 1/256 di ottava (come la ROM del chip)."""
	return arrotonda(-math.log2(math.sin((x + 0.5) * math.pi / 512)) * 256, nome)


# ------------------------------------------------------------------ YM3812

quarto = [log_seno(x, "opl2 quarto[%d]" % x) for x in range(256)]
potenza = [0] * 256
for x in range(256):
	potenza[255 - x] = arrotonda(2.0 ** (x / 256.0) * 1024, "opl2 potenza[%d]" % (255 - x)) << 2

forme = [[0] * 1024 for _ in range(4)]
for i in range(1024):
	j = (~i & 0xFF) if (i & 0x100) else (i & 0xFF)		# il secondo quarto e' lo specchio del primo
	forme[0][i] = quarto[j] | (i & 0x200) << 6			# sinusoide, bit 15 = segno
zero = forme[0][0]
for i in range(1024):
	forme[1][i] = zero if (i & 0x200) else forme[0][i]				# mezza sinusoide
	forme[2][i] = forme[0][i] & 0x7FFF								# sinusoide raddrizzata
	forme[3][i] = zero if (i & 0x100) else forme[0][i] & 0x7FFF		# quarti raddrizzati

scrivi("opl2_tab.h", "Tabelle del YM3812, incluse solo da opl2.cpp.",
	   tabella("forme", "uint16_t", forme,
			   commento="log2 della forma d'onda (1/256 di ottava), bit 15 = segno; "
						"[0] sinusoide, [1] mezza, [2] raddrizzata, [3] quarti") + "\n" +
	   tabella("potenza", "uint16_t", potenza,
			   commento="esponenziale: (2^(1 - x/256) in 11 bit) x 4, per x = 0-255"))

# ------------------------------------------------------------------ YM2413

espo = [arrotonda((2.0 ** (x / 256.0) - 1) * 1024, "opll espo[%d]" % x) for x in range(256)]
seno = [[0] * 1024 for _ in range(2)]
for x in range(256):
	s = log_seno(x, "opll seno[%d]" % x)
	seno[0][x] = s						# primo quarto
	seno[0][511 - x] = s				# secondo quarto, simmetrico
for x in range(512):
	seno[0][512 + x] = 0x8000 | seno[0][x]		# meta' negativa
	seno[1][x] = seno[0][x]
	seno[1][512 + x] = 0x0FFF					# mezza onda: la meta' negativa tace

# scala di tastiera in ottavi di dB (esatti: tutti multipli di 0,125 dB)
KSL_8DB = [0, 72, 96, 111, 120, 129, 135, 141, 144, 150, 153, 156, 159, 162, 165, 168]
ksl = [[0] * 4 for _ in range(128)]
for blocco in range(8):
	for f in range(16):
		db2 = int((KSL_8DB[f] * 2 - 48 * (7 - blocco)) / 8)		# mezzi dB, troncati verso lo zero
		for k in range(4):
			ksl[blocco << 4 | f][k] = 0 if (k == 0 or db2 <= 0) else (db2 >> (3 - k)) * 8 // 3

onda_am = []				# tremolo: sale da 0 a 13 e torna giu' (13 resta 3 passi, lo 0 finale 7)
for v in range(13):
	onda_am += [v] * 8
onda_am += [13] * 3
for v in range(12, 0, -1):
	onda_am += [v] * 8
onda_am += [0] * 7

FORMA = [0, 1, 2, 1, 0, -1, -2, -1]		# vibrato: 0, r/2, r, r/2, 0, -r/2, -r, -r/2
vibrato = [[(int(f / 2) * r if f in (2, -2) else f * (r >> 1)) for f in FORMA] for r in range(8)]

scrivi("opll_tab.h", "Tabelle del YM2413, incluse solo da opll.cpp.",
	   tabella("seno", "uint16_t", seno,
			   commento="log2 della sinusoide (1/256 di ottava), bit 15 = segno; [1] = mezza onda") + "\n" +
	   tabella("espo", "uint16_t", espo, commento="(2^(x/256) - 1) x 1024") + "\n" +
	   tabella("ksl", "uint16_t", ksl, commento="scala di tastiera [BLOCCO << 4 | F-NUM >> 5][KSL]") + "\n" +
	   tabella("onda_am", "uint8_t", onda_am, per_riga=24, commento="tremolo") + "\n" +
	   tabella("vibrato", "int8_t", vibrato, commento="scarto di F-NUM [F-NUM >> 6][fase]"))

if vicini:
	print("ATTENZIONE: valori troppo vicini a mezzo (l'arrotondamento dipende dalla libreria):")
	for v in vicini:
		print("  " + v)
	sys.exit(1)
print("opl2_tab.h e opll_tab.h scritti; nessun valore vicino a mezzo (margine %g)" % MARGINE)
