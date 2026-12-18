"""controlla_fabbrica.py - per i suoni scelti stampa manuale Roland, nastro del Juno-60 vero e nostro
(fabbrica_corretta.json, che controlla_fabbrica.sh confronta con suoni.h) e segna gli scarti:
  !  cursore lontano dal manuale piu' di 0,6 tacche, o interruttore diverso dal manuale E dal nastro
  ?  cursore lontano dal nastro piu' di 1 tacca (il nastro e' una macchina sola: solo da guardare)
Regola dell'utente (18/12/2026): a ogni confronto col Juno controllare i parametri dei suoni provati.
  "/c/Program Files/KiCad/10.0/bin/python.exe" -I controlla_fabbrica.py 11 12 13 17 21
"""
import csv, json, os, sys
QUI = os.path.dirname(os.path.abspath(__file__))
nas = {p["id"]: p for p in json.load(open(os.path.join(QUI, "fabbrica_nastro.json"), encoding="utf-8"))["presets"]}
nos = {p["id"]: p for p in json.load(open(os.path.join(QUI, "fabbrica_corretta.json"), encoding="utf-8"))["presets"]}
man = {r["Patch"]: r for r in csv.DictReader(open(os.path.join(QUI, "kr106", "juno60_patch_data.csv"), encoding="utf-8"))}
def num(x): return float(x) if x.strip() not in ("", "*") else 0.0
def si(x): return x.strip() == "*"
CUR = [("LFO", "rate", "LFO_Rate"), ("LFO", "delay", "LFO_Delay"), ("DCO", "lfo_mod", "DCO_LFO"), ("DCO", "pwm", "DCO_PWM"),
       ("DCO", "noise", "DCO_Noise"), ("VCF", "freq", "VCF_Freq"), ("VCF", "res", "VCF_Res"), ("VCF", "env", "VCF_Env_Amt"),
       ("VCF", "lfo", "VCF_LFO_Amt"), ("VCF", "kybd", "VCF_Kybd_Amt"), ("VCA", "level", "VCA_Level"),
       ("ENV", "attack", "ENV_A"), ("ENV", "decay", "ENV_D"), ("ENV", "sustain", "ENV_S"), ("ENV", "release", "ENV_R")]
segni = 0
for i in sys.argv[1:]:
    m, t, n = man[i], nas[i], nos[i]
    print("%s %s" % (i, n["name"]))
    righe = []
    for a, b, col in CUR:
        vm = num(m[col]) + (5 if col == "VCA_Level" else 0)
        vt, vn = t[a][b] / 12.7, n[a][b] / 12.7
        s = "!" if abs(vn - vm) > 0.6 else "?" if abs(vn - vt) > 1.0 else " "
        segni += s == "!"
        righe.append("%s%-11s %4.1f %4.1f %4.1f" % (s, a + "." + b, vm, vt, vn))
    sub_m = num(m["DCO_Sub_Level"]) if si(m["DCO_Sub"]) else 0
    s = "!" if abs(n["DCO"]["sub"] / 12.7 - sub_m) > 0.6 else " "; segni += s == "!"
    righe.append("%s%-11s %4.1f %4.1f %4.1f" % (s, "DCO.sub", sub_m, t["DCO"]["sub"] / 12.7, n["DCO"]["sub"] / 12.7))
    coro = "I" if si(m["Chorus_1"]) else "II" if si(m["Chorus_2"]) else "OFF"
    INT = [("DCO", "range", {"N": "8'", "U": "4'", "D": "16'"}[m["Assign/Range"].strip()]),
           ("DCO", "pulse", si(m["DCO_Square"])), ("DCO", "saw", si(m["DCO_Saw"])),
           ("DCO", "pwm_mode", {"L": "LFO", "M": "MAN", "E": "ENV"}[m["DCO_PWM_Mode"].strip()]),
           ("LFO", "trig", {"A": "AUTO", "M": "MAN"}[m["LFO_Trig"].strip()]), ("VCF", "polarity", {"N": "+", "I": "-"}[m["VCF_Env_Pol"].strip()]),
           ("VCA", "mode", {"E": "ENV", "G": "GATE"}[m["VCA_Mode"].strip()]), ("HPF", None, int(num(m["HPF_Freq"]))), ("CHORUS", None, coro)]
    for a, b, vm in INT:
        vt = t[a] if b is None else t[a][b]; vn = n[a] if b is None else n[a][b]
        s = "!" if vn != vm and vn != vt else " "; segni += s == "!"
        righe.append("%s%-11s %4s %4s %4s" % (s, a + ("." + b if b else ""), vm, vt, vn))
    print("  (manuale nastro nostro, tacche 0-10)")
    for k in range(0, len(righe), 4): print("  " + "   ".join(righe[k:k + 4]))
print("scarti da correggere (!): %d" % segni)
sys.exit(1 if segni else 0)
