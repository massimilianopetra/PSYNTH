#!/bin/sh
# confronta_brani.sh - suona i casi di brani_confronto/ con il motore "prima" (PRIMA = cartella con una copia di
# firmware/motore, default build/prima/motore) e con quello di oggi, poi li misura contro il Juno-60 vero.
#   cd strumenti && PRIMA=build/prima/motore sh misura_juno/confronta_brani.sh
set -e
cd "$(dirname "$0")/.."
export PATH=/c/msys64/mingw64/bin:$PATH
PRIMA=${PRIMA:-build/prima/motore}
B=misura_juno/brani_confronto
mkdir -p build/prima build/confronto_wav
g++ -O2 -std=c++17 -I $PRIMA -I../firmware/strumento -I../emulatore -o build/prima/suona_brano.exe suona_brano.cpp ../firmware/strumento/strumento.cpp ../emulatore/banchi_json.cpp
g++ -O2 -std=c++17 -I../firmware/motore -I../firmware/strumento -I../emulatore -o build/suona_brano.exe suona_brano.cpp ../firmware/strumento/strumento.cpp ../emulatore/banchi_json.cpp
for v in prima dopo; do
	E=build/suona_brano.exe; [ $v = prima ] && E=build/prima/suona_brano.exe
	for c in s1_accordo:11 s1_nota:11 s2_accordo:12 s3_attacco:13 s3_fine:13 brass_accordo:17 brass_nota:17 piano_cm7:21; do
		n=${c%%:*}; s=${c##*:}
		rm -f wav/tmp_cfr_*; $E $B/$n.txt tmp_cfr $s > /dev/null; mv wav/tmp_cfr_* build/confronto_wav/${n}_$v.wav
	done
done
"/c/Program Files/KiCad/10.0/bin/python.exe" -I misura_juno/confronta_brani.py "$PWD/misura_juno"
