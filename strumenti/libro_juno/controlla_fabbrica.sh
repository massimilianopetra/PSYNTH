#!/bin/sh
# controlla_fabbrica.sh - suoni.h deve essere identico a fabbrica_corretta.json (righe 11-78) e i suoni scelti
# devono tornare con manuale e nastro.   cd strumenti && sh libro_juno/controlla_fabbrica.sh 11 12 13 17 21
set -e
cd "$(dirname "$0")/.."
export PATH=/c/msys64/mingw64/bin:$PATH
g++ -O2 -std=c++17 -I../firmware/motore -I../firmware/strumento -I../emulatore -o build/json_a_suoni.exe json_a_suoni.cpp ../firmware/strumento/strumento.cpp ../emulatore/banchi_json.cpp
./build/json_a_suoni.exe libro_juno/fabbrica_corretta.json 2>/dev/null | grep 'riga("' | head -56 > build/da_json.txt
grep 'riga("' ../firmware/strumento/suoni.h | head -56 | tr -d '\r' > build/in_suoni.txt
if diff build/da_json.txt build/in_suoni.txt > /dev/null; then echo "suoni.h = fabbrica_corretta.json (56 righe identiche)"
else echo "ATTENZIONE: suoni.h diverso da fabbrica_corretta.json:"; diff build/da_json.txt build/in_suoni.txt; exit 1; fi
"/c/Program Files/KiCad/10.0/bin/python.exe" -I libro_juno/controlla_fabbrica.py "$@"
