#!/bin/sh
# confronta.sh - suona le prove del Juno-60 con il nostro motore e misura le due serie di WAV.
#   cd strumenti/misura_juno && sh confronta.sh dco [--dettagli]
#   cd strumenti/misura_juno && sh confronta.sh inviluppo [--curva]
#   cd strumenti/misura_juno && sh confronta.sh filtro [--risposta]
#   cd strumenti/misura_juno && sh confronta.sh lfo [--curva]
#   cd strumenti/misura_juno && sh confronta.sh chorus [--curva]
# Scrive i WAV nostri in strumenti/build/juno_prove/GRUPPO/ (misure, non per l'ascolto; ignorata da git) e le misure in
# misure_juno.txt e misure_psynth.txt nella stessa cartella. Non cambia il motore: lo usa e basta.
set -e
cd "$(dirname "$0")"
export PATH=/c/msys64/mingw64/bin:$PATH
PY="/c/Program Files/KiCad/10.0/bin/python.exe"
R=../../resource/juno60_registrazioni
GRUPPO=${1:-dco}
shift || true
OUT=../build/juno_prove/$GRUPPO
mkdir -p ../build "$OUT"
g++ -O2 -std=c++17 -Wall -I../../firmware/motore -I.. -o ../build/suona_prove.exe suona_prove.cpp
../build/suona_prove.exe "$GRUPPO" "$OUT"
if [ "$GRUPPO" = dco ]; then
	"$PY" -I misura.py "$@" "$R/Baseline/Juno 60 Base Setting 2s.wav" "$R"/DCO/*/*.wav > "$OUT/misure_juno.txt"
	"$PY" -I misura.py "$@" "$OUT"/*.wav > "$OUT/misure_psynth.txt"
elif [ "$GRUPPO" = chorus ]; then
	"$PY" -I misura_chorus.py "$@" "$R"/Chorus/*.wav > "$OUT/misure_juno.txt"
	"$PY" -I misura_chorus.py "$@" "$OUT"/*.wav > "$OUT/misure_psynth.txt"
elif [ "$GRUPPO" = lfo ]; then
	"$PY" -I misura_lfo.py "$@" "$R"/LFO/*/*.wav > "$OUT/misure_juno.txt"
	"$PY" -I misura_lfo.py "$@" "$OUT"/*.wav > "$OUT/misure_psynth.txt"
elif [ "$GRUPPO" = filtro ]; then
	"$PY" -I misura_filtro.py "$@" --vcf "$R/Filter/VCF" --hpf "$R/Filter/HPF" --sega "$R/DCO/Sawtooth" > "$OUT/misure_juno.txt"
	"$PY" -I misura_filtro.py "$@" --vcf "$OUT" --hpf "$OUT" --sega "$OUT" > "$OUT/misure_psynth.txt"
	"$PY" -I misura_filtro.py --curva --tempo "$R/Baseline/Juno 60 Base Setting 2s.wav" "$R"/Envelope/LPF/*.wav >> "$OUT/misure_juno.txt"
	"$PY" -I misura_filtro.py --curva --tempo "$OUT/Juno 60 Base Setting 2s.wav" "$OUT"/*Env*.wav >> "$OUT/misure_psynth.txt"
else
	# il filtro mosso dall'inviluppo (Envelope/LPF) si confronta insieme al filtro
	"$PY" -I misura_inviluppo.py "$@" "$R"/Envelope/Attack/*.wav "$R"/Envelope/Decay/*.wav "$R"/Envelope/Release/*.wav > "$OUT/misure_juno.txt"
	"$PY" -I misura_inviluppo.py --pwm "$@" "$R"/Envelope/PWM/*.wav >> "$OUT/misure_juno.txt"
	"$PY" -I misura_inviluppo.py "$@" "$OUT"/*Attk*.wav "$OUT"/*Dcy*.wav "$OUT"/*Rel*.wav > "$OUT/misure_psynth.txt"
	"$PY" -I misura_inviluppo.py --pwm "$@" "$OUT"/*PWM*.wav >> "$OUT/misure_psynth.txt"
fi
echo "misure in $OUT/misure_juno.txt e $OUT/misure_psynth.txt"
