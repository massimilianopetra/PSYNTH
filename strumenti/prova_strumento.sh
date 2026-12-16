#!/bin/sh
# prova_strumento.sh - prove dello strumento a 16 voci (devono passare), poi con copie guastate apposta di
# strumento.cpp / coda.h (devono fallire tutte).
#   cd strumenti && sh prova_strumento.sh
set -e
cd "$(dirname "$0")"
export PATH=/c/msys64/mingw64/bin:$PATH
mkdir -p build
M=../firmware/motore; S=../firmware/strumento
g++ -O2 -std=c++17 -Wall -I$M -I$S -o build/prova_strumento.exe prova_strumento.cpp $S/strumento.cpp
./build/prova_strumento.exe

cieche=0
n=0
while IFS='|' read -r file da a; do
	n=$((n + 1))
	rm -rf build/mut && mkdir -p build/mut && cp $S/* build/mut/
	sed -i "s#$da#$a#" build/mut/$file
	if cmp -s build/mut/$file $S/$file; then
		echo "mutazione $n: testo non trovato in $file ($da)"; cieche=$((cieche + 1)); continue
	fi
	g++ -O2 -std=c++17 -I$M -Ibuild/mut -o build/mut/prova.exe prova_strumento.cpp build/mut/strumento.cpp
	if ./build/mut/prova.exe > build/mut/esito.txt; then
		echo "mutazione $n: NON trovata  <-- prova cieca ($file: $a)"; cieche=$((cieche + 1))
	else
		echo "mutazione $n: trovata ($file: $a)"
	fi
done <<'MUT'
strumento.cpp|if (voce_attiva(s.voci\[i\]) \&\& s.voci\[i\].nota == nota) return i;|if (false) return i;
strumento.cpp|bool ok = classe == 0 ? !voce_attiva(s.voci\[i\])|bool ok = classe == 0 ? true
strumento.cpp|: classe == 1 ? !tasto_giu(s, i)|: classe == 1 ? true
strumento.cpp|s.orologio - s.eta\[i\] > s.orologio - s.eta\[migliore\]|s.orologio - s.eta[i] < s.orologio - s.eta[migliore]
strumento.cpp|if (tasto_giu(s, migliore)) s.note_rubate++;|
strumento.cpp|if (d2) { nota_on(s, d1); break; }|nota_on(s, d1); break;
strumento.cpp|if (s.pedale) s.tenuta\[i\] = true;|if (false) s.tenuta[i] = true;
strumento.cpp|if (s.tenuta\[i\]) { s.tenuta\[i\] = false; voce_rilascia(s.voci\[i\]);|if (s.tenuta[i]) { s.tenuta[i] = false;
strumento.cpp|\* BEND_SEMITONI \* 256) / 8192;|* BEND_SEMITONI * 256) / 4096;
strumento.cpp|v.scarto = s.bend;|v.scarto = 0;
strumento.cpp|d1 == 123) tutte_off(s);|d1 == 122) tutte_off(s);
strumento.cpp|if (x > 32767) { x = 32767; s.saturazioni++; }|if (x > 32767) { x = 32767; }
strumento.cpp|uscita\[2 \* i + 1\] = (int16_t)x;|uscita[2 * i + 1] = (int16_t)(x / 2);
coda.h|>= (uint32_t)N) { persi|> (uint32_t)N) { persi
coda.h|if (c == testa.load(std::memory_order_acquire)) return false;|if (c > testa.load(std::memory_order_acquire)) return false;
MUT
if [ $cieche -ne 0 ]; then echo "PROVA DA CORREGGERE: $cieche mutazioni non trovate"; exit 1; fi
echo "tutte le mutazioni trovate"
