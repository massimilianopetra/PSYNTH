# Riferimenti (fotografia, NON modificare)

- `da_pps3/chip/` – generatori del PPS3 (`Emulator/src/video/`, commit 0365f95 del 16/12/2026): AY-3-8910,
  SCC, YM2413 (opll, gia' ottimizzato: 47,9% di un core a 252 MHz), YM3812 (opl2), tabelle costanti
  (`opl2_tab.h`, `opll_tab.h` da `genera_tabelle_fm.py`), `ricampiona.h` (49 716 -> 44 100 Hz).
  Stesso autore, licenza GPL v2 o successive. Autosufficienti: c'e' anche
  `tradu2413.*` (traduttore YM2413 -> YM3812, scartato all'ascolto, ma incluso da opl2/opll).
- `da_pps3/uscita/` – firmware dell'AV-BOARD: `audio.*` (PWM su GP21 + DMA a ping-pong), `pwm_audio.*`
  (sigma-delta, portabile), `sigla.*` (esempio di melodia col YM3812), `CMakeLists.txt`, `compila.sh`,
  `pico_sdk_import.cmake`. Il CMakeLists punta ai file del PPS3: e' un modello, non si compila da qui.
- `licenze_terzi/` – emu2413 (MIT) e ymfm (BSD-3): sorgenti da cui il PPS3 ha preso le REGOLE dei chip. Solo
  da leggere; licenze e intestazioni conservate.
