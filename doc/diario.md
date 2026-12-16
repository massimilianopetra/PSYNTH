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

### Prossimi passi
1. Fase 0: rispondere alle domande di `doc/idee_iniziali.md` e scrivere le decisioni in `CLAUDE.md`.
2. Fase 1: motore del suono sul PC con uscita WAV.

### Hardware a disposizione
- 2 Pico 2 (uno sul prototipo dell'AV-BOARD), LM358, materiale del prototipo audio dell'AV-BOARD.
