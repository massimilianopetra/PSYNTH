"""correggi_dal_manuale.py - corregge i 56 suoni letti dal Patch Book (fabbrica_libro.json) con il manuale Roland
(kr106/juno60_patch_data.csv, posizioni 0-10) e il nastro di un Juno-60 vero (fabbrica_nastro.json).

Decisione dell'utente (18/12/2026): "correggi tutto". Il libro ha errori di disegno (12 STRINGS 2 disegnato con
FREQ 5, RES 6, D 4, R 8,6 contro FREQ 7, RES 0, D 0, R 4,5 di manuale e nastro) e il nostro lettore dei disegni
ha errori suoi (tacche 2 e 3 lette 2,6 e 3,6). Regole:
  - CURSORI: se libro e manuale distano piu' di 0,6 tacche vale il manuale (stessa scala del libro: posizioni).
  - INTERRUTTORI, LED, CHORUS: se libro e manuale non coincidono decide il nastro (la macchina vera).
  - OTTAVA (colonna Assign/Range del manuale: N = 8', U = 4', D = 16'), aggiunta il 18/12/2026: era rimasta fuori
    e 19 suoni erano all'ottava sbagliata (13 STRINGS 3 a 4' invece di 8'); stessa regola degli interruttori.
Scrive fabbrica_corretta.json e l'elenco delle correzioni (correzioni_manuale.md).
  "/c/Program Files/KiCad/10.0/bin/python.exe" -I correggi_dal_manuale.py   (dalla cartella strumenti/libro_juno)
"""
import csv, json, os

QUI = os.path.dirname(os.path.abspath(__file__))
libro = json.load(open(os.path.join(QUI, "fabbrica_libro.json"), encoding="utf-8"))
nastro = {p["id"]: p for p in json.load(open(os.path.join(QUI, "fabbrica_nastro.json"), encoding="utf-8"))["presets"]}
manuale = {r["Patch"]: r for r in csv.DictReader(open(os.path.join(QUI, "kr106", "juno60_patch_data.csv"), encoding="utf-8"))}

def num(x): return float(x) if x.strip() not in ("", "*") else 0.0
def cur(x): return int(round(num(x) * 12.7))							# 0-10 -> 0-127
def acceso(x): return x.strip() == "*"

# cursori: (gruppo, campo, colonna del manuale, conversione)
CURSORI = [("LFO", "rate", "LFO_Rate", cur), ("LFO", "delay", "LFO_Delay", cur), ("DCO", "lfo_mod", "DCO_LFO", cur),
		   ("DCO", "pwm", "DCO_PWM", cur), ("DCO", "noise", "DCO_Noise", cur), ("VCF", "freq", "VCF_Freq", cur),
		   ("VCF", "res", "VCF_Res", cur), ("VCF", "env", "VCF_Env_Amt", cur), ("VCF", "lfo", "VCF_LFO_Amt", cur),
		   ("VCF", "kybd", "VCF_Kybd_Amt", cur), ("VCA", "level", "VCA_Level", lambda x: int(round((num(x) + 5) * 12.7))),
		   ("ENV", "attack", "ENV_A", cur), ("ENV", "decay", "ENV_D", cur), ("ENV", "sustain", "ENV_S", cur),
		   ("ENV", "release", "ENV_R", cur)]
def interruttori(r):
	coro = "I" if acceso(r["Chorus_1"]) else "II" if acceso(r["Chorus_2"]) else "OFF"
	return [("DCO", "pwm_mode", {"L": "LFO", "M": "MAN", "E": "ENV"}[r["DCO_PWM_Mode"].strip()]),
			("LFO", "trig", {"A": "AUTO", "M": "MAN"}[r["LFO_Trig"].strip()]),
			("VCF", "polarity", {"N": "+", "I": "-"}[r["VCF_Env_Pol"].strip()]),
			("VCA", "mode", {"E": "ENV", "G": "GATE"}[r["VCA_Mode"].strip()]),
			("DCO", "pulse", acceso(r["DCO_Square"])), ("DCO", "saw", acceso(r["DCO_Saw"])),
			("HPF", None, int(num(r["HPF_Freq"]))), ("CHORUS", None, coro),
			("DCO", "range", {"N": "8'", "U": "4'", "D": "16'"}[r["Assign/Range"].strip()])]

def leggi(p, a, b): return p[a] if b is None else p[a][b]
def scrivi(p, a, b, v):
	if b is None: p[a] = v
	else: p[a][b] = v

righe, n_cur, n_int = [], 0, 0
for p in libro["presets"]:
	r, t = manuale[p["id"]], nastro[p["id"]]
	cambi = []
	for a, b, col, f in CURSORI:
		v_l, v_m = leggi(p, a, b), f(r[col])
		if abs(v_l - v_m) > 0.6 * 12.7:
			cambi.append("%s %s %.1f -> %.1f (nastro %.1f)" % (a, b, v_l / 12.7, v_m / 12.7, leggi(t, a, b) / 12.7))
			scrivi(p, a, b, v_m); n_cur += 1
	# sub: livello dal manuale se il pulsante e' acceso, 0 se spento
	sub_m = cur(r["DCO_Sub_Level"]) if acceso(r["DCO_Sub"]) else 0
	if abs(p["DCO"]["sub"] - sub_m) > 0.6 * 12.7:
		cambi.append("DCO sub %.1f -> %.1f (nastro %.1f)" % (p["DCO"]["sub"] / 12.7, sub_m / 12.7, t["DCO"]["sub"] / 12.7))
		p["DCO"]["sub"] = sub_m; n_cur += 1
	for a, b, v_m in interruttori(r):
		v_l, v_t = leggi(p, a, b), leggi(t, a, b)
		if v_l != v_m:
			if v_t == v_m:
				cambi.append("%s %s %s -> %s (manuale e nastro)" % (a, b or "", v_l, v_m))
				scrivi(p, a, b, v_m); n_int += 1
			else:
				cambi.append("%s %s resta %s (manuale %s, nastro %s)" % (a, b or "", v_l, v_m, v_t))
	if cambi: righe.append("- **%s %s**: %s" % (p["id"], p["name"], "; ".join(cambi)))

libro["bank_name"] = libro.get("bank_name", "") + " - corretto con manuale e nastro"
json.dump(libro, open(os.path.join(QUI, "fabbrica_corretta.json"), "w", encoding="utf-8"), indent=1, ensure_ascii=False)
with open(os.path.join(QUI, "correzioni_manuale.md"), "w", encoding="utf-8", newline="\n") as f:
	f.write("# Correzioni dei suoni del libro con manuale e nastro (18/12/2026)\n\nGenerato da correggi_dal_manuale.py. "
			"Valori in tacche 0-10. %d cursori e %d interruttori corretti.\n\n" % (n_cur, n_int))
	f.write("\n".join(righe) + "\n")
print("%d cursori e %d interruttori corretti in %d suoni" % (n_cur, n_int, len(righe)))
print("\n".join(righe))
