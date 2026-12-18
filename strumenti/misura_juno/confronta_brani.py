# confronta_brani.py - i brani del Juno-60 vero (resource/...56 classic factory patches.wav, tagliati in
# wav/juno_brani/) contro il nostro "prima" e "dopo" una modifica: STRINGS 1, 2, 3, BRASS e PIANO 1
# (regola dell'utente, 18/12/2026: ogni modifica del suono si controlla su tutti).
#   dalla cartella strumenti:  sh misura_juno/confronta_brani.sh  (suona i casi con le due versioni, poi misura)
# ATTENZIONE: la registrazione ha i bassi tagliati (fondamentale di D2 ~9 dB sotto): valgono le PENDENZE fra
# bande vicine e i cambi nel tempo, non i valori "rispetto al totale" ne' il baricentro.
import sys, numpy as np
sys.path.insert(0, sys.argv[1])
from misura import leggi_wav
J = "wav/juno_brani/"; C = "build/confronto_wav/"	# misure, non per l'ascolto: fuori da wav/
def carica(f, togli=True):
    x, fs, _ = leggi_wav(f); x = x.mean(axis=1)
    if not togli: return x, fs
    a = np.exp(-2 * np.pi * 5 / fs); y = np.empty_like(x); p = q = 0.0
    for i in range(len(x)): q = a * (q + x[i] - p); p = x[i]; y[i] = q
    return y, fs
def liv(x, fs, t, d=0.02):
    s = x[int(t * fs):int((t + d) * fs)]
    return 20 * np.log10(np.sqrt((s ** 2).mean()) + 1e-12)
N = 8192; fin = np.hanning(N)
def timbro(x, fs, t):
    s = x[int(t * fs):int(t * fs) + N]; fr = np.fft.rfftfreq(N, 1 / fs)
    p = np.abs(np.fft.rfft(s * fin)) ** 2; m = fr > 50; tot = p[m].sum()
    b = lambda a, c: 10 * np.log10(p[(fr >= a) & (fr < c)].sum() / tot + 1e-15)
    return (p[m] * fr[m]).sum() / tot, b(800, 1600), b(1600, 3200), b(3200, 6400)
CASI = [("STRINGS 1, accordo A3 D4 F#4", "juno_11_strings1", 0.37, "s1_accordo", [0.05, 0.3, 0.6, 0.9]),
        ("STRINGS 1, nota D2", "juno_11_strings1", 10.16, "s1_nota", [0.05, 0.3, 0.8, 1.2]),
        ("STRINGS 2, accordo C3 E4", "juno_12_strings2", 0.97, "s2_accordo", [0.03, 0.1, 0.2]),
        ("STRINGS 3, C3 D#4 (8')", "juno_13_strings3", 1.14, "s3_attacco", [0.05, 0.3, 1.0, 1.6]),
        ("BRASS, accordo G2 C4 E4 G4 (0,33 s)", "juno_17_brass", 0.595, "brass_accordo", [0.03, 0.1, 0.2, 0.3]),
        ("BRASS, G2 + C5 (0,6 s)", "juno_17_brass", 1.965, "brass_nota", [0.03, 0.1, 0.25, 0.45]),
        ("PIANO 1, Do-7", "juno_21_piano1", 1.685, "piano_cm7", [0.03, 0.25, 0.5, 0.8, 1.1])]
for nome, fj, tj, fc, tt in CASI:
    print("\n=== " + nome)
    xs = [(carica(J + fj + ".wav"), tj)] + [(carica(C + fc + "_%s.wav" % v), 0.0) for v in ("prima", "dopo")]
    # continua prima del passa-alto della misura (solo i nostri): media / valore efficace a 0,3-0,8 s
    for v in ("prima", "dopo"):
        y, fs = carica(C + fc + "_%s.wav" % v, False); s = y[int(0.3 * fs):int(0.8 * fs)]
        print("  continua %-5s: %3.0f%% del valore efficace" % (v, 100 * abs(s.mean()) / np.sqrt((s ** 2).mean())))
    print("  istante | (1,6-3,2k)-(0,8-1,6k) dB J/prima/dopo | (3,2-6,4k)-(1,6-3,2k) dB | 0,8-1,6k dB (J falsato) | livello dB (rel. picco)")
    picchi = [max(liv(x, fs, t0 + t) for t in np.arange(0, 0.6, 0.01)) for (x, fs), t0 in xs]
    for t in tt:
        r = [timbro(x, fs, t0 + t) for (x, fs), t0 in xs]
        l = [liv(x, fs, t0 + t) - pk for ((x, fs), t0), pk in zip(xs, picchi)]
        print("  %5.2f s | %6.1f %6.1f %6.1f                   | %6.1f %6.1f %6.1f     | %6.1f %6.1f %6.1f    | %5.1f %5.1f %5.1f"
              % ((t,) + tuple(v[2] - v[1] for v in r) + tuple(v[3] - v[2] for v in r) + tuple(v[1] for v in r) + tuple(l)))
