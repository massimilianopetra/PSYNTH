# Promemoria per la prossima sessione (scritto il 17/12/2026)

## Dove siamo
Fase E fatta (da ascoltare): 64 suoni in 8 banchi da 8 (11-88), memorie con nome salvate in
`emulatore/memorie.psy`, livelli equilibrati, pannello con 8 pulsanti + 8 encoder e macchina a stati
(1 PLAY, 2-7 pagine, 8 ENTER/SALVA), strisce PetraBit sul pannello dell'emulatore.

## Da fare per primo (utente)
0. `memorie.psy` cancellato. Provare Ctrl+O con `resource/juno60_all_presets_0_127.json`, confrontare i suoni
   (anche con `juno_*.wav`), Ctrl+S per esportare, Ctrl+R per tornare ai suoni di fabbrica.
1. **Ricompilare e provare l'emulatore** (`emulatore/compila.sh`): pulsanti con clic, F1-F8 o pad della MPK in
   modo CC (CC 16-23, canale 10). In PLAY: K1 banco, K2 suono.
   Salvare un suono: pulsante 8, K1-K2 dove, K3-K4 nome, pulsante 8 di nuovo.
2. **Ascoltare i 64 suoni** e dire quali rifare; **ascoltare i WAV** `strumenti/wav/bach_e_*.wav` (nomi inglesi).
3. **Dire che cosa correggere del pannello** (disposizione, comandi rapidi di PLAY, colori, scritte).
4. Restano aperte: la forma "NO" (oscillatore spento, ora usata da VENTO, ONDE, RULLANTE) e il nome.

## Poi – da confermare con l'utente
- **D2**: tempi veri (ms / s) nelle caselle degli inviluppi.
- **F**: lettore di file MIDI.
- Ottimizzare le divisioni a 64 bit per blocco (campioni identici + mutazioni); **B** (rimandata): misure sul
  Pico vero, memorie nella flash, ILI9341 (ordine dei byte, orientamento, comandi dal datasheet).

## Come ripartire
Leggere `CLAUDE.md`, poi `doc/diario.md` (sezione "Fase E"), poi questo file.
