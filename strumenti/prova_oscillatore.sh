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
# una cartella per mutazione: riusarne una sola falliva a caso su Windows (file ancora aperto)
rm -rf build/mut
n=0
while IFS='|' read -r da a; do
	n=$((n + 1))
	# SOLO="3 17": solo le mutazioni con quei numeri (quelle delle righe toccate)
	if [ -n "$SOLO" ]; then case " $SOLO " in *" $n "*) ;; *) continue ;; esac; fi
	mkdir -p build/mut/$n && cp ../firmware/motore/*.h build/mut/$n/
	sed -i "s#$da#$a#" build/mut/$n/oscillatore.h
	if cmp -s build/mut/$n/oscillatore.h ../firmware/motore/oscillatore.h; then
		echo "mutazione $n: testo non trovato ($da)"; cieche=$((cieche + 1)); continue
	fi
	g++ -O2 -std=c++17 -Ibuild/mut/$n -o build/mut/$n/prova.exe prova_oscillatore.cpp
	if ./build/mut/$n/prova.exe > build/mut/$n/esito.txt; then
		echo "mutazione $n: NON trovata  <-- prova cieca ($a)"; cieche=$((cieche + 1))
	else
		echo "mutazione $n: trovata ($a)"
	fi
done <<'MUT'
if (t >= o.inc) return 0;|return 0;
s -= blep(t, o);|s += blep(t, o);
(1ull << 48)|(1ull << 47)
s += blep(t - p.larghezza, o);|s -= blep(t - p.larghezza, o);
s -= blep(t, o);\(.*insieme\)|s += blep(t, o);\1
t < p.larghezza ? -OSC_UNO : OSC_UNO;|t < p.larghezza ? OSC_UNO : -OSC_UNO;
- o.rumore_1) \* RUMORE_K) >> 16)|- o.rumore_1) * RUMORE_K) >> 15)
uscita += (int32_t)(((int64_t)o.rumore_2 \* p.rumore) >> 7);|uscita += (int32_t)(((int64_t)o.rumore_1 * p.rumore) >> 7);
s += o.sub ? d : -d;|s += o.sub ? -d : d;
s += o.sub ? -pr : pr;|s += o.sub ? pr : -pr;
return -(int32_t)(((int64_t)u \* u) >> 4);|return -(int32_t)(((int64_t)u * u) >> 5);
if (nuova < t) o.sub ^= 1;|if ((nuova ^ t) >> 31) o.sub ^= 1;
int32_t s = OSC_UNO - (int32_t)(m >> 2);|int32_t s = OSC_UNO - (int32_t)(m >> 3);
f = (t >> 6) \& 0xFFFF;|f = (t >> 7) \& 0xFFFF;
(int32_t)(((int64_t)(seno\[i + 1\] - seno\[i\]) \* f) >> 16);|0;
uscita += (int32_t)(((int64_t)(s >> 2) \* p.seno) >> 7);|uscita += (int32_t)(((int64_t)(s >> 1) * p.seno) >> 7);
uscita += (int32_t)(((int64_t)s \* p.triangolo) >> 7);|uscita += (int32_t)(((int64_t)s * p.triangolo) >> 6);
MUT
if [ $cieche -ne 0 ]; then echo "PROVA DA CORREGGERE: $cieche mutazioni non trovate"; exit 1; fi
echo "tutte le mutazioni trovate"
./build/prova_oscillatore.exe wav
