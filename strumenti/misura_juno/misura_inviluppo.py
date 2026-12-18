# misura_inviluppo.py - misura l'inviluppo (il volume nel tempo) di una nota: registrazioni del Juno-60 vero
# (resource/juno60_registrazioni/Envelope) e le stesse prove suonate dal nostro motore (suona_prove.cpp).
# Solo un attrezzo sul PC (numpy): non entra nel firmware.
#
#   "$PY" -I misura_inviluppo.py FILE.wav ...           una riga per file
#   "$PY" -I misura_inviluppo.py --curva FILE.wav ...   in piu': il livello a tempi fissi dall'inizio della nota
#   "$PY" -I misura_inviluppo.py --pwm FILE.wav ...     in piu': la larghezza dell'impulso nel tempo
#
# Inviluppo = valore efficace su 2,5 ms (un'onda quadra ha lo stesso valore efficace in ogni tratto: niente
# ondulazioni), in dB rispetto al PICCO della nota (alcune registrazioni hanno un volume diverso).
#   fondo    rumore di fondo (2 percentile), dB dal picco; soglia = il piu' alto fra -60 dB e fondo + 10 dB
#   inizio   primo istante sopra la soglia (sul segnale senza la media mobile, che anticipa di ~12 ms)
#   salita   tempi dall'inizio per arrivare a -40 / -20 / -6 / -1 dB dal picco e al picco
#   prima    livello subito prima dell'ultima discesa che arriva al silenzio (pendenza sotto -0,5 dB/s, media
#            su 200 ms), dB dal picco: con il tasto tenuto e il sostegno e' il livello di sostegno
#   lascia   primo istante, dall'inizio, in cui l'ultima discesa e' 1 dB sotto "prima" (non dipende dall'istante
#            esatto in cui il tasto e' stato lasciato, che nelle registrazioni non si conosce)
#   discesa  tempi da "lascia" per arrivare a 3 / 6 / 10 / 20 / 40 dB sotto "prima" (se sopra il fondo)
#   fine     ultimo istante sopra la soglia, dall'inizio
# Larghezza dell'impulso (--pwm): dal rapporto fra seconda armonica e fondamentale, |H2/H1| = cos(pi d)
# per un impulso di larghezza d (0-50%), su finestre di 40 ms.
import sys
import math
import os
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))	# misura.py accanto (con -I non c'e')
import misura as M

TEMPI_CURVA = [0.001, 0.003, 0.01, 0.03, 0.1, 0.2, 0.3, 0.5, 1, 1.5, 2, 3, 4, 6, 8, 10, 12, 15, 20]


def inviluppo(m, fs, finestra=0.0025, passo=0.0005):
	w, h = max(1, int(fs * finestra)), max(1, int(fs * passo))
	c = np.concatenate([[0.0], np.cumsum(m * m)])
	i = np.arange(0, len(m) - w, h)
	e = np.sqrt((c[i + w] - c[i]) / w)
	t = (i + w / 2) / fs
	return t, e


def primo(t, cond):
	k = np.nonzero(cond)[0]
	return float(t[k[0]]) if len(k) else float("nan")


def misura(nome):
	x, fs, _ = M.leggi_wav(nome)
	m = x.mean(axis=1)
	grezzo = m - np.median(m)
	# niente componente continua: media mobile su 25 ms (11 periodi del La a 440 Hz). Un impulso stretto ha una
	# media diversa da zero che cambia con la larghezza; l'uscita del Juno e' accoppiata con un condensatore.
	w = int(fs * 0.025)
	c = np.concatenate([[0.0], np.cumsum(m)])
	i = np.arange(len(m))
	a0, a1 = np.clip(i - w // 2, 0, len(m)), np.clip(i + w // 2, 0, len(m))
	m = m - (c[a1] - c[a0]) / np.maximum(a1 - a0, 1)
	t, e = inviluppo(m, fs)
	ip = int(np.argmax(e))
	picco = e[ip]
	db = 20 * np.log10(e / picco + 1e-12)
	r = {"nome": nome, "picco_dbfs": 20 * math.log10(picco), "t": t, "db": db}
	fondo = float(np.percentile(db, 2))
	soglia = max(-60.0, fondo + 10)
	r["fondo"] = fondo
	# inizio dal segnale grezzo: la media mobile su 25 ms fa trapelare il segnale ~12 ms prima della nota
	tg, eg = inviluppo(grezzo, fs)
	dbg = 20 * np.log10(eg / picco + 1e-12)
	t0 = float(tg[np.nonzero(dbg > soglia)[0][0]])
	r["inizio"] = t0
	r["salita"] = [primo(t, (db > s) & (t >= t0)) - t0 for s in (-40, -20, -6, -1)] + [t[ip] - t0]
	# pendenza in dB/s, su 200 ms
	dt = t[1] - t[0]
	n = max(1, int(0.2 / dt))
	liscio = np.convolve(db, np.ones(n) / n, mode="same")
	pend = np.gradient(liscio, t)
	kf = np.nonzero(db > soglia)[0][-1]
	r["fine"] = t[kf] - t0
	# ultima discesa: da un punto ben sopra il fondo, a ritroso finche' la pendenza resta sotto -0,5 dB/s
	k = np.nonzero(db > max(-40.0, fondo + 20))[0][-1]
	while k > ip and pend[k - 1] < -0.5:
		k -= 1
	k = max(ip, k - n // 2)									# la media su 200 ms anticipa: si parte un po' prima
	prima = float(np.median(db[max(ip, k - int(0.02 / dt)):k + 1]))
	kl = k + np.nonzero(db[k:] < prima - 1)[0][0]
	r["prima"] = prima
	r["lascia"] = t[kl] - t0
	r["discesa"] = [(primo(t, (db < prima - s) & (t >= t[kl])) - t[kl]) if prima - s > fondo + 6 else float("nan") for s in (3, 6, 10, 20, 40)]
	r["m"], r["fs"] = m, fs
	return r


def larghezza_nel_tempo(m, fs, t0, f0=440.0, finestra=0.04):
	"""larghezza dell'impulso (parte stretta, 0-50%) su finestre di 40 ms, dall'inizio della nota"""
	w = int(fs * finestra)
	n = np.arange(w)
	han = np.hanning(w)
	z1 = han * np.exp(-2j * math.pi * f0 * n / fs)
	z2 = han * np.exp(-2j * math.pi * 2 * f0 * n / fs)
	risultati = []
	for tt in TEMPI_CURVA:
		a = int((t0 + tt) * fs) - w // 2
		if a < 0 or a + w > len(m):
			risultati.append(float("nan"))
			continue
		s = m[a:a + w]
		h1, h2 = abs(np.sum(s * z1)), abs(np.sum(s * z2))
		if h1 < 1e-9:
			risultati.append(float("nan"))
			continue
		risultati.append(math.acos(min(1.0, h2 / h1)) / math.pi)
	return risultati


def livello_a(r, tt):
	t, db = r["t"], r["db"]
	k = np.searchsorted(t, r["inizio"] + tt)
	return db[k] if k < len(db) else float("nan")


def f(v, cifre=3):
	return "    -" if v != v else ("%.*f" % (cifre, v)).rjust(6)


def stampa(r, curva, pwm):
	corto = r["nome"].replace("\\", "/").split("/")[-1].replace("Juno 60 ", "").replace(".wav", "")
	s = r["salita"]
	d = r["discesa"]
	print("%-16s picco %6.1f dBFS | salita -40/-20/-6/-1/picco %s %s %s %s %s s | prima %5.1f dB, lascia %s s | giu' 3/6/10/20/40 dB %s %s %s %s %s s | fine %s s"
		  % (corto, r["picco_dbfs"], f(s[0]), f(s[1]), f(s[2]), f(s[3]), f(s[4]), r["prima"], f(r["lascia"], 2),
			 f(d[0]), f(d[1]), f(d[2]), f(d[3]), f(d[4], 2), f(r["fine"], 2)))
	if curva:
		print("    dB dal picco a " + " ".join("%gs:%.1f" % (tt, livello_a(r, tt)) for tt in TEMPI_CURVA))
	if pwm:
		l = larghezza_nel_tempo(r["m"], r["fs"], r["inizio"])
		print("    larghezza %   " + " ".join("%gs:%s" % (tt, "-" if v != v else "%.1f" % (v * 100)) for tt, v in zip(TEMPI_CURVA, l)))


def main():
	arg = sys.argv[1:]
	curva, pwm = "--curva" in arg, "--pwm" in arg
	for nome in [a for a in arg if not a.startswith("--")]:
		try:
			stampa(misura(nome), curva, pwm)
		except Exception as e:
			print("%s: ERRORE %s" % (nome, e))


if __name__ == "__main__":
	main()
