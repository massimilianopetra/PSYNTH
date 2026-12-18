"""trascrivi.py - trascrive un brano del Juno-60 registrato (wav/juno_brani/) in righe "nota INIZIO FINE note..."
per suona_brano.cpp, cosi' il nostro motore suona la stessa sequenza e i due WAV si confrontano a orecchio.

  "$PY" -I misura_juno/trascrivi.py misura_juno wav/juno_brani/juno_11_strings1.wav [soglia_attacchi]

Metodo (18/12/2026):
 1. attacchi: flusso spettrale (crescita del log dello spettro, finestre di 2048 ogni 10 ms), i picchi sopra la
    media mobile, almeno 80 ms l'uno dall'altro;
 2. fra un attacco e il successivo: spettro medio (finestre di 16384) e note con la somma delle armoniche (la piu'
    forte, poi si tolgono le sue armoniche e si cerca la successiva, fino a 6);
 3. una nota presente anche nel pezzo prima continua (tasto tenuto) se all'attacco le sue armoniche non crescono;
 4. fine dell'ultima nota prima di un silenzio: dove il livello cala di 6 dB sotto quello del pezzo (rilascio).
E' una trascrizione da controllare a orecchio; il file finale si corregge a mano.
"""
import sys, numpy as np
sys.path.insert(0, sys.argv[1])
from misura import leggi_wav

x, fs, _ = leggi_wav(sys.argv[2]); x = x.mean(axis=1)
SOGLIA = float(sys.argv[3]) if len(sys.argv) > 3 else 1.6
NOMI = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
def nome(m): return NOMI[m % 12] + str(m // 12 - 1)
def hz(m): return 440 * 2 ** ((m - 69) / 12)

# 1. attacchi
NB, HB = 2048, int(0.01 * fs)
fb = np.hanning(NB)
S = np.array([np.log(np.abs(np.fft.rfft(x[i:i + NB] * fb)) + 1e-6) for i in range(0, len(x) - NB, HB)])
liv = np.array([20 * np.log10(np.sqrt((x[i:i + NB] ** 2).mean()) + 1e-12) for i in range(0, len(x) - NB, HB)])
tb = (np.arange(len(S)) * HB + NB / 2) / fs
flusso = np.concatenate([[0], np.maximum(S[1:] - S[:-1], 0)[:, 3:400].sum(axis=1)])
fondo = np.convolve(flusso, np.ones(51) / 51, mode="same")
attacchi = []
for i in range(2, len(flusso) - 2):
	if flusso[i] == flusso[i - 2:i + 3].max() and flusso[i] > SOGLIA * fondo[i] and liv[i] > liv.max() - 40:
		if not attacchi or tb[i] - attacchi[-1] > 0.08: attacchi.append(tb[i])
silenzio = liv < liv.max() - 45

# 2. note fra un attacco e l'altro
N = 16384
fn = np.hanning(N)
def note_in(da, a):
	i0, i1 = int((da + 0.06) * fs), int(a * fs)
	if i1 - i0 < N // 2: i1 = i0 + N // 2
	P = 0; k = 0
	for i in range(i0, max(i0 + 1, i1 - N), int(0.05 * fs)):
		seg = x[i:i + N]
		if len(seg) < N: seg = np.pad(seg, (0, N - len(seg)))
		P = P + np.abs(np.fft.rfft(seg * fn)); k += 1
	p = P / k; p0 = p.max(); trovate = []; primo = 0
	for giro in range(6):
		best, bv = None, 0
		for m in range(28, 97):
			k1 = int(round(hz(m) * N / fs))
			if p[k1 - 2:k1 + 3].max() < 0.05 * p0: continue
			v = sum(p[int(round(hz(m) * h * N / fs)) - 2:int(round(hz(m) * h * N / fs)) + 3].max() * (1.0 if h == 1 else 0.6)
					for h in range(1, 9) if int(round(hz(m) * h * N / fs)) + 3 < len(p))
			if v > bv: best, bv = m, v
		if best is None or (primo and bv < 0.22 * primo): break
		primo = primo or bv; trovate.append(best)
		for h in range(1, 12):
			kk = int(round(hz(best) * h * N / fs))
			if kk + 3 < len(p): p[kk - 3:kk + 4] *= 0.1
	return trovate

def cresce(m, t):			# le armoniche della nota crescono all'attacco t? (tasto ripremuto)
	i = int(np.argmin(abs(tb - t)))
	a, b = max(0, i - 8), min(len(S) - 1, i + 8)
	bins = [int(round(hz(m) * h * NB / fs)) for h in (1, 2, 3) if hz(m) * h < fs / 2 - 200]
	prima = np.mean([S[a:i - 2, k].mean() for k in bins]); dopo = np.mean([S[i + 2:b, k].mean() for k in bins])
	return dopo - prima > 0.7			# ~ +6 dB

def fine_pezzo(da, a):		# dove il livello scende di 6 dB sotto la mediana del pezzo
	i0, i1 = int(np.searchsorted(tb, da)), int(np.searchsorted(tb, a))
	if i1 - i0 < 3: return a
	med = np.median(liv[i0:i1]); sopra = np.nonzero(liv[i0:i1] > med - 6)[0]
	return tb[i0 + sopra[-1]] if len(sopra) else a

confini = attacchi + [tb[-1]]
aperte = {}; finite = []
for j, da in enumerate(attacchi):
	a = confini[j + 1]
	# un silenzio prima del prossimo attacco chiude il pezzo li'
	k0, k1 = int(np.searchsorted(tb, da + 0.1)), int(np.searchsorted(tb, a))
	sil = np.nonzero(silenzio[k0:k1])[0]
	if len(sil): a = tb[k0 + sil[0]]
	qui = note_in(da, a)
	for m in list(aperte):
		if m not in qui or cresce(m, da):
			finite.append((aperte.pop(m), da, m))
	for m in qui:
		if m not in aperte: aperte[m] = da
	if len(sil) or j + 1 == len(attacchi):
		f = fine_pezzo(da, a)
		for m in list(aperte): finite.append((aperte.pop(m), f, m))

finite.sort()
righe = {}
for ini, f, m in finite: righe.setdefault((round(ini, 2), round(f, 2)), []).append(m)
for (ini, f), mm in sorted(righe.items()):
	print("nota %6.2f %6.2f  %s" % (ini, f, " ".join(nome(m) for m in sorted(mm))))
print("durata %.2f" % (len(x) / fs))
print("# attacchi: " + " ".join("%.2f" % t for t in attacchi))
