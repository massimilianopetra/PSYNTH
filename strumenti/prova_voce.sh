#!/bin/sh
# prova_voce.sh - compila e lancia le prove di filtro, inviluppo, LFO e voce (devono passare), poi le
# ripete con copie dei file del motore guastate apposta (devono fallire tutte), poi scrive i WAV tecnici.
#   cd strumenti && sh prova_voce.sh
set -e
cd "$(dirname "$0")"
export PATH=/c/msys64/mingw64/bin:$PATH
mkdir -p build wav
g++ -O2 -std=c++17 -Wall -I../firmware/motore -o build/prova_voce.exe prova_voce.cpp
./build/prova_voce.exe

# mutazioni: "file|testo originale|testo guasto" (sed, separatore #; i caratteri speciali vanno protetti)
cieche=0
n=0
while IFS='|' read -r file da a; do
	n=$((n + 1))
	rm -rf build/mut && mkdir -p build/mut && cp ../firmware/motore/*.h build/mut/
	sed -i "s#$da#$a#" build/mut/$file
	if cmp -s build/mut/$file ../firmware/motore/$file; then
		echo "mutazione $n: testo non trovato in $file ($da)"; cieche=$((cieche + 1)); continue
	fi
	g++ -O2 -std=c++17 -Ibuild/mut -o build/mut/prova.exe prova_voce.cpp
	if ./build/mut/prova.exe > build/mut/esito.txt; then
		echo "mutazione $n: NON trovata  <-- prova cieca ($file: $a)"; cieche=$((cieche + 1))
	else
		echo "mutazione $n: trovata ($file: $a)"
	fi
done <<'MUT'
filtro.h|f.s\[i\] = y + v;|f.s[i] = y;
filtro.h|int64_t den = (1ll << 28) +|int64_t den = (1ll << 28) -
filtro.h|f.a\[1\] = (int32_t)(((int64_t)G2 \* uG) >> 31);|f.a[1] = (int32_t)(((int64_t)G3 * uG) >> 31);
filtro.h|t >>= 1;|t >>= 2;
filtro.h|uint32_t i = a >> 23;|uint32_t i = a >> 22;
filtro.h|return x - lp;|return lp;
filtro.h|int32_t i = passo >> 5, f = passo \& 31;|int32_t i = passo >> 5, f = 0;
filtro.h|if (d < -INT32_MAX) d = -INT32_MAX;|
inviluppo.h|e.stato = ENV_DECADIMENTO; }|e.stato = ENV_RILASCIO; }
inviluppo.h|{ e.stato = ENV_ATTACCO; }|{ e.stato = ENV_ATTACCO; e.livello = 0; }
inviluppo.h|if (e.livello < ENV_SOGLIA_FINE)|if (e.livello < 0)
lfo.h|int32_t tri = (int32_t)(a >> 2)|int32_t tri = (int32_t)(a >> 3)
lfo.h|l.rampa = r > 0xFFFFFFFFu ? 0xFFFFFFFFu : (uint32_t)r;|l.rampa = (uint32_t)r;
voce.h|int32_t x = osc_campione(v.osc, op) >> 1;|int32_t x = osc_campione(v.osc, op) << 1;
voce.h|if (!voce_attiva(v)) return;|if (!voce_attiva(v)) { mix[0] += 1; return; }
MUT
if [ $cieche -ne 0 ]; then echo "PROVA DA CORREGGERE: $cieche mutazioni non trovate"; exit 1; fi
echo "tutte le mutazioni trovate"
./build/prova_voce.exe wav
g++ -O2 -std=c++17 -Wall -I../firmware/motore -I../firmware/strumento -o build/suona_brano.exe suona_brano.cpp
./build/suona_brano.exe brani/bach_preludio_bwv846.txt bach
