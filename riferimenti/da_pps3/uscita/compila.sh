#!/bin/sh
# Compila il firmware della scheda video -> build/scheda.uf2 (da copiare sul disco RP2350 con BOOTSEL
# premuto). Opzione: sh compila.sh 150000 per il clock nominale di 150 MHz (default 252 MHz).
T=/d/HobbyMassi/tools
export PATH=/c/msys64/mingw64/bin:$T/arm-gnu-14.2/bin:$PATH
export PICO_SDK_PATH=$T/pico-sdk PICO_TOOLCHAIN_PATH=$T/arm-gnu-14.2
cd "$(dirname "$0")"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSYS_KHZ=${1:-252000} && ninja -C build
