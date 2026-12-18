# misura_chorus.py - misura il chorus nelle registrazioni del Juno-60 (resource/juno60_registrazioni/Chorus:
# La basso tenuto, chorus spento / I / II / I+II, stereo) e nelle stesse prove suonate dal nostro motore
# (suona_prove.cpp, gruppo chorus). Solo un attrezzo sul PC (numpy).
#
#   "$PY" -I misura_chorus.py [--curva] FILE.wav ...
#
# Metodo (18/12/2026): ogni armonica h di un canale e' "secco + copia ritardata". Demodulata alla sua frequenza
# (media su un periodo esatto della nota, ogni 2 ms) diventa un numero complesso A(t) = c (1 + g e^(-i 2 pi h f0
# tau(t))): il secco c e' fermo (f0 cercata finche' la media di A e' massima), la copia gira attorno a c su un
# arco: centro c e raggio dal cerchio che passa meglio per i punti (minimi quadrati, Kasa), anche se l'arco e'
# solo un pezzo di giro.
#   g      = |A - c| / |c|: livello della copia rispetto al secco, per armonica (scende con h = filtro della linea)
#   tau(t) = ritardo della copia, dall'angolo (la nota a 110 Hz ha il periodo di 9,1 ms, piu' del ritardo
#            massimo: niente ambiguita' con h = 1). Se il ritardo si muove poco (I+II) l'arco sull'armonica 1 e'
#            troppo corto: l'escursione si legge sull'armonica con l'arco piu' vicino a 2 radianti (fino a 8) e
#            il centro resta quello letto sull'armonica 1.
# Poi: velocita' (passaggi per il centro), ritardo minimo e massimo (percentili 2 e 98), forma (tempo vicino
# alle creste) e quanto i due canali vanno in senso opposto (correlazione di tau sinistro e destro).
import sys, os
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))	# misura.py accanto (con -I non c'e')
from misura import leggi_wav

CURVA = "--curva" in sys.argv
PASSO = 0.002


def tratto(x, fs):
	m = np.abs(x).max(axis=1)
	su = np.nonzero(m > 0.02 * m.max())[0]
	return su[0] + int(0.3 * fs), su[-1] - int(0.1 * fs)		# senza attacco e rilascio


def demodula(v, fs, f, h):
	n = len(v)
	t = np.arange(n) / fs
	z = v * np.exp(-2j * np.pi * h * f * t)
	P = fs / f								# un periodo esatto (frazionario): media con i bordi pesati
	k = int(P); fr = P - k
	cs = np.concatenate([[0], np.cumsum(z)])
	centri = np.arange(int(P) + 2, n - int(P) - 2, int(PASSO * fs))
	a = centri - k // 2
	s = cs[a + k] - cs[a] + fr * z[np.minimum(a + k, n - 1)]
	return centri / fs, s / P


def f0_esatta(v, fs):
	N = len(v); F = np.abs(np.fft.rfft(v * np.hanning(N))); fr = np.fft.rfftfreq(N, 1 / fs)
	g = fr[np.argmax(F * (fr > 50))]
	sub = v[::1]
	best, bf = -1, g
	for f in np.arange(g - 0.5, g + 0.5, 0.005):
		tt, A = demodula(sub, fs, f, 1)
		m = abs(A.mean())
		if m > best: best, bf = m, f
	return bf


def cerchio(A):
	# x^2 + y^2 + D x + E y + F = 0 ai minimi quadrati (Kasa)
	x, y = A.real, A.imag
	M = np.column_stack([x, y, np.ones_like(x)])
	D, E, F = np.linalg.lstsq(M, -(x * x + y * y), rcond=None)[0]
	c = complex(-D / 2, -E / 2)
	return c, np.sqrt(max(abs(c) ** 2 - F, 0.0))


def canale(v, fs, f0):
	ris = {}
	for h in range(1, 9):
		tt, A = demodula(v, fs, f0, h)
		c, r = cerchio(A[::5])
		w = (A - c) / c
		ris[h] = (tt, r / abs(c), np.unwrap(np.angle(w)))
	tt, g1, ph = ris[1]
	tau = -ph / (2 * np.pi * f0)
	tau -= np.floor(np.median(tau) * f0) / f0				# riportato nel primo periodo (h = 1: assoluto)
	arco = {h: np.ptp(ris[h][2]) for h in ris}
	hb = 1 if arco[1] > 1.0 else min(ris, key=lambda h: abs(arco[h] - 2.0))
	if hb != 1:												# escursione dall'armonica hb, centro da h = 1
		tb = -ris[hb][2] / (2 * np.pi * hb * f0)
		tau = tb - np.median(tb) + np.median(tau)
	return tt, tau, {h: ris[h][1] for h in ris}, hb


def descrivi(tt, tau):
	m = int(0.01 / PASSO)
	tl = np.convolve(tau, np.ones(m) / m, mode="same")[m:-m]; t2 = tt[m:-m]
	lo, hi = np.percentile(tl, 2), np.percentile(tl, 98)
	c = tl - (lo + hi) / 2
	zz = np.nonzero((c[1:] > 0) & (c[:-1] <= 0))[0]
	hz = (len(zz) - 1) / (t2[zz[-1]] - t2[zz[0]]) if len(zz) > 2 else float("nan")
	creste = np.mean(np.abs(c) > 0.8 * (hi - lo) / 2)
	return hz, lo, hi, creste, tl, t2


for nome in [a for a in sys.argv[1:] if not a.startswith("--")]:
	x, fs, _ = leggi_wav(nome)
	a, b = tratto(x, fs)
	L, R = x[a:b, 0], x[a:b, 1]
	rms = lambda v: 20 * np.log10(np.sqrt((v ** 2).mean()) + 1e-12)
	corto = nome.replace("\\", "/").split("/")[-1]
	f0 = f0_esatta(L + R, fs)
	print("%s  (f0 %.3f Hz, %.1f s)  livello L %.2f R %.2f dBFS  correlazione L-R %.3f" % (corto, f0, (b - a) / fs, rms(L), rms(R), np.corrcoef(L, R)[0, 1]))
	taus = []
	for nc, v in (("sinistro", L), ("destro  ", R)):
		tt, tau, g, hb = canale(v, fs, f0)
		hz, lo, hi, creste, tl, t2 = descrivi(tt, tau)
		taus.append(tl)
		if g[1] < 0.02:
			print("   %s nessuna copia (g %.3f)" % (nc, g[1])); taus[-1] = None; continue
		print("   %s copia/secco g h1-h8: %s   LFO %.3f Hz  ritardo %.3f - %.3f ms (centro %.3f, +-%.3f; arm. %d)  creste %.2f"
			  % (nc, " ".join("%.2f" % g[h] for h in range(1, 9)), hz, lo * 1e3, hi * 1e3, (lo + hi) / 2 * 1e3, (hi - lo) / 2 * 1e3, hb, creste))
		if CURVA: print("      ritardo ogni 0,1 s (ms): " + " ".join("%.2f" % (tl[np.argmin(abs(t2 - s))] * 1e3) for s in np.arange(t2[0], t2[-1], 0.1)))
	if taus[0] is not None and taus[1] is not None:
		n = min(len(taus[0]), len(taus[1]))
		print("   sinistro e destro: correlazione dei ritardi %+.3f (-1 = in senso opposto)" % np.corrcoef(taus[0][:n], taus[1][:n])[0, 1])
