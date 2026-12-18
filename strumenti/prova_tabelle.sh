#!/bin/sh
# prova_tabelle.sh - rigenera le tabelle, compila la prova, la lancia pulita (deve passare) e con ognuna
# delle mutazioni (deve fallire). Se una mutazione passa, la prova e' cieca: va corretta.
#   cd strumenti && sh prova_tabelle.sh
set -e
cd "$(dirname "$0")"
export PATH=/c/msys64/mingw64/bin:$PATH
"/c/Program Files/KiCad/10.0/bin/python.exe" -I genera_tabelle.py
mkdir -p build
g++ -O2 -std=c++17 -Wall -o build/prova_tabelle.exe prova_tabelle.cpp
./build/prova_tabelle.exe
cieche=0
for m in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21 22 23 24 25 26 27 28 29 30 31 32; do
	if ./build/prova_tabelle.exe $m > build/mutazione.txt; then
		echo "mutazione $m: NON trovata  <-- prova cieca"
		cieche=$((cieche + 1))
	else
		echo "mutazione $m: trovata ($(grep -m1 ERRORE build/mutazione.txt | sed 's/^ *//'))"
	fi
done
if [ $cieche -ne 0 ]; then echo "PROVA DA CORREGGERE: $cieche mutazioni non trovate"; exit 1; fi
echo "tutte le mutazioni trovate"
