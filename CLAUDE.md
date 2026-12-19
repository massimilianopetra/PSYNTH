# PSYNTH – sintetizzatore con uno o più Raspberry Pi Pico 2

Progetto di Massimiliano Petra (PetraBit), nato il 16/12/2026 dall'esperienza dell'AV-BOARD, la scheda
audio/video del PPS3 (`D:\HobbyMassi\PPS3`, cartella `Hardware/SchedaVideo`): lì un solo Pico 2 genera in
tempo reale AY-3-8910, SCC, YM2413 e YM3812 e li suona con il PWM e un filtro con l'LM358. Qui si parte da
quello che lì ha funzionato per costruire un **sintetizzatore musicale vero**, da suonare con una tastiera.

**Prima di lavorare leggere:**
1. `doc/esperienza_av_board.md` – tutto quello che si è imparato (misure vere, errori, tecniche): è la base.
2. `doc/idee_iniziali.md` – possibili strade e domande aperte per l'utente.
3. `doc/diario.md` – cosa è stato fatto e cosa viene dopo (aggiornarlo a ogni sessione).

## Regole di lavoro (le stesse del PPS3)
- Scrivere in **italiano** (anche i commenti nel codice; nomi in italiano dove naturale).
- Lavorare **per fasi**: a fine fase fermarsi, riassumere e attendere conferma. Le decisioni di progetto le
  prende l'utente: proporre (con una raccomandazione), non decidere da soli.
- Hardware: **solo componenti DIP / foro passante** (moduli già montati come il Pico 2 ammessi). Resistenze e
  diodi sempre **sdraiati**, mai in piedi; mai reti SIP a resistenze isolate; **mai pezzi sotto il Pico o sotto
  moduli/basette**, né sovrapposti (se manca spazio si ingrandisce la scheda).
- **Pinout mai a memoria**: verificarli sui datasheet ufficiali. Copie locali in `datasheet/` con indice in
  `datasheet/LEGGIMI.md`: aggiungere lì ogni datasheet nuovo consultato. Pin dubbi o misure meccaniche non
  documentate → chiedere, non decidere.
- Fornitori: **Reichelt** per primo (preferito, ordini piccoli), poi Mouser/DigiKey. Prima di scegliere un chip
  verificare che esista **in DIP su Reichelt** (il 74HC238 DIP era introvabile: meglio chip comuni + porte).
  Mai AliExpress/eBay/broker per chip "rari": i VIA comprati lì erano falsi.
- Niente codice altrui copiato dentro il firmware: si scrive da zero, ispirandosi alle regole documentate.
  Eccezione: il codice dei chip del PPS3 (stesso autore, GPL v2 o successive) in `riferimenti/da_pps3/`.
  `riferimenti/licenze_terzi/` (emu2413 MIT, ymfm BSD-3) = solo da leggere, come nel PPS3.
- Commit e push solo su richiesta dell'utente.
- **Ogni passo che cambia il suono finisce con un WAV di musica vera** (regola dell'utente, 16/12/2026), oltre
  ai suoni di prova tecnici: brani di pubblico dominio (es. Bach, musica tradizionale) o file MIDI dell'utente,
  mai arrangiamenti protetti. I WAV restano in `strumenti/wav/` finché l'utente non decide di cancellarli.

## Regole tecniche ereditate (provate sull'AV-BOARD)
- **Stessa matematica su PC e su Pico**: il motore del suono è codice portabile, solo interi, tabelle
  COSTANTI nel sorgente (generate da uno script Python), niente sin/pow/log all'avvio. Sul PC si prova e si
  ascolta (WAV); sul Pico cambia solo l'uscita.
- Ogni ottimizzazione deve dare **campioni identici** (prova contro una copia congelata del codice) e ogni
  prova va verificata con **errori iniettati apposta** (mutazioni): una prova che non trova guasti non vale.
- L'**audio è l'orologio**: gli eventi (note, controlli) si applicano sul campione giusto; tutto il resto
  (USB, schermo, calcoli lunghi a fette) non deve mai far mancare un blocco audio. Contatore dei blocchi
  mancati sempre visibile.

## Strumenti (già installati per il PPS3, autorizzati)
- Pico SDK 2.3.1 in `D:\HobbyMassi\tools\pico-sdk`, Arm GNU Toolchain 14.2 in `D:\HobbyMassi\tools\arm-gnu-14.2`,
  cmake / ninja / g++ di MSYS2 (`/c/msys64/mingw64/bin`). Modello di compilazione:
  `riferimenti/da_pps3/uscita/compila.sh` + `CMakeLists.txt` (copy_to_ram, 252 MHz, USB veloce).
- Terminale: PuTTY. Un solo programma alla volta sulla COM del Pico.
- Python: NON c'è un Python di sistema (il comando `python` apre il Microsoft Store). Si usa quello di KiCad:
  `PY="/c/Program Files/KiCad/10.0/bin/python.exe"; "$PY" -I script.py`. Per i PCB, se e quando servirà: KiCad 10 (`/c/Program Files/KiCad/10.0/bin`)
  con l'approccio del PPS3 (tabelle CSV fonte di verità → script che generano schematico e PCB).

## Struttura
```
CLAUDE.md                  questo file
README.md                  presentazione del progetto (per chi visita GitHub)
doc/esperienza_av_board.md lezioni dell'AV-BOARD: Pico 2, audio PWM, filtro, misure, metodo
doc/idee_iniziali.md       strade possibili, bilancio delle voci, domande per l'utente (fase 0)
doc/diario.md              diario di lavoro
datasheet/                 RP2350, Pico 2, LM358, YM2413, YM3812, AY-3-8910 (+ LEGGIMI.md)
riferimenti/da_pps3/chip/  generatori dei chip del PPS3 (AY, SCC, YM2413, YM3812, tabelle) – commit 0365f95
riferimenti/da_pps3/uscita/ uscita audio PWM + sigma-delta + DMA, CMakeLists e compila.sh del firmware
riferimenti/licenze_terzi/ emu2413 (MIT) e ymfm (BSD-3): solo consultazione
firmware/motore/           motore del suono portabile (PC e Pico): tabelle.h generato, oscillatore.h, ...
firmware/strumento/        logica dello strumento portabile: 16 voci, MIDI, 64 memorie, pannello a stati, display, curve
hardware/                  schemi, prototipi su breadboard, PCB (vuoto)
emulatore/                 emulatore per Windows (strato hardware del PC); banchi_json = import/export JSON
resource/                  materiale dell'utente (banco JSON "Juno-60 0-127", foto): solo da leggere
strumenti/                 generatore di tabelle, prove con mutazioni (*.sh), wav/ = suoni di prova (ignorati da git)
```
`riferimenti/` è una FOTOGRAFIA: non si modifica. Quello che serve si porta in `firmware/` e da lì evolve.

## Decisioni prese
- **Uscita audio = DAC PCM5102A su modulo già montato** (16/12/2026, utente: "100% si lavora in PCM"): I2S
  dalla PIO, stereo, 44,1/48 kHz. Eccezione SMD ammessa perché è un modulo, come il Pico. Il PWM + LM358
  dell'AV-BOARD resta solo come uscita di prova. Confronto e cose da verificare: `doc/idee_iniziali.md` par. 4.
- **Motore = sottrattivo "stile Juno"** (16/12/2026): architettura ispirata al Roland Juno-60 (DCO con dente di
  sega / quadra PWM / sub-oscillatore / rumore, passa-alto, passa-basso risonante 4 poli, ADSR, LFO, chorus
  stereo), ma strumento **nuovo e proprio**: niente suoni di fabbrica, nomi o grafica copiati.
  **16 voci**. Lo stile DX7 (FM) resta un possibile secondo motore più avanti.
- **Un solo Pico 2** (16/12/2026): core 0 = audio, core 1 = MIDI, encoder, display. Il motore si scrive a
  "voci" separate dalla miscela, così un secondo Pico come scheda voci resta possibile se le misure lo
  chiederanno.
- **Ingresso note = USB-MIDI, Pico come device collegato al PC** (16/12/2026): la tastiera va al PC, che
  inoltra il MIDI. Host USB per tastiere dirette: forse più avanti.
- **Controlli = 4–8 encoder rotativi + display a pagine** (16/12/2026; OLED poi diventato TFT a colori), non potenziometri. Numero
  esatto, modello del display e collegamento da decidere in fase di hardware (pinout sui datasheet).
- **Campionamento 48 kHz** (16/12/2026). **Prima voce "come il Juno"**: 1 oscillatore (dente di sega, quadra
  PWM, sub, rumore), passa-alto, passa-basso 4 poli risonante, un ADSR condiviso filtro/volume, LFO. Le
  estensioni proprie (2 oscillatori con detune, inviluppi separati) vengono dopo.
- **Strumento NOSTRO, non un clone del Juno-60** (16/12/2026, utente): se ne prendono le logiche
  (oscillatori, filtro, inviluppi, LFO, chorus, memorie), non l'architettura identica. Piano "fatto per bene"
  (doc/diario.md): A audio WASAPI -> C+D voce nuova + display con grafica (curva ADSR, forme d'onda...) ->
  E suoni e 64 memorie -> F lettore di file MIDI; B (misura sul Pico vero) rimandata dall'utente.
  Forme d'onda su un solo encoder: SEGA, QUADRA, IMPULSO (PWM), TRIANGOLO, SENO.
- **8 encoder con pulsante + display TFT a colori da 2,8" 320x240, controllore ILI9341 su SPI**
  (16/12/2026, sostituisce l'OLED 128x64): **senza touch** (comandi solo dagli encoder). Immagine in memoria
  a **8 bit con tavolozza** (75 KB), convertita in RGB565 a strisce mentre parte con la DMA. Pinout,
  ordine dei byte e comandi da verificare sul datasheet dell'ILI9341 nella fase hardware.
- **Prima voce nuova (passo C) = 1 DCO + sub + rumore** "come il Juno" (16/12/2026, utente), con la forma
  d'onda su un encoder; il secondo oscillatore eventualmente dopo.
- **Emulatore sul PC** (16/12/2026): il firmware vero compilato per Windows, come nel PPS3 (Win32 + GDI +
  winmm, eseguibile statico, g++ di MSYS2). Codice comune in `firmware/strumento/`, cambia solo lo strato
  hardware: audio a blocchi su waveOut, MIDI da `midiIn` (tastiera dell'utente: **Akai MPK mini mk3**, le
  8 manopole = gli 8 encoder), display = stesso buffer a colori ingrandito 2 volte, contatore dei blocchi mancati.
  Pannello **realistico** + finestra tecnica apribile a parte. Piano in `doc/diario.md`.
- **Strumento compatibile ma migliore, non un Juno-60** (17/12/2026, utente): suoni in **8 banchi da 8**
  (numeri 11-88, 64 memorie con nome; cambio di programma MIDI 0-63).
- **Pannello = 8 pulsanti + 8 encoder** (17/12/2026, utente, sul modello dell'immagine data): macchina a
  stati, pulsante 1 PLAY (banco, suono e nome ben visibili), 2-7 pagine dei parametri (con le curve),
  8 ENTER = salva / conferma. Si corregge "piano piano" con l'utente.
- **Strisce del pannello = colori PetraBit: rosso, bianco, blu, rosso**, sottili (17/12/2026, utente).
- **Banchi JSON nel formato "Juno-60 0-127"** (17/12/2026, utente): import/export dall'emulatore (Ctrl+O /
  Ctrl+S) per caricare e confrontare i suoni del file dell'utente (`resource/`) a fini di debug, con la
  sezione `PSYNTH` per i parametri in piu' (forma, LFO, inviluppo del filtro, velocity, glide, unisono).
  Il file si legge a richiesta: i suoni di fabbrica del firmware restano nostri. Ctrl+R = reset di
  fabbrica a scelta: suoni, song o tutto (con conferma; 19/12/2026). Le impostazioni di SETUP si salvano da
  sole in fondo a `song.psq` (un file senza si legge lo stesso).
- **Nome: PSYNTH-60** (17/12/2026, utente). Le scritte dell'emulatore e del **display** (titoli, parametri,
  valori, curve, banchi, nomi dei 64 suoni) sono in **inglese**; il codice e i documenti restano in italiano. Pad della MPK in modo CC = **CC 16-23** (canale 10)
  = pulsanti 1-8. Niente help sul pannello; display nell'emulatore a
  pixel veri (1:1), nome nel riquadro degli encoder, pannello compatto.
- **Suoni di fabbrica = i 56 del Juno-60 letti dal "Juno-60 Patch Book"** (17/12/2026, utente; cambia la
  decisione del 16/12 "niente suoni di fabbrica copiati"): banchi 1-7 (11-78) dal libro, banco 8 (81-88)
  suoni nostri. Lettura dei disegni e JSON corretto in `strumenti/libro_juno/`. **Cursori stile Juno letti
  0.0-10.0 sul display** (come la scala del Juno), dentro e in MIDI restano 0-127.
- **Pulsante menu a tre stanghette** nell'emulatore (in alto a destra): import/export JSON, reset di
  fabbrica, registrazione, finestra tecnica (le stesse cose di Ctrl+O/S/R, F11, F9).
- **ENV LINK** (17/12/2026, utente): interruttore con il **lucchetto** sul display, **acceso per default** (un
  solo ADSR per filtro e volume, come il Juno); spento = due inviluppi separati (plus). Nel JSON:
  `PSYNTH.env_link`. Accenderlo copia l'inviluppo del volume in quello del filtro.
- **Curve di risposta: riferimento = Hera** (github.com/jpcima/Hera, GPL-3.0-or-later, curve ricavate in
  parte da pendragon-andyh/junox; 17/12/2026, utente): solo da leggere, si prendono i NUMERI delle curve e si
  riscrive tutto da zero. Anche i suoi 56 preset (Presets/PresetNNN.xml) servono per controllare il libro.
- **Nuovo riferimento = ultramaster_kr106** al posto di Hera (github.com/kayrockscreenprinting/ultramaster_kr106,
  GPL-3.0; 17/12/2026, utente: "e' quello con cui confrontarsi, non piu' Hera"): ha il dump del nastro di un
  Juno-60 vero (56 suoni, byte della CPU) e curve tarate su misure. Solo da leggere, codice nostro.
  Confronto dei suoni di fabbrica in `strumenti/libro_juno/confronto_kr106.md`.
- **Riferimento principale = pendragon-andyh/Juno60** (github.com/pendragon-andyh/Juno60, licenza MIT;
  17/12/2026, utente) per suoni e curve: ~190 registrazioni di un **Juno-60 vero** con un cursore alla volta
  in posizione 0 / 2,5 / 5 / 7,5 / 10 (inviluppo, filtro, HPF, LFO, DCO, chorus). Le curve si tarano
  misurando quei WAV (i README hanno tabelle copiate male: valgono i WAV). **Il Patch Book resta giusto**
  (l'utente ne e' convinto): da' le posizioni dei cursori, cioe' la stessa scala delle registrazioni. Il
  nastro e il KR-106 restano un secondo confronto.
- **Mini sequencer** (18/12/2026, utente): **a passi + registrazione in tempo reale** (quantizzata o passo
  per passo), pattern di **1-32 passi da 1/16**, ogni passo **accordo fino a 4 note** con durata (legato) e
  velocity, gira ad anello mentre si cambiano suono e cursori. **BANK A/B come nel KP3**: banco A = gli 8
  pulsanti di sempre, banco B = **8 pattern** (pad = lancia il pattern a fine giro, ripremuto = stop; **tenuto
  1 s = registra**, deciso dall'utente perche' in banco B ENTER e' il pad 8); A/B dal banco dei pad della MPK (**banco B = CC 24-31**, canale 10) o col mouse. **Tempo
  interno** (BPM su encoder, tap tempo) **+ clock MIDI** dal PC quando arriva (start/stop). **8 pattern
  globali in un file a parte**, indipendenti dai 64 suoni (ognuno ricorda tempo e lunghezza). **Pagina SEQ** sul
  display con la griglia dei passi. Swing, trasposizione da tastiera e overdub: non ora.
  Fase 1 (motore, `firmware/strumento/sequencer.h`) e fase 2 (pannello: pagina SEQ, pulsante A/B anche
  col mouse, pad tenuto 1 s = registra; emulatore) fatte il 18/12/2026. Prossimo: prova dell'utente.
- **Sequencer MULTITRACCIA** (18/12/2026, utente; cambia il mini sequencer): gli 8 pad = **8 tracce** che
  suonano **insieme**, accese/spente una o tante alla volta (partono e si fermano **alla battuta dopo**); tempo,
  griglia da 1/16 e **lunghezza (1-32 passi) comuni**; **ogni traccia ricorda il suo strumento** (motore da rendere
  multitimbrico: suono e LFO per traccia, chorus su 3 bus I / II / I+II). Oltre 16 voci si rubano le note piu'
  vecchie. Tastiera e manopole = **traccia scelta** (ci si registra sopra mentre le altre suonano). Registrazione:
  REAL (sostituisce) / OVER (aggiunge giro dopo giro) / STEP; **click** attivabile e **1 battuta di attesa**.
  La registrazione **resta accesa** finche' non la si ferma e **dove non si suona restano le note gia' presenti**.
  **Volume per traccia** (pagina MIX). **8 song da 8 tracce** in un file a parte.
  **Ridotto a 6 tracce** (18/12/2026, utente): pad 1-6 = tracce, **pad 7-8 liberi per le pagine delle
  impostazioni generali** (cosa ci va: da decidere nella fase 3). Quindi **8 song da 6 tracce** (`song.psq`,
  "PSQ2"; il vecchio `pattern.psq` diventa la song 1). La registrazione e' una sola, **sovraincisione continua**
  sulla traccia scelta (REAL che non cancella = OVER), piu' STEP. Fase 2 (motore del sequencer, click,
  aggancio a psynth, pannello adattato) fatta il 18/12/2026.
  **Pad 7 = MIX** (E1-E6 volumi delle tracce, E7 song, E8 CLEAR con conferma), **pad 8 = SETUP** (metronomo,
  volume del click, clock AUTO / INT, modo REC; 19/12/2026, utente). **Prima di registrare sempre almeno una
  battuta intera di attesa col click** (anche a metronomo spento) e conto alla rovescia sul display: a fermo
  una battuta di click; mentre suona si finisce la battuta in corso e si conta quella dopo (utente, 19/12/2026).
  Fase 3 (pannello ed emulatore) fatta il 19/12/2026; prossimo: prova dell'utente.
  **REC = REPL / OVER / STEP, REPL per default** (19/12/2026, utente): REPLACE sostituisce le note del passo solo dove
  si suona (un accordo resta intero anche a cavallo del passo), dove non si suona restano; OVERDUB aggiunge.
  **Manopole senza pulsante (MPK, in modo relativo)**: su CLEAR e REST un giro forte orario (8 passi in 0,5 s) =
  premuto, antiorario = annulla. Manuale d'uso: `doc/manuale/PSYNTH-60_manuale.pdf` (da aggiornare con lo strumento).
  **Song fino a 64 passi (4 battute)**, lunghezza in **SETUP E6**; **QUANT 1/16 · 1/8 · 1/4** su SEQ E3 e
  SETUP E5, uno solo per lo strumento (vale per la registrazione e per STEP), salvato con le impostazioni
  (19/12/2026, utente).
- **Risonanza** (18/12/2026): saturazione nell'anello come l'OTA del Juno (ingresso compreso), piace all'utente;
  i LEVEL dei banchi 1-7 restano quelli del Patch Book (anche se i suoni con RES escono piu' forti), ritoccati
  solo i suoni nostri del banco 8.

## Stato
- [x] Fase 0 – decisioni dell'utente (16/12/2026). Nome deciso il 17/12/2026: PSYNTH-60.
- [x] Fase 1 – motore stile Juno sul PC, uscita WAV: voce completa e prime prove musicali (16/12/2026).
- [ ] Fase 1b – emulatore: monitor MIDI, 16 voci, emulatore suonabile, pannello, chorus e suoni salvati.
  E (17/12/2026): 64 suoni in 8 banchi, memorie con nome salvate in `memorie.psy`, livelli equilibrati,
  pannello a 8 pulsanti con macchina a stati. Prossimo: ascolto e correzioni dell'utente.
  Fatto: monitor MIDI, 16 voci, pannello, passo A (audio WASAPI con contatore dei buchi provato con un
  guasto apposta, `--prova-audio` / `--prova-audio-lenta`). Display a colori con le curve (D1), voce nuova (C: forme, 2 ADSR, velocity, glide, LFO a 4 forme,
  unisono, chorus stereo, 7 pagine). Prossimo: ascolto dell'utente, poi E (suoni e 64 memorie).
