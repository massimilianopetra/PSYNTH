# misura_lfo.py - misura l'LFO nelle registrazioni del Juno-60 (resource/juno60_registrazioni/LFO) e nelle
# stesse prove suonate dal nostro motore (suona_prove.cpp, gruppo lfo). Solo un attrezzo sul PC (numpy).
#
#   "$PY" -I misura_lfo.py [--curva] FILE.wav ...
#
# Per ogni file tre serie nel tempo (passo 5 ms), dal tratto in cui la nota suona:
#   altezza  scarto in semitoni dalla nota media: fondamentale isolata con un filtro (FFT, +-40% attorno alla
#            nota), fase analitica (Hilbert), derivata = frequenza istantanea, media su 2 ms
#   larghezza parte del periodo sopra il livello di mezzo, periodo per periodo (PWM)
#   taglio   ottave rispetto alla mediana: stimato a ogni finestra di 40 ms dalle armoniche dispari della quadra
#            (ideale 1/n) con la risposta di 4 poli 1/(1+(f/fc)^2)^2, dove le armoniche stanno sopra il fondo
# Poi, per la serie che si muove di piu': velocita' dell'LFO (Hz, dai passaggi per lo zero della serie
# levigata), picco (meta' dell'escursione da cresta a cresta, nel secondo finale), forma (quanto tempo sta
# nel 20% vicino alle creste: triangolo ~0,2, seno ~0,3, quadra ~1) e, per il ritardo, l'ampiezza nel tempo:
# primo istante sopra il 10% del pieno ("muto fino a") e tempo dal 10% al 90% ("salita").
import sys, os
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))	# misura.py accanto (con -I non c'e')
from misura import leggi_wav

CURVA = "--curva" in sys.argv
PASSO = 0.005


def tratto(x, fs):			# inizio e fine della nota: sopra -30 dB dal massimo (RMS su 10 ms)
	n = int(0.01 * fs)
	r = np.sqrt(np.convolve(x * x, np.ones(n) / n, mode="same"))
	su = np.nonzero(r > r.max() * 10 ** (-30 / 20))[0]
	return su[0], su[-1]


def altezza(x, fs, a, b):
	seg = x[a:b]
	N = len(seg)
	F = np.fft.rfft(seg * np.hanning(N))
	f = np.fft.rfftfreq(N, 1 / fs)
	f0 = f[np.argmax(np.abs(F) * (f > 50))]
	X = np.fft.fft(seg)
	ff = np.fft.fftfreq(N, 1 / fs)
	X[(ff < f0 * 0.6) | (ff > f0 * 1.4)] = 0				# solo frequenze positive vicino alla fondamentale
	z = np.fft.ifft(X * 2)
	fase = np.unwrap(np.angle(z))
	fi = np.diff(fase) * fs / (2 * np.pi)
	m = int(0.002 * fs)
	fi = np.convolve(fi, np.ones(m) / m, mode="same")
	t = np.arange(len(fi)) / fs
	tt = np.arange(0.02, t[-1] - 0.02, PASSO)
	v = np.interp(tt, t, fi)
	return tt, 12 * np.log2(v / np.median(v)), f0


def larghezza(x, fs, a, b, f0):
	seg = x[a:b] - np.convolve(x[a:b], np.ones(int(fs / f0)) / int(fs / f0), mode="same")
	su = seg > 0
	salite = np.nonzero(su[1:] & ~su[:-1])[0]
	tt, ll = [], []
	for i in range(len(salite) - 1):
		p, q = salite[i], salite[i + 1]
		tt.append((p + q) / 2 / fs); ll.append(su[p:q].mean())
	tt, ll = np.array(tt), np.array(ll)
	g = np.arange(0.02, tt[-1] - 0.02, PASSO) if len(tt) > 2 else np.array([0.0])
	return g, np.interp(g, tt, ll) if len(tt) > 2 else np.zeros(1)


def taglio(x, fs, a, b, f0):
	N = int(0.04 * fs)
	w = np.hanning(N)
	tt, cc = [], []
	prove = 2 ** np.arange(np.log2(100), np.log2(20000), 1 / 24)
	for i in range(a, b - N, int(PASSO * fs)):
		p = np.abs(np.fft.rfft(x[i:i + N] * w))
		k = lambda h: int(round(f0 * h * N / fs))
		hs = [h for h in range(1, 40, 2) if k(h) + 2 < len(p)]
		amp = np.array([p[k(h) - 2:k(h) + 3].max() for h in hs])
		ok = amp > amp.max() * 10 ** (-60 / 20)
		if amp.max() <= 0 or not ok.any():		# finestra muta (filtro chiuso del tutto): tiene il valore di prima
			if cc: tt.append((i + N / 2 - a) / fs); cc.append(cc[-1])
			continue
		h = np.array(hs)[ok]; lv = 20 * np.log10(amp[ok] * np.array(hs)[ok])		# tolta la pendenza 1/n
		lv -= lv[0]
		err = [np.sum((lv - (-40 * np.log10(1 + (f0 * h / fc) ** 2) + 40 * np.log10(1 + (f0 / fc) ** 2))) ** 2) for fc in prove]
		tt.append((i + N / 2 - a) / fs); cc.append(np.log2(prove[int(np.argmin(err))]))
	cc = np.array(cc)
	return np.array(tt), cc - np.median(cc)


def descrivi(tt, v, unita):
	m = 3									# 15 ms: solo per i passaggi per lo zero; il picco dalla serie intera
	vl = np.convolve(v, np.ones(m) / m, mode="same")
	fine = v[tt > tt[-1] - 1.0] if tt[-1] > 1.2 else v
	picco = (np.percentile(fine, 98) - np.percentile(fine, 2)) / 2
	centro = (np.percentile(fine, 98) + np.percentile(fine, 2)) / 2
	if picco < 1e-3: return "fermo (picco %.4f %s)" % (picco, unita), None
	c = vl - centro
	zz = np.nonzero((c[1:] > 0) & (c[:-1] <= 0))[0]
	if len(zz) > 2:						# LFO lento: la finestra per il picco copre almeno 1,2 giri
		giro = (tt[zz[-1]] - tt[zz[0]]) / (len(zz) - 1)
		if 1.2 * giro > 1.0:
			fine = v[tt > max(0.3, tt[-1] - 1.2 * giro)]
			picco = (np.percentile(fine, 98) - np.percentile(fine, 2)) / 2
			centro = (np.percentile(fine, 98) + np.percentile(fine, 2)) / 2
	zz = zz[tt[zz] > tt[-1] / 3] if len(zz) > 4 else zz
	hz = (len(zz) - 1) / (tt[zz[-1]] - tt[zz[0]]) if len(zz) > 2 else 0.0
	if hz == 0:			# meno di due giri: il picco dello spettro
		F = np.abs(np.fft.rfft((c - c.mean()) * np.hanning(len(c)), 8 * len(c))); f = np.fft.rfftfreq(8 * len(c), PASSO)
		hz = f[np.argmax(F[1:]) + 1]
	creste = np.mean(np.abs(fine - centro) > 0.8 * picco)
	# ampiezza nel tempo: inviluppo = massimo di |c| su un giro (scorrevole)
	g = max(3, int(1 / max(hz, 0.2) / PASSO))
	inv = np.array([np.abs(c[max(0, i - g // 2):i + g // 2 + 1]).max() for i in range(len(c))])
	pieno = np.median(inv[tt > tt[-1] - 1.0])
	s10 = np.nonzero(inv > 0.1 * pieno)[0]; s90 = np.nonzero(inv > 0.9 * pieno)[0]
	t10 = tt[s10[0]] if len(s10) else -1; t90 = tt[s90[0]] if len(s90) else -1
	return ("LFO %6.3f Hz  picco %7.3f %s  centro %+.3f  creste %.2f  muto fino a %.2f s  salita %.2f s" %
			(hz, picco, unita, centro, creste, t10, t90 - t10)), inv


for nome in [a for a in sys.argv[1:] if not a.startswith("--")]:
	x, fs, _ = leggi_wav(nome)
	x = x.mean(axis=1) if x.ndim > 1 else x
	a, b = tratto(x, fs)
	ta, va, f0 = altezza(x, fs, a, b)
	tl, vl = larghezza(x, fs, a, b, f0)
	tc, vc = taglio(x, fs, a, b, f0)
	corto = nome.replace("\\", "/").split("/")[-1]
	print("%s  (nota %.1f Hz, %.2f s)" % (corto, f0, (b - a) / fs))
	for et, (tt, v, u) in (("altezza  ", (ta, va, "semitoni")), ("larghezza", (tl, vl, "")), ("taglio   ", (tc, vc, "ottave"))):
		testo, inv = descrivi(tt, v, u)
		if u == "": testo += "  (media %.3f)" % np.mean(v)
		print("   %s %s" % (et, testo))
		if CURVA and inv is not None:
			print("      ampiezza ogni 0,05 s: " + " ".join("%.2f" % inv[np.argmin(abs(tt - s))] for s in np.arange(0, tt[-1], 0.05)))
