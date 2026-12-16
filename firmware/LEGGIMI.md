# Firmware

Vuoto fino alla fine della fase 0. Struttura prevista (come l'AV-BOARD):
- `motore/`  parte PORTABILE (voci, inviluppi, miscela, tabelle costanti): compila sul PC e sul Pico;
- `pico/`    parte hardware (uscita audio, MIDI, USB, controlli), CMakeLists + compila.sh -> .uf2;
- `test/`    prove sul PC (WAV, confronti al bit, mutazioni).
