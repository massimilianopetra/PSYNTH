# PSYNTH

Sintetizzatore polifonico sottrattivo costruito attorno a un **Raspberry Pi Pico 2** (RP2350).
Progetto hobbistico di Massimiliano Petra (PetraBit), iniziato il 16/12/2026.

> **Stato:** fase 1, il motore del suono sul PC. Non c'è ancora firmware né hardware.

## Com'è pensato

- **Motore sottrattivo "stile Juno"**: l'architettura è ispirata ai polifonici analogici dei primi anni '80
  (Roland Juno-60), ma lo strumento è nuovo, con suoni propri.
  - Oscillatore per voce: dente di sega, quadra con PWM, sub-oscillatore un'ottava sotto, rumore.
  - Filtro passa-alto e filtro passa-basso risonante a 4 poli.
  - Inviluppo ADSR, LFO, chorus stereo.
- **16 voci** su un solo Pico 2: un core calcola l'audio, l'altro gestisce MIDI, encoder e display.
- **Uscita audio**: DAC **PCM5102A** (modulo già montato) in I2S dalla PIO, stereo, **48 kHz**.
- **Ingresso note**: **USB-MIDI**. Il Pico si presenta al PC come strumento MIDI.
- **Controlli**: 4–8 **encoder rotativi** e un **display TFT a colori da 2,8"** (320x240) a pagine.

## Come si lavora

- Il motore del suono è codice C++ **portabile, solo interi**, con tabelle costanti generate da script
  Python. Gira identico sul PC, dove si ascolta scrivendo file WAV, e sul Pico, dove cambia solo l'uscita.
- Ogni ottimizzazione deve dare campioni identici al bit. Ogni prova viene verificata inserendo guasti
  apposta.
- L'hardware usa solo componenti a foro passante (DIP), più moduli già montati.

Il progetto nasce dall'esperienza dell'AV-BOARD del PPS3: lì un Pico 2 genera in tempo reale AY-3-8910, SCC,
YM2413 e YM3812. Le misure e le lezioni di quel lavoro sono in
[`doc/esperienza_av_board.md`](doc/esperienza_av_board.md).

## Fasi

0. ~~Decisioni di progetto~~ (fatto, 16/12/2026)
1. Motore sul PC: una voce, poi 16 voci e chorus; da un file MIDI a un WAV
2. Il Pico che suona: I2S verso il PCM5102A, USB-MIDI, misura dei tempi
3. Polifonia completa, suoni, controlli (encoder e display a colori)
4. Hardware: breadboard, poi PCB con KiCad
5. Contenitore e manuale

## Struttura del repository

| Cartella | Contenuto |
|---|---|
| `doc/` | diario di lavoro, idee e decisioni, esperienza dell'AV-BOARD |
| `firmware/` | firmware del Pico 2 (vuoto per ora) |
| `strumenti/` | programmi di prova sul PC e generatori di tabelle (vuoto per ora) |
| `hardware/` | schemi, prototipi, PCB (vuoto per ora) |
| `datasheet/` | datasheet consultati, con indice in `LEGGIMI.md` |
| `riferimenti/` | codice preso dal PPS3 come riferimento (non si modifica) e licenze di terzi |

## Licenza

GNU General Public License v3 – vedi [`LICENSE`](LICENSE).
