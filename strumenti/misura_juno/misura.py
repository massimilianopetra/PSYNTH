# misura.py - misura i WAV di una nota tenuta: le registrazioni del Juno-60 vero
# (resource/juno60_registrazioni) e le stesse prove suonate dal nostro motore (suona_prove.cpp).
# Solo un attrezzo sul PC (numpy): non entra nel firmware.
#
#   "$PY" -I misura.py FILE.wav ...            una riga per file
#   "$PY" -I misura.py --dettagli FILE.wav ...  in piu': armoniche, periodo medio, spettro del rumore
#
# Misure (sul tratto fermo della nota: da 0,3 s dopo l'attacco a 0,2 s prima della fine):
#   f       frequenza fondamentale (picco della FFT con finestra di Hann, interpolato; poi affinata
#           ripiegando il segnale su un periodo) e nota piu' vicina con lo scarto in centesimi
#   rms     livello RMS in dB rispetto al fondo scala del file (24 bit o 16 bit)
#   picco   picco in dB rispetto al fondo scala
#   L-R     differenza di livello fra i due canali (0 se mono)
#   duty    parte del periodo sopra il livello di mezzo (quadra = 50%)
#   pend.   onda a dente di sega: "sale" o "scende" (segno della rampa lunga)
#   arm.    livello delle armoniche 2-20 in dB rispetto alla fondamentale, e la stessa cosa meno l'ideale
#           (sega: 1/n; impulso: |sin(pi n d)| / (n sin(pi d)))
#   rumore  livello per bande d'ottava rispetto alla banda di 1 kHz, e la frequenza a -3 dB
import sys
import math
import struct
import numpy as np

NOMI = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]


def leggi_wav(nome):
	with open(nome, "rb") as f:
		d = f.read()
	if d[0:4] != b"RIFF" or d[8:12] != b"WAVE":
		raise ValueError("non e' un WAV: " + nome)
	p, fmt, dati = 12, None, None
	while p + 8 <= len(d):
		cid, n = d[p:p + 4], struct.unpack("<I", d[p + 4:p + 8])[0]
		if cid == b"fmt ":
			fmt = struct.unpack("<HHIIHH", d[p + 8:p + 24])
		elif cid == b"data":
			dati = d[p + 8:p + 8 + n]
		p += 8 + n + (n & 1)
	tipo, canali, fs, _, _, bit = fmt
	if tipo not in (1, 0xFFFE):
		raise ValueError("solo PCM intero: " + nome)
	if bit == 16:
		x = np.frombuffer(dati, dtype="<i2").astype(np.float64) / 32768.0
	elif bit == 24:
		b = np.frombuffer(dati[:len(dati) // 3 * 3], dtype=np.uint8).reshape(-1, 3).astype(np.int32)
		v = b[:, 0] | (b[:, 1] << 8) | (b[:, 2] << 16)
		v = np.where(v >= 1 << 23, v - (1 << 24), v)
		x = v.astype(np.float64) / float(1 << 23)
	else:
		raise ValueError("bit non gestiti: %d" % bit)
	x = x[:len(x) // canali * canali].reshape(-1, canali)
	return x, fs, bit


def db(v):
	return 20 * math.log10(max(v, 1e-12))


def tratto_fermo(m, fs):
	"""inizio e fine della nota: dove l'inviluppo (RMS su 10 ms) supera -30 dB dal massimo"""
	w = max(1, fs // 100)
	n = len(m) // w
	e = np.sqrt(np.mean(m[:n * w].reshape(n, w) ** 2, axis=1))
	sopra = np.nonzero(e > e.max() * 10 ** (-30 / 20))[0]
	a, b = sopra[0] * w, (sopra[-1] + 1) * w
	a2, b2 = a + int(0.3 * fs), b - int(0.2 * fs)
	if b2 - a2 < fs // 4:
		a2, b2 = a, b
	return a, b, a2, b2


def frequenza(y, fs):
	n = len(y)
	nfft = 1 << (int(math.log2(n)) + 2)
	s = np.abs(np.fft.rfft(y * np.hanning(n), nfft))
	s[: int(20 * nfft / fs)] = 0
	# prima stima: il picco piu' alto; poi si cerca un sottomultiplo forte (fondamentale debole)
	k = int(np.argmax(s))
	for div in range(8, 1, -1):
		j = int(round(k / div))
		if j > 20 * nfft / fs:
			lo, hi = max(1, j - 3), j + 4
			jj = lo + int(np.argmax(s[lo:hi]))
			if s[jj] > s[k] * 0.1:
				k = jj
				break
	a, b, c = math.log(s[k - 1] + 1e-30), math.log(s[k] + 1e-30), math.log(s[k + 1] + 1e-30)
	off = 0.5 * (a - c) / (a - 2 * b + c)
	return (k + off) * fs / nfft


def affina(y, fs, f):
	"""affina f confrontando la fase della fondamentale nella prima e nell'ultima parte"""
	n = len(y)
	t = np.arange(n) / fs
	q = n // 4
	ph = []
	for a in (0, n - q):
		z = np.sum(y[a:a + q] * np.hanning(q) * np.exp(-2j * math.pi * f * t[a:a + q]))
		ph.append(math.atan2(z.imag, z.real))
	dt = (n - q) / fs
	d = (ph[1] - ph[0] + math.pi) % (2 * math.pi) - math.pi
	return f + d / (2 * math.pi * dt)


def nota(f):
	m = 69 + 12 * math.log2(f / 440.0)
	r = int(round(m))
	return "%s%d" % (NOMI[r % 12], r // 12 - 1), (m - r) * 100, r


def periodo_medio(y, fs, f, punti=256):
	ph = (np.arange(len(y)) * f / fs) % 1.0
	i = np.minimum((ph * punti).astype(int), punti - 1)
	somma = np.bincount(i, weights=y, minlength=punti)
	conta = np.bincount(i, minlength=punti)
	return somma / np.maximum(conta, 1)


def armoniche(y, fs, f, quante=20):
	n = len(y)
	t = np.arange(n) / fs
	w = np.hanning(n)
	a = []
	for k in range(1, quante + 1):
		if k * f > fs / 2:
			break
		z = np.sum(y * w * np.exp(-2j * math.pi * k * f * t))
		a.append(abs(z))
	return np.array(a)


def bande_rumore(y, fs):
	nfft = 8192
	pezzi = [y[i:i + nfft] * np.hanning(nfft) for i in range(0, len(y) - nfft, nfft // 2)]
	p = np.mean([np.abs(np.fft.rfft(q)) ** 2 for q in pezzi], axis=0)
	fr = np.fft.rfftfreq(nfft, 1 / fs)
	centri = [63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000]
	liv = {}
	for c in centri:
		sel = (fr >= c / math.sqrt(2)) & (fr < min(c * math.sqrt(2), fs / 2))
		liv[c] = 10 * math.log10(np.mean(p[sel]) + 1e-30)   # densita' media nella banda
	rif = liv[1000]
	# -3 dB: densita' liscia (media su 1/3 d'ottava) che scende sotto quella fra 500 Hz e 2 kHz
	piano = 10 * math.log10(np.mean(p[(fr > 500) & (fr < 2000)]))
	f3 = None
	for c in np.geomspace(2000, fs / 2 / 1.13, 60):
		sel = (fr >= c / 1.12) & (fr < c * 1.12)
		if 10 * math.log10(np.mean(p[sel]) + 1e-30) < piano - 3:
			f3 = c
			break
	return {c: liv[c] - rif for c in centri}, f3


def misura(nome, dettagli):
	x, fs, bit = leggi_wav(nome)
	m = x.mean(axis=1)
	a, b, a2, b2 = tratto_fermo(m, fs)
	y = m[a2:b2] - m[a2:b2].mean()
	r = {"nome": nome, "fs": fs, "bit": bit, "durata": (b - a) / fs}
	r["rms"] = db(math.sqrt(np.mean(y ** 2)))
	r["picco"] = db(np.max(np.abs(m[a2:b2])))
	if x.shape[1] == 2:
		l, rr = x[a2:b2, 0], x[a2:b2, 1]
		r["lr"] = db(math.sqrt(np.mean(l ** 2))) - db(math.sqrt(np.mean(rr ** 2)))
		r["corr"] = float(np.corrcoef(l, rr)[0, 1])
	else:
		r["lr"], r["corr"] = 0.0, 1.0
	# armonicita': quanto della potenza sta sulle armoniche (rumore = basso)
	f = frequenza(y, fs)
	for _ in range(3):
		f = affina(y, fs, f)
	per = periodo_medio(y, fs, f)
	r["armonico"] = float(np.mean(per ** 2) / np.mean(y ** 2))
	r["f"] = f
	r["nota"], r["cent"], r["midi"] = nota(f)
	mezzo = (per.max() + per.min()) / 2
	r["duty"] = float(np.mean(per > mezzo))
	# rampa: derivata mediana (la parte lunga dell'onda; il salto conta poco nella mediana)
	der = np.diff(np.concatenate([per, per[:1]]))
	r["pendenza"] = "sale" if np.median(der) > 0 else "scende"
	arm = armoniche(y, fs, f)
	r["arm"] = [db(v / arm[0]) for v in arm]
	r["per"] = per
	if dettagli and r["armonico"] < 0.5:
		r["bande"], r["f3"] = bande_rumore(y, fs)
	return r


def ideale_sega(n):
	return db(1.0 / n)


def ideale_impulso(n, d):
	return db(abs(math.sin(math.pi * n * d)) / (n * math.sin(math.pi * d)) + 1e-12)


def stampa(r, dettagli):
	corto = r["nome"].replace("\\", "/").split("/")[-1]
	if r["armonico"] < 0.5:
		print("%-34s  RUMORE                      rms %6.1f  picco %6.1f  L-R %+5.2f  corr %.2f  durata %.2f s"
			  % (corto, r["rms"], r["picco"], r["lr"], r["corr"], r["durata"]))
	else:
		print("%-34s  f %8.2f Hz %-4s %+5.1f c  rms %6.1f  picco %6.1f  L-R %+5.2f  duty %4.1f%%  %-6s  durata %.2f s"
			  % (corto, r["f"], r["nota"], r["cent"], r["rms"], r["picco"], r["lr"], r["duty"] * 100, r["pendenza"], r["durata"]))
	if not dettagli:
		return
	if r["armonico"] < 0.5:
		print("    bande (dB rispetto a 1 kHz): " + "  ".join("%d:%+.1f" % (c, v) for c, v in r["bande"].items()))
		print("    -3 dB (densita' sotto quella di 0,5-2 kHz): %s" % ("%.0f Hz" % r["f3"] if r["f3"] else "oltre"))
		return
	arm = r["arm"]
	print("    armoniche (dB su la 1a):  " + " ".join("%5.1f" % v for v in arm[1:]))
	d = r["duty"]
	if abs(d - 0.5) < 0.02 or d < 0.45:
		dd = min(max(d, 0.02), 0.98)
		print("    meno impulso ideale %2.0f%%: " % (dd * 100) + " ".join("%5.1f" % (v - ideale_impulso(k + 1, dd)) if ideale_impulso(k + 1, dd) > -40 else "    -" for k, v in enumerate(arm) if k > 0))
	print("    meno sega ideale 1/n:     " + " ".join("%5.1f" % (v - ideale_sega(k + 1)) for k, v in enumerate(arm) if k > 0))
	per = r["per"] / max(np.max(np.abs(r["per"])), 1e-12)
	print("    periodo medio (16 punti su 256, normalizzato): " + " ".join("%+.2f" % per[i] for i in range(0, 256, 16)))


def main():
	arg = sys.argv[1:]
	dettagli = "--dettagli" in arg
	for nome in [a for a in arg if not a.startswith("--")]:
		try:
			stampa(misura(nome, dettagli), dettagli)
		except Exception as e:
			print("%s: ERRORE %s" % (nome, e))


if __name__ == "__main__":
	main()
