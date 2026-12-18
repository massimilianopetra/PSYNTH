"""converti_banco8_kr106.py - porta i suoni nostri del banco 8 (81-88, firmware/strumento/suoni.h) dalle curve di
Hera a quelle del KR-106 (17/12/2026), cosi' suonano come prima: per ogni cursore si cerca il valore 0-127 che con
le curve nuove da' lo stesso tempo, la stessa frequenza o la stessa profondita' di prima. Si usa una volta sola.

  "/c/Program Files/KiCad/10.0/bin/python.exe" -I converti_banco8_kr106.py   (dalla cartella strumenti)
"""
import math
import os
import re

QUI = os.path.dirname(os.path.abspath(__file__))
SUONI = os.path.join(QUI, "..", "firmware", "strumento", "suoni.h")


def punti(v, p):
	x = v / 127.0 * (len(p) - 1)
	k = min(int(x), len(p) - 2)
	return p[k] + (p[k + 1] - p[k]) * (x - k)


def undici(v, p, log=False):
	x = v / 127.0 * 10
	k = min(int(x), 9)
	f = x - k
	if log:
		return math.exp(math.log(p[k]) + f * (math.log(p[k + 1]) - math.log(p[k])))
	return p[k] + f * (p[k + 1] - p[k])


# --- curve di Hera (prima)
def h_attacco(v): return punti(v, [0.001, 0.03, 0.24, 0.65, 3.25])			# tempo fino a 1,0
def h_calo(v): return punti(v, [0.002, 0.096, 0.984, 4.449, 19.783]) / math.log(41)	# tau
def h_taglio(v): return 7.8 * 2 ** (v * 200 / 12 / 127)
def h_inv(v): return 144 * v / 127
def h_lfo_filtro(v): return 36 * v / 127
def h_vibrato(v): return 3 * v / 127
def h_lfo(v): return punti(v, [0.3, 0.85, 3.39, 11.49, 22.22])
def h_ritardo(v): return punti(v, [0.0, 0.0639, 0.85, 1.2, 2.685]) + punti(v, [0.001, 0.053, 0.188, 0.348, 1.15])


# --- curve del KR-106 (dopo)
ATT_TAU = [0.000558, 0.001674, 0.008762, 0.029468, 0.064015, 0.120998, 0.238481, 0.495993, 0.607950, 1.392486, 1.674332]
def k_attacco(v): return undici(v, ATT_TAU, True) * math.log(1.2 / 0.2)
def k_calo(v): s = v / 127; return 0.003577 * math.exp(12.946 * s - 5.0638 * s * s)
def k_taglio(v): return 28 * math.exp(7.262 * v / 127)
def k_inv(v): return 6.931 / math.log(2) * 12 * v / 127
def k_lfo_filtro(v): return 36 * (v / 127) ** 1.2
def k_vibrato(v): return undici(v, [0.0, 0.041, 0.132, 0.198, 0.289, 0.405, 0.487, 0.940, 1.440, 2.053, 2.526])
def k_lfo(v):
	s = v / 127
	a = (10 ** (2 * s) - 1) / 99
	su, giu = (1 - a) * 50000 + 4700, a * 50000 + 330
	return 13.5 / (su * (1 / su + 1 / giu + 1 / 150000)) / (4 * 13.5 * 33 / 47 * 1e-7 * 150000)
def k_ritardo(v): return 3 * 1.5 * v / 127			# 95% dell'entrata
def k_sub(v): return 0 if v == 0 else undici(v, [0.00285, 0.00285, 0.02512, 0.05820, 0.09661, 0.15139, 0.20654, 0.44158, 0.66834, 0.88106, 1.0]) * 0.5942 / 0.5
def k_rumore(v):
	if v == 0: return 0
	d = v / 127 - 0.112
	return 1.126 * (math.sqrt(d * d + 0.0227 ** 2) + d) / 2


def cerca(valore, curva, log=False):
	"""Il cursore 0-127 la cui curva nuova si avvicina di piu' a valore."""
	if valore <= 0:
		return 0
	def scarto(v):
		c = curva(v)
		if log:
			return abs(math.log(max(c, 1e-9)) - math.log(valore))
		return abs(c - valore)
	return min(range(128), key=scarto)


# colonne di una riga (ordine di PARAMETRI, parametri.h)
SUB, RUM, TAG, INV, LFO_F, FA, FD, FR, A, D, R, LFO_V, RIT, VIB = 3, 4, 9, 11, 13, 16, 17, 19, 20, 21, 23, 27, 28, 29


def converti(v):
	n = list(v)
	n[SUB] = cerca(v[SUB] / 127, k_sub)
	n[RUM] = cerca(v[RUM] / 127, k_rumore)
	n[TAG] = cerca(h_taglio(v[TAG]), k_taglio, True)
	n[INV] = cerca(h_inv(v[INV]), k_inv)
	n[LFO_F] = cerca(h_lfo_filtro(v[LFO_F]), k_lfo_filtro)
	for c in (FA, A):
		n[c] = cerca(h_attacco(v[c]), k_attacco, True)
	for c in (FD, FR, D, R):
		n[c] = cerca(h_calo(v[c]), k_calo, True)
	n[LFO_V] = cerca(h_lfo(v[LFO_V]), k_lfo, True)
	n[RIT] = cerca(h_ritardo(v[RIT]), k_ritardo) if v[RIT] else 0
	n[VIB] = cerca(h_vibrato(v[VIB]), k_vibrato)
	return n


testo = open(SUONI, encoding="utf-8", newline="").read()
inizio = testo.index("\t// banco 8")
fine = testo.index("};", inizio)
parte = testo[inizio:fine]


def sostituisci(m):
	vecchi = [int(x) for x in m.group(2).split(",")]
	nuovi = converti(vecchi)
	print("%-12s %s" % (m.group(1), " ".join("%d>%d" % (a, b) for a, b in zip(vecchi, nuovi) if a != b)))
	return m.group(1) + "{" + ",".join("%3d" % x for x in nuovi) + " }"


parte = re.sub(r'(riga\("[^"]*",\s*)\{([^}]*)\}', sostituisci, parte)
open(SUONI, "w", encoding="utf-8", newline="").write(testo[:inizio] + parte + testo[fine:])
