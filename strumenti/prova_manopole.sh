#!/bin/sh
# prova_manopole.sh - prova di emulatore/manopole.h (deve passare), poi con copie guastate apposta (devono fallire).
#   cd strumenti && sh prova_manopole.sh
set -e
cd "$(dirname "$0")"
export PATH=/c/msys64/mingw64/bin:$PATH
mkdir -p build
E=../emulatore
g++ -O2 -std=c++17 -Wall -I$E -o build/prova_manopole.exe prova_manopole.cpp
./build/prova_manopole.exe

cieche=0
rm -rf build/mut_man
n=0
while IFS='|' read -r da a; do
	n=$((n + 1))
	# SOLO="3 17": solo le mutazioni con quei numeri (quelle delle righe toccate)
	if [ -n "$SOLO" ]; then case " $SOLO " in *" $n "*) ;; *) continue ;; esac; fi
	mkdir -p build/mut_man/$n && cp $E/manopole.h build/mut_man/$n/
	sed -i "s#$da#$a#" build/mut_man/$n/manopole.h
	if cmp -s build/mut_man/$n/manopole.h $E/manopole.h; then
		echo "mutazione $n: testo non trovato ($da)"; cieche=$((cieche + 1)); continue
	fi
	g++ -O2 -std=c++17 -Ibuild/mut_man/$n -o build/mut_man/$n/prova.exe prova_manopole.cpp
	if ./build/mut_man/$n/prova.exe > build/mut_man/$n/esito.txt; then
		echo "mutazione $n: NON trovata  <-- prova cieca ($a)"; cieche=$((cieche + 1))
	else
		echo "mutazione $n: trovata ($a)"
	fi
done <<'MUT'
if (v == 0 |if (v == 99 
(v >= 16 \&\& v <= 48)|(v >= 17 \&\& v <= 48)
else if (v <= 15 |else if (v <= 14 
else if (v == prima) m.modo = MANOPOLA_RELATIVA_64;|
return MANOPOLE_VERSO \* (v < 64 ? v : v - 128);|return MANOPOLE_VERSO * (v < 64 ? v : 128 - v);
return MANOPOLE_VERSO \* (v - 64);|return MANOPOLE_VERSO * (v - 65);
return prima >= 0 ? v - prima : 0;|return prima >= 0 ? v - prima : v;
m.ultimo = v;|
MUT
if [ $cieche -ne 0 ]; then echo "PROVA DA CORREGGERE: $cieche mutazioni non trovate"; exit 1; fi
echo "tutte le mutazioni trovate"
