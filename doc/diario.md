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

### Fase 1, passi 1-2: tabelle e oscillatore
- `strumenti/genera_tabelle.py` -> `firmware/motore/tabelle.h` (24 KB): incremento di fase (un'ottava in
  1/256 di semitono, le altre spostando), coefficienti ADSR (attacco 1 ms-3 s verso 1,5; calo 2 ms-12 s),
  LFO 0,1-30 Hz e ritardo 0-3 s, coefficiente G del filtro a 48 e 96 kHz (taglio come altezza, passi di
  1/8 di semitono), tanh per la saturazione. Nessun valore vicino a mezzo.
- `strumenti/prova_tabelle.sh`: errore massimo 0,0023 cent, La = 439,99999 Hz, tempi d'inviluppo entro
  l'1% (+2 campioni), il rilascio finisce sempre (il piu' lungo 21 s fino a -72 dB). 10 mutazioni su 10.
  Da sapere: con lo spostamento aritmetico a destra il calo verso il basso converge esattamente, la salita
  si fermerebbe prima del bersaglio (per questo l'attacco punta a 1,5).
- `firmware/motore/oscillatore.h`: dente di sega, impulso PWM, sub, rumore, PolyBLEP a interi (divisione
  sostituita da un reciproco calcolato quando cambia l'altezza).
- `strumenti/prova_oscillatore.sh`: confronto campione per campione con PolyBLEP in double (scarto 4e-5),
  aliasing misurato con FFT: PolyBLEP toglie ~16 dB (Do7: da 12,5 a 28,4 dB; Do5: da 18,7 a 34,5 dB).
  La misura stessa e' controllata con un dente di sega ideale (88,9 dB). 8 mutazioni su 8.
  Lezioni: (1) la prima finestra (Hann) falsava la misura, l'ha scoperto il controllo del metodo;
  (2) la misura dell'aliasing da sola non trovava un PolyBLEP sbagliato: serviva il confronto con la formula;
  (3) un mutante "equivalente" (< diventato <=, mai diverso) non e' un guasto: sostituito con uno vero.
- WAV in `strumenti/wav/` (non nel repository, `.gitignore`): 01/02 salita ingenua contro PolyBLEP,
  03 PWM, 04 arpeggio sega/sub/impulso, 05 rumore. Da ascoltare dall'utente.
- Il rumore non ha ancora una prova propria.

### Fase 1, passi 3-4: filtro, inviluppo, LFO, voce; prima musica
- Nuova regola dell'utente: ogni passo che cambia il suono finisce con un WAV di musica vera (CLAUDE.md).
- `firmware/motore/filtro.h`: passa-basso a 4 poli TPT con l'anello risolto senza ritardo, saturazione
  2 tanh(u/2) sull'ingresso, k massimo 4,4; passa-alto a un polo (3 tagli provvisori: 92/185/370 Hz).
  `inviluppo.h` (ADSR, la nota ripetuta riparte dal livello attuale), `lfo.h` (triangolo + ritardo, unico
  per lo strumento), `voce.h` (oscillatore -> passa-alto -> passa-basso -> VCA, blocchi di 16 campioni,
  parametri 0-127 come manopole, modo "porta" del VCA).
- `strumenti/prova_voce.sh`: taglio entro 0,03 cent dalla formula; risposta dei filtri entro 0,017 dB da
  H1^4/(1 + k H1^4) (116 misure); modello in double con quadra a 4,0 e risonanza massima entro 0,0008;
  auto-oscillazione intonata entro 0,1 cent, ampiezza 0,29; inviluppo e LFO; guadagno della voce (dente di
  sega pieno -> picco 0,567); 40 suoni estremi senza trabocchi, picco 0,73. 15 mutazioni su 15.
  Lezioni: tre mutazioni sfuggivano alla prima versione. (1) Il valore "atteso" calcolato con la funzione
  da provare nasconde i suoi errori: serve la formula indipendente. (2) Il limite contro il trabocco non era
  mai raggiunto: serve un modello di riferimento pilotato al massimo. (3) Senza una prova del livello un
  guadagno sbagliato passa inosservato.
- `strumenti/suona_brano.cpp` + `brani/bach_preludio_bwv846.txt` (battute 1-19 a memoria + accordo
  finale): WAV `bach_1_pluck`, `bach_2_archi`, `bach_3_clavi` (5 voci provvisorie, una per posizione
  dell'arpeggio). WAV tecnici 06 (taglio che sale e scende), 07 (auto-oscillazione), 08 (inviluppo del filtro).
  Tutti i WAV per l'ascolto sono portati a -1 dB di picco (solo sul PC).
- Compilato per Cortex-M33: voce_blocco usa 5-6 divisioni a 64 bit per blocco per voce (profondita',
  risonanza, reciproco del filtro, reciproco dell'oscillatore): stimato ~10% di un core con 16 voci.
  **Prima ottimizzazione da fare** (con la prova "campioni identici"): convertire i parametri 0-127 solo
  quando cambia il suono.
- Da decidere a orecchio: tagli del passa-alto, curve delle manopole, filtro a 96 kHz (tabella pronta).

### Fase 1b - emulatore: passi 1-3
- Decisioni: 8 encoder con pulsante, OLED 128x64, pannello realistico + finestra tecnica, emulatore come
  firmware vero compilato per Windows (vedi CLAUDE.md). Tastiera dell'utente: Akai MPK mini mk3.
- `emulatore/monitor_midi.exe`: Windows vede la tastiera come "MPK mini 3" (unico ingresso MIDI).
  Messaggi di manopole, pad e joystick da vedere con l'utente.
- `firmware/strumento/`: `strumento` (16 voci; assegnazione: stessa nota -> stessa voce, poi voce ferma da
  piu' tempo, poi rilasciata da piu' tempo, poi la piu' vecchia = nota rubata; pedale 64, pitch bend +-2
  semitoni, modulazione -> vibrato, CC 120/123, saturazioni contate), `coda.h` (un produttore, un
  consumatore, indici atomici; messaggi persi contati), `suoni.h` (3 suoni di fabbrica), `psynth`
  (livello comune Pico/emulatore: core 1 mette i messaggi, core 0 li applica a ogni blocco di 16 campioni).
- `strumenti/prova_strumento.sh`: 15 mutazioni su 15. Lezioni: una prova con una nota premuta e rilasciata
  senza tempo in mezzo non prova niente (il livello e' ancora 0); "saturazioni > 0" non bastava, serve il
  conteggio esatto; nella lista delle mutazioni niente "||" (e' il separatore); "(void)f()" chiama comunque f.
- `emulatore/psynth.exe` (`compila.sh`): audio waveOut 4 x 256 campioni (21 ms), MIDI dalla MPK, tastiera
  del PC e clic come riserva, 16 spie, contatori (blocchi mancati, saturazioni, note rubate, messaggi persi,
  carico del PC), suoni F2-F4, registrazione F5 in `emulatore/registrazioni/`.
- Errore mio: su Windows i nomi dei file non distinguono maiuscole e minuscole; cancellando i "vecchi"
  bach_*_pluck.wav ho cancellato i nuovi bach_*_PLUCK.wav. Rigenerati (stesso contenuto), nomi in minuscolo.

### Fase 1b - emulatore: passo 4, pannello
- Monitor MIDI con la MPK mini mk3 dell'utente: K1 = CC 70, K2 = CC 71 (canale 1, modo ASSOLUTO, passi di 1);
  joystick orizzontale = pitch bend -8192..+8191 (torna a 0), verticale = CC 1. Pad e fine corsa non visti.
  In modo assoluto una manopola a 127 non manda piu' niente: eventualmente impostarle "relative" con il
  programma di Akai (da verificare per la mk3).
- `strumenti/genera_font.py` -> `firmware/strumento/font.h`: carattere 5x7 disegnato da zero (54 caratteri,
  solo maiuscole). `display.h`: buffer 128x64 con l'ordine dei controllori SSD1306/SH1106 (da confermare sul
  datasheet del modulo scelto).
- `parametri.h`: 22 parametri del suono, ognuno con un CC (20-31, 102-111) per andare dal pannello allo
  strumento attraverso la coda (e da un PC). `pannello`: 3 pagine (oscillatore, filtri, inviluppo + suono e
  volume), caselle 2 x 4 come gli encoder, E8 premuto = pagina dopo, E1 = pagina prima, casella toccata
  evidenziata 2 s. Il pannello tiene una copia del suono e osserva i messaggi da fuori.
- `strumenti/prova_pannello.sh`: 20 000 azioni a caso (encoder, pagine, messaggi da fuori): la copia del
  pannello resta uguale al suono vero. 16 mutazioni su 16 (una sfuggiva: il passo tra i caratteri; aggiunta
  la prova con due lettere). `strumenti/prova_tutto.sh` lancia tutte le prove.
- Emulatore: pannello realistico (alluminio, OLED ingrandito con i pixel, 8 encoder 2 x 4 con zigrinatura che
  gira, LED ACCESO/MIDI/SATURA/REC), tastiera MIDI sotto, finestra tecnica con F9. Manopole K1-K8 = E1-E8
  (differenza tra due valori). `--foto file.bmp` e `--misura file.txt` per controllarlo senza aprirlo.
  Il thread della finestra usava il 33% di un core: ora ridisegna solo quando cambia qualcosa (4% a riposo).

### Prossimi passi
1. Fase 1 (confermata, 48 kHz, prima voce "come il Juno"): tabelle → oscillatore PolyBLEP → filtri →
   ADSR/LFO/VCA → voce completa (WAV) → 16 voci → chorus stereo → da file MIDI a WAV.
2. Fase 2: il Pico che suona (I2S verso il PCM5102A, USB-MIDI device, misura dei cicli per voce).

### Hardware a disposizione
- 2 Pico 2 (uno sul prototipo dell'AV-BOARD), LM358, materiale del prototipo audio dell'AV-BOARD.
