# Promemoria per la prossima sessione (scritto il 16/12/2026)

## Dove siamo
Passo C finito e messo su GitHub: voce nuova (7 forme d'onda su un encoder, 2 ADSR, velocity, ottava,
glide, LFO a 4 forme, unisono 1/2/4/8, chorus stereo I/II/I+II), display a colori 320x240 con le curve,
7 pagine (pad 1-7 della MPK), manopole della MPK in modo RELATIVO. `strumenti/prova_tutto.sh` tutto OK.

## Da fare per primo (utente)
1. **Provare l'emulatore con la MPK mini** (ricompilarlo prima con `emulatore/compila.sh`: la versione vecchia
   faceva i salti con le manopole relative). Girare le pagine con i pad 1-7, scegliere i suoni nella pagina SUONI.
2. **Ascoltare i WAV** in `strumenti/wav/`: `bach_1..8_*.wav` (stereo, strumento vero) e `09_triangolo_seno.wav`.
3. **Decidere sulla forma "NO"** (oscillatore spento, restano sub e rumore): tenerla o toglierla.
4. **Controllare nel monitor MIDI i numeri CC dei pad 5-8** (in modo CC): supposti 24-27, visti solo 20-23.

## Poi (se l'ascolto va bene) – da confermare con l'utente
- **Fase E**: suoni di fabbrica nuovi, livelli equilibrati (PLUCK troppo piano, ORGANO satura a volume 100),
  64 memorie con nome.
- **D2**: tempi veri (ms / s) nelle caselle degli inviluppi.
- **F**: lettore di file MIDI.
- Ottimizzare le divisioni a 64 bit per blocco (campioni identici + mutazioni): sul PC il carico è passato
  dal 2-6% al 12%, il bilancio sul Pico va rifatto.
- **B** (rimandata dall'utente): misure sul Pico vero, compreso il tempo di invio di un'immagine all'ILI9341;
  verificare sul datasheet dell'ILI9341 ordine dei byte, orientamento e comandi.

## Come ripartire
Leggere `CLAUDE.md`, poi `doc/diario.md` (sezioni "Passo C - voce nuova" e "Prossimi passi"), poi questo file.
