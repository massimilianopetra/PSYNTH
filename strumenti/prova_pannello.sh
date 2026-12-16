#!/bin/sh
# prova_pannello.sh - prove di parametri, display e pannello (devono passare), poi con copie guastate
# apposta dei file di firmware/strumento (devono fallire tutte).
#   cd strumenti && sh prova_pannello.sh
set -e
cd "$(dirname "$0")"
export PATH=/c/msys64/mingw64/bin:$PATH
mkdir -p build
M=../firmware/motore; S=../firmware/strumento
"/c/Program Files/KiCad/10.0/bin/python.exe" -I genera_font.py
g++ -O2 -std=c++17 -Wall -I$M -I$S -o build/prova_pannello.exe prova_pannello.cpp $S/strumento.cpp $S/psynth.cpp $S/pannello.cpp
./build/prova_pannello.exe

cieche=0
n=0
while IFS='|' read -r file da a; do
	n=$((n + 1))
	rm -rf build/mut && mkdir -p build/mut && cp $S/* build/mut/
	sed -i "s#$da#$a#" build/mut/$file
	if cmp -s build/mut/$file $S/$file; then
		echo "mutazione $n: testo non trovato in $file ($da)"; cieche=$((cieche + 1)); continue
	fi
	g++ -O2 -std=c++17 -I$M -Ibuild/mut -o build/mut/prova.exe prova_pannello.cpp build/mut/strumento.cpp build/mut/psynth.cpp build/mut/pannello.cpp
	if ./build/mut/prova.exe > build/mut/esito.txt; then
		echo "mutazione $n: NON trovata  <-- prova cieca ($file: $a)"; cieche=$((cieche + 1))
	else
		echo "mutazione $n: trovata ($file: $a)"
	fi
done <<'MUT'
parametri.h|return (cc \* p.max + 63) / 127;|return (cc * p.max) / 127;
parametri.h|return (uint8_t)(v \* 127 / p.max);|return (uint8_t)(v * 126 / p.max);
parametri.h|\&Suono::tastiera,          127, 104,|\&Suono::tastiera,          127, 103,
parametri.h|\&Suono::rilascio,          127, 109,|\&Suono::rilascio,          127, 77,
display.h|uint8_t m = (uint8_t)(1u << (y \& 7));|uint8_t m = (uint8_t)(0x80u >> (y \& 7));
display.h|if (c >= 'a' \&\& c <= 'z') c -= 32;|
display.h|x += 6;|x += 5;
pannello.cpp|v = v < 0 ? 0 : v > par.max ? par.max : v;|v = v < 0 ? 0 : v;
pannello.cpp|if (v == p.suono.\*par.campo) return;|
pannello.cpp|if (i >= 0) p.suono.\*PARAMETRI\[i\].campo = parametro_da_cc(PARAMETRI\[i\], d2 \& 127);|
pannello.cpp|if (d1 == CC_VOLUME) p.volume = d2 \& 127;|
pannello.cpp|else if (e == 0) p.pagina = (p.pagina + NUM_PAGINE - 1) % NUM_PAGINE;|else if (e == 0) p.pagina = (p.pagina + 1) % NUM_PAGINE;
pannello.cpp|ms - p.ms_toccato < 2000|ms - p.ms_toccato < 20000
pannello.cpp|int i = p.pagina \* NUM_ENCODER + e;|int i = p.pagina * NUM_ENCODER + (e ^ 1);
pannello.cpp|p.suono = suono_fabbrica(p.numero_suono).s;|
strumento.cpp|else if (d1 == CC_VOLUME) s.volume = d2;|
MUT
if [ $cieche -ne 0 ]; then echo "PROVA DA CORREGGERE: $cieche mutazioni non trovate"; exit 1; fi
echo "tutte le mutazioni trovate"
