"""
converti_banco8.py - porta i suoni NOSTRI del banco 8 (81-88) dalle curve vecchie (prima del 17/12/2026,
tarati a orecchio) alle curve di Hera, cercando per ogni cursore il valore nuovo che da' lo stesso tempo,
la stessa frequenza o la stessa profondita'. I 56 suoni del Juno (banchi 1-7) restano i valori del libro.
Si lancia una volta sola (riscrive firmware/strumento/suoni.h):
    "/c/Program Files/KiCad/10.0/bin/python.exe" -I converti_banco8.py
"""
import math, os, re
QUI = os.path.dirname(os.path.abspath(__file__))
SUONI = os.path.join(QUI, "..", "firmware", "strumento", "suoni.h")

def punti(v, p):
	x = v / 127.0 * (len(p) - 1); k = min(int(x), len(p) - 2)
	return p[k] + (p[k + 1] - p[k]) * (x - k)

def vicino(f, bersaglio, log=True):
	"""il valore 0-127 con f(v) piu' vicino al bersaglio (in scala logaritmica se log)"""
	d = (lambda v: abs(math.log(max(f(v), 1e-9)) - math.log(max(bersaglio, 1e-9)))) if log else (lambda v: abs(f(v) - bersaglio))
	return min(range(128), key=d)

# curve vecchie
att_v = lambda v: 0.001 * 3000 ** (v / 127)						# s, da 0 a 1
calo_v = lambda v: 0.002 * 6000 ** (v / 127) / math.log(100)		# tau in s
lfo_v = lambda v: 0.1 * 300 ** (v / 127)							# Hz
rit_v = lambda v: 0 if v == 0 else 0.005 * 600 ** ((v - 1) / 126)	# s (rampa)
# curve nuove (Hera)
att_n = lambda v: punti(v, [0.001, 0.03, 0.24, 0.65, 3.25])
calo_n = lambda v: punti(v, [0.002, 0.096, 0.984, 4.449, 19.783]) / math.log(41)
lfo_n = lambda v: punti(v, [0.3, 0.85, 3.39, 11.49, 22.22])
rit_n = lambda v: punti(v, [0.0, 0.0639, 0.85, 1.2, 2.685]) + punti(v, [0.001, 0.053, 0.188, 0.348, 1.15])
ZERO = 69 + 12 * math.log2(7.8 / 440)								# nota di 7,8 Hz

def converti(r):
	n = list(r)
	# filtro: taglio (vecchio: nota v*136/127 sopra la nota 0) -> nuovo (200 semitoni sopra 7,8 Hz + RES)
	nota = r[9] * 136 / 127
	n[9] = max(0, min(127, round((nota - ZERO - r[10] * 6 / 127) * 127 / 200)))
	n[11] = min(127, round(96 * (r[11] / 127) ** 2 * 127 / 144))		# ENV: quadratico 96 -> lineare 144
	n[13] = min(127, round(24 * (r[13] / 127) ** 2 * 127 / 36))		# LFO -> VCF: quadratico 24 -> lineare 36
	n[29] = min(127, round(12 * (r[29] / 127) ** 2 * 127 / 3))			# vibrato: quadratico 12 -> lineare 3
	g = (r[7] + (r[7] == 127)) / 128									# livello: lineare -> -20..0 dB
	n[7] = 0 if g <= 0.1 else min(127, round(127 * math.log10(g / 0.1)))
	for i in (16, 20):													# attacchi
		n[i] = vicino(att_n, att_v(r[i]))
	for i in (17, 19, 21, 23):											# decadimenti e rilasci
		n[i] = vicino(calo_n, calo_v(r[i]))
	n[27] = vicino(lfo_n, lfo_v(r[27]))
	n[28] = 0 if r[28] == 0 else vicino(rit_n, rit_v(r[28]))
	return n

s = open(SUONI, encoding="utf-8").read()
i = s.index("\t// banco 8")
testa, coda = s[:i], s[i:]
def riga(m):
	v = [int(x) for x in m.group(3).split(",")]
	n = converti(v)
	print("%-12s" % m.group(1), " ".join("%s:%d->%d" % (k, a, b) for k, a, b in zip(
		"FOR LAR PWM SUB RUM OTT GLI LIV PA TAG RIS INV POL LFO TAS VEL fA fD fS fR A D S R VEL VCA F RAT RIT VIB UNI DES CHO LNK".split(), v, n) if a != b))
	return 'riga("%s",%s{%s })' % (m.group(1), m.group(2), ",".join("%3d" % x for x in n))
coda = re.sub(r'riga\("([^"]+)",(\s*)\{([^}]*)\}\)', riga, coda, count=8)
open(SUONI, "w", encoding="utf-8", newline="\n").write(testa + coda)
