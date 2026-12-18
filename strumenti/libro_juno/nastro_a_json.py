"""nastro_a_json.py - i 56 suoni di fabbrica del Juno-60 dal dump del NASTRO (dati del KR-106, cartella kr106/)
nel formato JSON "Juno-60 0-127" di PSYNTH-60 (stesso formato di fabbrica_libro.json, stessi nomi).

Decisione dell'utente (17/12/2026): i suoni di fabbrica sono quelli del nastro, con le curve del KR-106.
Regole di conversione (le stesse del KR-106, tools/juno60_tape_to_kr106.py, riscritte):
  - cursori: byte 0-255 -> 0-127 (arrotondato);
  - ATTACK: byte 28-255 -> 0-127 (il circuito non scende sotto 28);
  - LFO DELAY: invertito, byte 255 (nessun ritardo) - 18 (massimo) -> 0-127;
  - VCA LEVEL: byte 128 = centro (64);
  - HPF: nastro 0 = posizione 1, nastro 1 = posizione 0 (piatto), 2 e 3 uguali;
  - interruttori: PWM 0 LFO 1 MAN 2 ENV; LFO TRIG 0 AUTO 1 MAN; VCF 0 + 1 -; VCA 1 ENV 0 GATE;
  - sub: livello solo se il pulsante del sub e' acceso;
  - ottava (non e' sul nastro): dal manuale, colonna Assign/Range: U = 4', D = 16', altrimenti 8'.
  - CURSORI DEI TEMPI E DELL'LFO (17/12/2026, utente): il byte del nastro e' la tensione letta dalla CPU, non
    la posizione del cursore, mentre le curve del KR-106 sono tarate sulle posizioni (Juno-6, senza CPU).
    Il byte (0-10) si riporta in posizione con posizione = 10 * (byte / 10)^p, esponenti ricavati dalle 56
    coppie nastro / manuale (minimi quadrati): ATTACK 1,73 (scarto medio 0,26 tacche), DECAY e RELEASE 1,90
    (0,33), LFO RATE 0,62 (0,76), LFO DELAY 2,59 (0,78). Gli altri cursori coincidono gia' con il manuale.

  "/c/Program Files/KiCad/10.0/bin/python.exe" -I nastro_a_json.py   (dalla cartella strumenti/libro_juno)
"""
import csv
import json
import os

QUI = os.path.dirname(os.path.abspath(__file__))


def scala(v, basso=0, alto=255):
	x = (int(v) - basso) / (alto - basso)
	return min(127, max(0, int(x * 127 + 0.5)))


ESP_ATTACCO, ESP_CALO, ESP_LFO, ESP_RITARDO = 1.73, 1.90, 0.62, 2.59


def posizione(v, esponente, basso=0, alto=255, invertito=False):
	"""Byte del nastro -> posizione del cursore 0-127 (vedi sopra)."""
	x = min(1.0, max(0.0, (int(v) - basso) / (alto - basso)))
	if invertito:
		x = 1.0 - x
	return min(127, max(0, int(x ** esponente * 127 + 0.5)))


def main():
	nomi = {p["id"]: p["name"] for p in json.load(open(os.path.join(QUI, "fabbrica_libro.json"), encoding="utf-8"))["presets"]}
	ottave = {}
	with open(os.path.join(QUI, "kr106", "juno60_patch_data.csv"), encoding="utf-8") as f:
		for r in csv.DictReader(f):
			ottave[r["Patch"].strip()] = {"U": "4'", "D": "16'"}.get(r["Assign/Range"].strip(), "8'")
	suoni = []
	with open(os.path.join(QUI, "kr106", "juno60_group1.csv"), encoding="utf-8") as f:
		for r in csv.DictReader(f):
			g, n = r["Number"].strip().split("-")
			i = g + n
			sub_acceso = r["Sub Wave"].strip() == "1"
			coro = "OFF" if r["Chorus Off"].strip() == "1" else ("I" if r["Chorus I"].strip() == "1" else "II")
			suoni.append({
				"id": i,
				"name": nomi[i],
				"DCO": {
					"range": ottave[i],
					"lfo_mod": scala(r["DCO LFO"]),
					"pwm": scala(r["DCO PWM"]),
					"pwm_mode": ["LFO", "MAN", "ENV"][int(r["DCO PWM Mode"])],
					"pulse": r["Square Wave"].strip() == "1",
					"saw": r["Triangle Wave"].strip() == "1",
					"sub": scala(r["DCO Sub Osc"]) if sub_acceso else 0,
					"noise": scala(r["DCO Noise"]),
				},
				"LFO": {
					"rate": posizione(r["LFO Rate"], ESP_LFO),
					"delay": posizione(r["LFO Delay"], ESP_RITARDO, 18, 255, True),
					"trig": "MAN" if r["LFO Trigger"].strip() == "1" else "AUTO",
				},
				"HPF": {0: 1, 1: 0, 2: 2, 3: 3}[int(r["HPF"])],
				"VCF": {
					"freq": scala(r["VCF Freq"]),
					"res": scala(r["VCF Res"]),
					"env": scala(r["VCF Env"]),
					"polarity": "-" if r["VCF Polarity"].strip() == "1" else "+",
					"lfo": scala(r["VCF LFO"]),
					"kybd": scala(r["VCF KYBD"]),
				},
				"VCA": {
					"mode": "ENV" if r["VCA Type"].strip() == "1" else "GATE",
					"level": scala(r["VCA Level"]),
				},
				"ENV": {
					"attack": posizione(r["ENV Attack"], ESP_ATTACCO, 28, 255),
					"decay": posizione(r["ENV Decay"], ESP_CALO),
					"sustain": scala(r["ENV Sustain"]),
					"release": posizione(r["ENV Release"], ESP_CALO),
				},
				"CHORUS": coro,
			})
	assert len(suoni) == 56
	uscita = {"bank_name": "PSYNTH-60 fabbrica dal nastro del Juno-60 (dati KR-106)", "presets": suoni}
	with open(os.path.join(QUI, "fabbrica_nastro.json"), "w", encoding="utf-8", newline="\n") as f:
		json.dump(uscita, f, indent=1, ensure_ascii=False)
		f.write("\n")
	print("fabbrica_nastro.json: %d suoni" % len(suoni))


main()
