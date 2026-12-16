# PSYNTH – diario di lavoro

## 16/12/2026 (mercoledì) – nascita del progetto

### Fatto
- Progetto creato dalla sessione del PPS3, subito dopo la prima prova riuscita dell'audio dell'AV-BOARD
  (LM358 su breadboard, jukebox YM2413 + AY + SCC sul Pico vero).
- `CLAUDE.md` con le regole ereditate dal PPS3; `doc/esperienza_av_board.md` (misure, errori, metodo);
  `doc/idee_iniziali.md` (strade possibili e domande).
- Copiati in `riferimenti/da_pps3/` i generatori dei chip e l'uscita audio del firmware (commit PPS3 0365f95),
  in `datasheet/` RP2350, Pico 2, LM358, YM2413, YM3812, AY-3-8910.

- Prima decisione dell'utente: **uscita audio col PCM5102A** (modulo da ~3 $), il PWM solo per le prove.
  Confronto PWM/PCM in `doc/idee_iniziali.md` par. 4.

- Collegato il repository a GitHub (massimilianopetra/PSYNTH, con LICENSE GPL v3 dal primo commit remoto).
- Fase 0, decisioni dell'utente: **stile Juno-60** (sottrattivo, strumento proprio), **16 voci su un solo
  Pico 2**, **USB-MIDI**, **encoder rotativi**, **48 kHz**. Bilancio stimato (non misurato): ~150–250 cicli per voce +
  chorus su ~5 250 cicli per campione per core a 252 MHz / 48 kHz. Stile DX7 scartato per ora (96 operatori:
  con le misure del PPS3 non starebbe in un Pico).
- Poi: Pico come **device USB-MIDI collegato al PC**, **4–8 encoder + display OLED**. Fase 0 chiusa.

### Prossimi passi
1. Fase 1 (confermata, 48 kHz, prima voce "come il Juno"): tabelle → oscillatore PolyBLEP → filtri →
   ADSR/LFO/VCA → voce completa (WAV) → 16 voci → chorus stereo → da file MIDI a WAV.
2. Fase 2: il Pico che suona (I2S verso il PCM5102A, USB-MIDI device, misura dei cicli per voce).

### Hardware a disposizione
- 2 Pico 2 (uno sul prototipo dell'AV-BOARD), LM358, materiale del prototipo audio dell'AV-BOARD.
