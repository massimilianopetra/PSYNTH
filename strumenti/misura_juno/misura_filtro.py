# misura_filtro.py - misura il filtro nelle prove del Juno-60 vero (resource/juno60_registrazioni/Filter) e
# nelle stesse prove suonate dal nostro motore (suona_prove filtro). Solo un attrezzo sul PC (numpy).
#
#   "$PY" -I misura_filtro.py --vcf DIR --hpf DIR --sega DIR [--risposta]
#     Juno:   --vcf .../Filter/VCF --hpf .../Filter/HPF --sega .../DCO/Sawtooth
#     PSYNTH: le tre cartelle sono la stessa (strumenti/wav/juno_prove/filtro)
#
# Metodo: per ogni prova si misurano le armoniche (fino a 16 kHz) e si dividono per quelle della STESSA nota
# suonata a filtro aperto (riferimento registrato con lo stesso volume): il rapporto e' la risposta del filtro
# alle frequenze delle armoniche, in dB assoluti. Si usano solo le armoniche sopra il rumore (10 dB sopra il
# livello misurato a meta' strada fra due armoniche).
#   passa-basso: modello a 4 poli uguali con risonanza, |H| = g / |(1 + j f/fc)^4 + k|  -> fc, k, g
#                (fc = taglio di ogni polo, k = risonanza: 4 = oscilla; g = guadagno in dB)
#   passa-alto:  un polo, |H| = g |j f/fh / (1 + j f/fh)|  -> fh, g
# Stampa anche lo scarto efficace fra misura e modello (dB): se e' grande il modello non descrive il filtro.
import math
import os
import sys
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from misura import leggi_wav, tratto_fermo, frequenza, affina

F_MAX = 16000.0


_cache = {}


def spettro(nome, f_nota=None):
	if (nome, f_nota) not in _cache:
		_cache[(nome, f_nota)] = _spettro(nome, f_nota)
	return _cache[(nome, f_nota)]


def _spettro(nome, f_nota):
	"""fondamentale, frequenze delle armoniche, ampiezze, livello del rumore fra un'armonica e l'altra"""
	x, fs, _ = leggi_wav(nome)
	m = x.mean(axis=1)
	_, _, a, b = tratto_fermo(m, fs)
	y = m[a:b] - np.mean(m[a:b])
	f = affina(y, fs, f_nota or frequenza(y, fs))	# partendo dalla nota del riferimento, se c'e'
	n = len(y)
	t = np.arange(n) / fs
	w = np.hanning(n) * y
	quante = int(min(F_MAX, fs / 2 * 0.9) / f)
	amp, fondo = [], []
	for k in range(1, quante + 1):
		amp.append(abs(np.sum(w * np.exp(-2j * math.pi * k * f * t))))
		fondo.append(abs(np.sum(w * np.exp(-2j * math.pi * (k + 0.5) * f * t))))
	return f, f * np.arange(1, quante + 1), np.array(amp), np.array(fondo)


def risposta(prova, rif):
	f2, _, a2, fondo2 = spettro(rif)
	f, fr, a, fondo = spettro(prova, f2)			# alla nota del riferimento (con RES alta il filtro puo' fischiare)
	q = min(len(a), len(a2))
	fr, a, a2, fondo, fondo2 = fr[:q], a[:q], a2[:q], fondo[:q], fondo2[:q]
	r = 20 * np.log10(np.maximum(a, 1e-30) / np.maximum(a2, 1e-30))
	buone = (a > 10 * fondo) & (a2 > 10 * fondo2) & (a2 > a2.max() * 1e-3) & (r > -60)
	# solo il primo tratto: dalla prima armonica fino a quando la risposta scende sotto -55 dB
	sotto = np.nonzero(buone & (r < -55))[0]
	if len(sotto):
		buone[sotto[0]:] = False
	return f, fr[buone], r[buone]


def rif_per(prova, candidati):
	"""il riferimento a filtro aperto con la stessa nota della prova"""
	f = spettro(prova)[0]
	for c in candidati:
		if os.path.exists(c) and abs(1200 * math.log2(f / spettro(c)[0])) < 30:
			return c
	raise ValueError("nessun riferimento per %s (%.1f Hz)" % (prova, f))


FC = np.exp(np.linspace(math.log(10), math.log(40000), 600))
KK = np.arange(0, 4.45, 0.05)


def adatta_basso(fr, r, k_libero=True):
	"""minimi quadrati in dB: per ogni (fc, k) il guadagno g e' la media dello scarto"""
	kk = KK if k_libero else np.array([0.0])
	s = 1j * fr[None, None, :] / FC[None, :, None]
	m = -20 * np.log10(np.abs((1 + s) ** 4 + kk[:, None, None]))		# k x fc x armoniche
	d = r[None, None, :] - m
	g = d.mean(axis=2)
	e = np.sqrt(((d - g[:, :, None]) ** 2).mean(axis=2))
	i, j = np.unravel_index(np.argmin(e), e.shape)
	return FC[j], kk[i], g[i, j], e[i, j]


def adatta_alto(fr, r):
	s = 1j * fr[None, :] / FC[:, None]
	m = 20 * np.log10(np.abs(s / (1 + s)))
	d = r[None, :] - m
	g = d.mean(axis=1)
	e = np.sqrt(((d - g[:, None]) ** 2).mean(axis=1))
	j = int(np.argmin(e))
	return FC[j], g[j], e[j]


def nel_tempo(nome, rif, passo=0.02, lungo=0.04):
	"""taglio del passa-basso (k = 0) finestra per finestra: [(t, fc, armoniche usate)], t dall'inizio della nota"""
	x, fs, _ = leggi_wav(nome)
	m = x.mean(axis=1)
	a0, b0, _, _ = tratto_fermo(m, fs)
	f2, _, a2, fondo2 = spettro(rif)
	y0 = m[a0:b0] - np.mean(m[a0:b0])
	f = affina(y0, fs, f2)
	n = int(lungo * fs)
	tt = np.arange(n) / fs
	w = np.hanning(n)
	q = int(min(F_MAX, fs / 2 * 0.9) / f)
	e = [np.exp(-2j * math.pi * k * f * tt) for k in range(1, q + 1)]
	ek = [np.exp(-2j * math.pi * (k + 0.5) * f * tt) for k in range(1, q + 1)]
	q = min(q, len(a2))
	# il riferimento e' misurato su tutta la nota: le ampiezze si riportano alla stessa finestra
	sc = np.sum(np.hanning(len(y0))) if False else None
	out = []
	pos = a0
	while pos + n <= b0:
		y = (m[pos:pos + n] - np.mean(m[pos:pos + n])) * w
		a = np.array([abs(np.sum(y * e[k])) for k in range(q)])
		fo = np.array([abs(np.sum(y * ek[k])) for k in range(q)])
		out.append(((pos - a0) / fs, a, fo))
		pos += int(passo * fs)
	return f, out


def tempo(nome, rif):
	"""stampa il taglio nel tempo: inizio, massimo, sostegno (ultimi 0,5 s)"""
	f, finestre = nel_tempo(nome, rif)
	_, fr_r, a2, fondo2 = spettro(rif)
	q = len(finestre[0][1])
	# riferimento in proporzione: la forma (armoniche relative alla 1a) del riferimento a filtro aperto
	rel = a2[:q] / a2[0]
	ris = []
	for t, a, fo in finestre:
		fr = f * np.arange(1, q + 1)
		r = 20 * np.log10(np.maximum(a, 1e-30) / np.maximum(rel * a[0], 1e-30))		# relativa alla 1a armonica
		buone = (a > 10 * fo) & (rel > 1e-3) & (r > -50)
		sotto = np.nonzero(buone & (r < -45))[0]
		if len(sotto):
			buone[sotto[0]:] = False
		if buone.sum() < 3 or not (r[buone] < -1).any():
			ris.append((t, float("nan"), int(buone.sum())))
			continue
		fc, _, _, _ = adatta_basso(fr[buone], r[buone], k_libero=False)
		ris.append((t, fc, int(buone.sum())))
	return ris


def main():
	arg = sys.argv[1:]
	if "--tempo" in arg:
		i = arg.index("--tempo")
		rif, nomi = arg[i + 1], arg[i + 2:]
		for nome in nomi:
			ris = tempo(nome, rif)
			v = [(t, fc) for t, fc, _ in ris if fc == fc]
			if not v:
				print("%-30s nessuna misura" % os.path.basename(nome))
				continue
			tm, fm = max(v, key=lambda z: z[1])
			fine = [fc for t, fc in v if t > v[-1][0] - 0.5]
			print("%-30s inizio %7.0f Hz   massimo %7.0f Hz a %.2f s   ultimi 0,5 s %7.0f Hz" % (
				os.path.basename(nome)[8:-4], v[0][1], fm, tm, float(np.median(fine))))
			if "--curva" in arg:
				print("    " + " ".join("%.2f:%.0f" % (t, fc) for t, fc in v[::5]))
		return
	dett = "--risposta" in arg
	d = {k: arg[arg.index("--" + k) + 1] for k in ("vcf", "hpf", "sega")}
	V = lambda n: os.path.join(d["vcf"], "Juno 60 %s.wav" % n)
	H = lambda n: os.path.join(d["hpf"], "Juno 60 %s.wav" % n)
	S = lambda n: os.path.join(d["sega"], "Juno 60 %s.wav" % n)
	# riferimenti a filtro aperto (base: LPF 10) per nota: il "LowA" delle prove LPF e' A1, quello di KeyT A2
	rif = {"LowA": S("Saw8veMidLoA"), "MidA": S("Saw8veMidMidA"), "HiA": S("Saw8veMidHiA")}
	prove = [("LPF=%s" % p, V("LPF=%s" % p), V("LPF=10"), "basso") for p in ("0", "2.5", "5", "7.5")]
	prove += [("LPF2.5 Res=%s" % p, V("LPF2.5 Res=%s" % p), V("LPF=10"), "basso") for p in ("2.5", "5", "7.5", "10")]
	for p, note in (("0", ("LowA", "MidA", "HiA")), ("2.5", ("MidA",)), ("5", ("MidA",)), ("7.5", ("MidA",)),
					("10", ("LowA", "MidA", "HiA"))):
		prove += [("KeyT=%s %s" % (p, n), V("KeyT=%s %s" % (p, n)), rif[n], "basso") for n in note]
	for p in ("1", "2", "3"):
		prove += [("HPF=%s %s" % (p, n), H("HPF=%s %s" % (p, n)), H("HPF=0 %s" % n), "alto") for n in ("LowA", "MidA")]
	print("%-18s %9s %5s %9s %6s %6s %5s" % ("prova", "nota Hz", "arm.", "taglio Hz", "k", "g dB", "err"))
	for nome, f_prova, f_rif, tipo in prove:
		if not os.path.exists(f_prova):
			print("%-18s manca %s" % (nome, f_prova))
			continue
		f, fr, r = risposta(f_prova, f_rif)
		if len(fr) < 3:
			print("%-18s %9.2f %5d  (troppo poche armoniche sopra il rumore)" % (nome, f, len(fr)))
			continue
		if tipo == "basso":
			fc, k, g, e = adatta_basso(fr, r)
			print("%-18s %9.2f %5d %9.1f %6.2f %+6.1f %5.2f" % (nome, f, len(fr), fc, k, g, e))
		else:
			fh, g, e = adatta_alto(fr, r)
			print("%-18s %9.2f %5d %9.1f %6s %+6.1f %5.2f" % (nome, f, len(fr), fh, "-", g, e))
		if dett:
			print("    " + " ".join("%.0f:%+.1f" % (a, b) for a, b in list(zip(fr, r))[:24]))


main()
