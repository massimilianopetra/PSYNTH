#!/bin/sh
# prova_json.sh - prova dell'import/export dei banchi JSON (deve passare), poi con copie guastate apposta di
# emulatore/banchi_json.cpp (devono fallire tutte). Una mutazione che non compila conta come NON trovata.
#   cd strumenti && sh prova_json.sh
cd "$(dirname "$0")"
export PATH=/c/msys64/mingw64/bin:$PATH
mkdir -p build
I="-I../firmware/motore -I../firmware/strumento -I../emulatore"
g++ -O2 -std=c++17 -Wall $I -o build/prova_json.exe prova_json.cpp ../emulatore/banchi_json.cpp || exit 1
./build/prova_json.exe || exit 1

cieche=0
rm -rf build/mutj
n=0
while IFS='|' read -r da a; do
	n=$((n + 1))
	# SOLO="3 17": solo le mutazioni con quei numeri (quelle delle righe toccate)
	if [ -n "$SOLO" ]; then case " $SOLO " in *" $n "*) ;; *) continue ;; esac; fi
	mkdir -p build/mutj/$n
	sed "s#$da#$a#" ../emulatore/banchi_json.cpp > build/mutj/$n/banchi_json.cpp
	if cmp -s build/mutj/$n/banchi_json.cpp ../emulatore/banchi_json.cpp; then
		echo "mutazione $n: testo non trovato ($da)"; cieche=$((cieche + 1)); continue
	fi
	if ! g++ -O2 -std=c++17 $I -o build/mutj/$n/prova.exe prova_json.cpp build/mutj/$n/banchi_json.cpp 2> build/mutj/$n/errori.txt; then
		echo "mutazione $n: NON COMPILA ($a)"; cieche=$((cieche + 1)); continue
	fi
	if timeout 60 ./build/mutj/$n/prova.exe > build/mutj/$n/esito.txt; then
		echo "mutazione $n: NON trovata  <-- prova cieca ($a)"; cieche=$((cieche + 1))
	else
		echo "mutazione $n: trovata ($a)"
	fi
done <<'MUT'
s.forma = impulso \&\& sega ? ONDA_SEGA_IMPULSO : impulso ? ONDA_IMPULSO|s.forma = impulso \&\& sega ? ONDA_SEGA_IMPULSO : impulso ? ONDA_QUADRA
scelta(dco, "pwm_mode", s.pwm, { "MAN", "LFO", "ENV" });|scelta(dco, "pwm_mode", s.pwm, { "LFO", "MAN", "ENV" });
campo = x < 0 ? 0 : x > max ? max : x;|campo = x > max ? max : x;
int x = (int)(v->n + (v->n >= 0 ? 0.5 : -0.5));|int x = (int)v->n;
s.f_attacco = s.attacco; s.f_decadimento|s.f_decadimento
numero(fe, "release", s.f_rilascio, 127);|
if (voci >= 1) s.unisono = voci >= 8 ? 3 : voci >= 4 ? 2|if (voci >= 1) s.unisono = voci >= 8 ? 3 : voci >= 4 ? 1
Memorie nuove = mm;|Memorie\& nuove = mm;
else if (!parentesi) t += (char)toupper((unsigned char)c);|else t += (char)toupper((unsigned char)c);
if (!fine.empty() \&\& fine.size() < 5) {|if (false) {
s.vca_porta ? "GATE" : "ENV", s.livello,|s.vca_porta ? "ENV" : "GATE", s.livello,
bool sega = s.forma == ONDA_SEGA |bool sega = 0 \&\& s.forma == ONDA_SEGA 
MUT
if [ $cieche -ne 0 ]; then echo "PROVA DA CORREGGERE: $cieche mutazioni non trovate"; exit 1; fi
echo "tutte le mutazioni trovate"
