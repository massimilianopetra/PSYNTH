#!/bin/sh
# compila.sh - compila l'emulatore e il monitor MIDI (g++ di MSYS2, eseguibili statici come nel PPS3).
#   cd emulatore && sh compila.sh
set -e
cd "$(dirname "$0")"
export PATH=/c/msys64/mingw64/bin:$PATH
M=../firmware/motore; S=../firmware/strumento
g++ -O2 -Wall -std=c++17 -I$M -I$S -I../strumenti main.cpp audio_pc.cpp banchi_json.cpp $S/strumento.cpp $S/psynth.cpp $S/pannello.cpp $S/grafica.cpp \
    -o psynth.exe -static -mwindows -lwinmm -lgdi32 -lole32 -lavrt -lcomdlg32
g++ -O2 -Wall -std=c++17 monitor_midi.cpp -o monitor_midi.exe -static -lwinmm
echo "compilati psynth.exe e monitor_midi.exe"
