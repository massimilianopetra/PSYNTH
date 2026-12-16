#!/bin/sh
# prova_oscillatore.sh - compila e lancia la misura dell'oscillatore (deve passare), poi la ripete con copie
# di oscillatore.h guastate apposta (devono fallire tutte), poi scrive i WAV in strumenti/wav/.
#   cd strumenti && sh prova_oscillatore.sh
set -e
cd "$(dirname "$0")"
export PATH=/c/msys64/mingw64/bin:$PATH
mkdir -p build wav
g++ -O2 -std=c++17 -Wall -I../firmware/motore -o build/prova_oscillatore.exe prova_oscillatore.cpp
./build/prova_oscillatore.exe

# mutazioni: "testo originale|testo guasto" (sed, separatore #)
cieche=0
n=0
while IFS='|' read -r da a; do
	n=$((n + 1))
	rm -rf build/mut && mkdir -p build/mut && cp ../firmware/motore/*.h build/mut/
	sed -i "s#$da#$a#" build/mut/oscillatore.h
	if cmp -s build/mut/oscillatore.h ../firmware/motore/oscillatore.h; then
		echo "mutazione $n: testo non trovato ($da)"; cieche=$((cieche + 1)); continue
	fi
	g++ -O2 -std=c++17 -Ibuild/mut -o build/mut/prova.exe prova_oscillatore.cpp
	if ./build/mut/prova.exe > build/mut/esito.txt; then
		echo "mutazione $n: NON trovata  <-- prova cieca ($a)"; cieche=$((cieche + 1))
	else
		echo "mutazione $n: trovata ($a)"
	fi
done <<'MUT'
if (t >= o.inc) return 0;|return 0;
s -= blep(t, o);|s += blep(t, o);
(1ull << 48)|(1ull << 47)
s -= blep(t - p.larghezza, o);|s += blep(t - p.larghezza, o);
s += o.sub ? d : -d;|s += o.sub ? -d : d;
s += o.sub ? -pr : pr;|s += o.sub ? pr : -pr;
return -(int32_t)(((int64_t)u \* u) >> 4);|return -(int32_t)(((int64_t)u * u) >> 5);
if (nuova < t) o.sub ^= 1;|if ((nuova ^ t) >> 31) o.sub ^= 1;
MUT
if [ $cieche -ne 0 ]; then echo "PROVA DA CORREGGERE: $cieche mutazioni non trovate"; exit 1; fi
echo "tutte le mutazioni trovate"
./build/prova_oscillatore.exe wav
