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

### Fase 1b - giudizio dell'utente e nuovo piano
- Utente: l'emulatore "suona da cani, non fa un suono continuo"; lo strumento deve essere NOSTRO (logiche
  del Juno, non un clone); ADSR disegnato sul display, forma d'onda su un solo encoder, piu' oscillatori.
- Piano concordato: A audio WASAPI -> C+D voce nuova + display con grafica -> E suoni e 64 memorie ->
  F lettore di file MIDI. B (misure sul Pico vero) rimandata. Forme d'onda: SEGA, QUADRA, IMPULSO (PWM),
  TRIANGOLO, SENO.

### Passo A - audio WASAPI (fatto)
- Causa del suono spezzato: waveOut 4 x 256. `--prova-audio` (20 s, volume 0, accordi di 8 note che
  cambiano) dava in certi avvii META' dei buffer attesi (588 in 6 s invece di ~1125) e il vecchio contatore
  dei "blocchi mancati" segnava 0: non vedeva niente.
- `emulatore/audio_pc.cpp`: WASAPI condiviso a eventi (AUTOCONVERTPCM, thread "Pro Audio"), buffer 1056
  campioni (22 ms), periodo 480 (10 ms); waveOut 8 x 256 resta come riserva se WASAPI manca.
- Contatore dei buchi: il primo (coda vuota al risveglio) era CIECO anche lui. Con `--prova-audio-lenta`
  (guasto apposta: ogni 50 riempimenti un calcolo di 40 ms) mancavano 14 000 campioni su 241 000 e i buchi
  erano 0: Windows non svuota la coda, ferma l'orologio del dispositivo. Ora un buco = l'orologio audio
  resta indietro di piu' di 5 ms rispetto al tempo vero tra due eventi (ignorati i primi ~100 ms, dove
  segnava sempre 1 buco falso all'avvio).
- Misure: normale 3 prove x 20 s, campioni dati = suonati = attesi (+-0,1%), 0 buchi, carico 2-6%;
  lenta 27-28 buchi. Il contatore si vede nella finestra tecnica (F9).

### Suoni di fabbrica in piu' (richiesta dell'utente prima di C: "riesco solo a fare bup bup")
- `suoni.h`: 8 suoni. PLUCK, ARCHI, CLAVI al loro posto (stessi nomi dei WAV), nuovi PAD, OTTONI, ORGANO
  (volume acceso finche' il tasto e' giu'), BASSO, SOLISTA. All'accensione ARCHI (`SUONO_INIZIALE`).
  ARCHI con attacco e rilascio piu' lunghi (attacco 55 -> 75, rilascio 78 -> 85).
- Emulatore: Pag su / Pag giu' = suono dopo / prima, tastierino 1-8, cambio di programma dalla MPK
  (PROG CHANGE + pad). F2-F4 tolti.
- WAV: `strumenti/wav/bach_1..8_*.wav`. ORGANO picco 2,33 (taglia oltre 1,28 col volume 100): livello
  85 -> 42, picco 1,15.
- Prove: `sed -i` nella cartella unica `build/mut` falliva a caso ("Device or resource busy", Windows tiene
  aperto il file appena creato): ora una cartella per mutazione. Tutte le prove e mutazioni a posto.

### Display a colori (decisione dell'utente) e passo D1: pannello a colori con le curve
- Utente: display TFT a colori da 2,8" al posto dell'OLED. Scelte: **ILI9341 SPI 320x240**, **senza touch**
  (solo gli 8 encoder), immagine a **8 bit con tavolozza** (75 KB invece dei 150 di RGB565 pieno).
  Per il passo C: **1 DCO + sub + rumore** come il Juno (niente secondo oscillatore per ora).
- `display.h` riscritto: 320x240, un byte per pixel = indice nella TAVOLOZZA (18 colori RGB565, chiaro e
  scuro per pagina: arancio oscillatore, azzurro filtri, verde inviluppo), rettangoli tagliati ai bordi,
  linee (Bresenham), testo 5x7 in scala 1 o 2, `display_riga_rgb565` (la conversione che fara' il Pico
  mentre manda le strisce con la DMA; l'emulatore usa la stessa). Ordine dei byte sull'SPI e orientamento:
  da verificare sul datasheet dell'ILI9341 nella fase hardware.
- `grafica.cpp` (solo interi): curva ADSR (tempo in scala logaritmica come le manopole: la larghezza di un
  tratto cresce in linea retta col valore; forme da `grafica_tabelle.h`, generato da
  `strumenti/genera_grafica.py`); risposta dei filtri in dB (modello analogico del passa-basso a 4 poli con
  risonanza + passa-alto, con log2 a interi e 2^x dalla tabella fase_ottava), griglia 100 Hz/1k/10k, segno
  del taglio; forma d'onda (due giri della miscela, il sub cambia a ogni giro).
- Pannello: titolo con numero e colore della pagina e nome del suono, riquadro della curva, 2 x 4 caselle
  80 x 52 (nome, valore grande, barra); la casella toccata si colora per 2 s.
- Emulatore: display ingrandito 2 volte, encoder spostati a destra con ogni riga all'altezza della sua riga
  di caselle; `--foto-pagina N file.bmp`.
- `prova_pannello.sh`: log2 entro 3/65536, 2^x entro 1/4096, filtro contro la formula in double (62 669
  punti, errore massimo 0,098 dB; 0,5 dB sopra +6 dB dove il picco e' ripido), inviluppo entro 30/32768,
  forme d'onda, linee (un pixel per colonna, entro mezzo pixel dalla retta), testo in scala 2, RGB565
  scritto a mano, ogni pagina uguale alla sua curva disegnata da sola. 39 mutazioni su 39 (timeout per i
  mutanti che non finiscono). Lezione: 2^x calcolato in Q12 e poi spostato a sinistra perdeva fino a 2
  unita' (l'errore si moltiplica): ora in Q24 con arrotondamento alla fine.

### Pagina SUONI e pad della MPK (richiesta dell'utente)
- Monitor MIDI: i pad della MPK mk3 in modo CC mandano sul **canale 10 i CC 20, 21, 22, 23** (pad 1-4;
  valore alla pressione, 0 al rilascio); in modo PROG CHANGE mandano PROGRAMMA 4, 5, 6 ai pad 5-7 (canale 10).
  Attenzione: i CC 20-31 sono anche quelli dei nostri parametri (lo strumento ignora il canale).
- Pannello a 4 pagine: **1 SUONI** (elenco degli 8 suoni in 2 colonne, quello in uso viola; ogni encoder
  scorre l'elenco e carica subito il suono), 2 OSCILLATORE, 3 FILTRI, 4 INVILUPPO. All'accensione: SUONI.
  `pannello_vai_pagina` per il salto diretto.
- Emulatore: canale 10 CC 20-27 = pad -> pagina (pad 1-4 = pagine 1-4, al rilascio niente), e questi
  messaggi NON vanno allo strumento. Pad in PROG CHANGE = scelta diretta del suono (gia' prima).
  Pad 5-8 in modo CC supposti CC 24-27 (non visti nel monitor: da confermare), per ora ignorati.
- Prove: pagine, salto diretto, elenco dei suoni (anche la disposizione in colonne: una mutazione sfuggiva
  perche' con 8 suoni l'ottavo sta nello stesso punto in righe e in colonne). 42 mutazioni su 42.

### Manopole della MPK in modo relativo (richiesta dell'utente)
- Problema: in modo assoluto una manopola arrivata a 0 o 127 non manda piu' niente e il parametro resta
  bloccato a meta'. Decisione dell'utente: impostare le manopole della MPK mini mk3 in modo **relativo**
  (Program Editor di Akai), cosi' si comportano come gli encoder veri: niente blocchi e niente salti.
- `emulatore/manopole.h`: il modo si riconosce da solo per ogni manopola (assoluto; relativo in complemento a
  due 1/127; relativo con spostamento di 64, riconosciuto alla prima ripetizione perche' l'assoluto non
  ripete mai lo stesso valore). Fonte non ufficiale (forum): la mk3 in relativo manda 1 e 127. Codifica e
  verso da confermare con il monitor; se il verso e' al contrario: `MANOPOLE_VERSO = -1`. Finestra tecnica:
  valore e modo di ogni manopola (A / R / R64).
- **Confermato con il monitor** (manopole impostate in relativo dall'utente): K1 manda CC 70 = 1 a ogni scatto
  verso destra e 127 verso sinistra (complemento a due, verso giusto: MANOPOLE_VERSO = +1).
- `strumenti/prova_manopole.sh` (in prova_tutto): 8 mutazioni su 8 (due sfuggivano: mancavano i confini
  15/16 e 112/113).

### Passo C - voce nuova
- Spiegato all'utente: sul Juno-60 l'oscillatore ha due PULSANTI indipendenti (impulso, dente di sega, anche
  insieme) + i livelli di sub e rumore; niente triangolo ne' seno. Ora un solo selettore FORMA: SEGA, QUADRA,
  IMPULSO (PWM), TRIANGOLO, SENO, SEGA+IMPULSO (gli archi del Juno) e NO (oscillatore spento: restano sub e
  rumore, per i suoni di solo rumore; aggiunto da me, da confermare).
- Motore: triangolo (ingenuo: aliasing 57,7 dB a Do5) e seno (tabella 1024 punti, scarto 4,7e-6);
  LFO con 4 forme (triangolo, quadra, sega, casuale = campiona e tieni); voce con DUE ADSR (filtro, volume),
  PWM da LFO o dall'inviluppo del filtro, velocity -> taglio (+-4 ottave) e -> volume, ottava 16'/8'/4',
  glide (10 ms - 4 s, dall'ultima nota suonata); `chorus.h`: linea di ritardo letta in due punti in senso
  opposto (I 0,5 Hz +-1,6 ms, II 0,8 Hz +-2 ms, I+II 8 Hz +-0,25 ms, centro 3,2 ms; valori nostri), uscita
  stereo; strumento: unisono 1/2/4/8 voci per nota con desintonia fino a +-50 centesimi (anche dal vivo) e
  volume 1/radice(n).
- Pannello a 7 pagine: SUONI, OSCILLATORE, FILTRI, INV. FILTRO, INV. VOLUME, LFO, MODO (unisono, desintonia,
  chorus, volume). 33 parametri, ognuno con pagina e casella in `parametri.h`. Curve nuove: LFO con il
  ritardo, unisono (una riga per voce) e chorus (le due letture). Pad MPK 1-7 = pagine.
- Suoni di fabbrica rifatti con i parametri nuovi (stessi nomi): ARCHI con chorus II, PAD con 2 voci per nota
  e chorus I, ORGANO con chorus I+II, SOLISTA con 2 voci, CLAVI/PLUCK/OTTONI/BASSO con velocity.
- Lezioni: (1) il glide troncato perdeva fino a 47/256 di semitono in salita e si fermava sotto la nota:
  ora arrotondato, con scatto finale quando il passo diventa 0 (trovato dalla prova del tempo); (2) la prova
  del chorus misura dove ricompare un impulso (baricentro) a sinistra e a destra: non ricopia il codice;
  (3) una mutazione della pagina INV. FILTRO sfuggiva perche' i suoni scelti avevano lo stesso attacco nei
  due inviluppi.
- Prove: oscillatore 13 mutazioni, voce 27, strumento 33, pannello 48: tutte trovate.
- WAV (musica vera): `strumenti/wav/bach_1..8_*.wav`, ora STEREO e suonati dallo strumento vero (16 voci,
  unisono, chorus). Volume da equilibrare nella fase E: PLUCK piano (picco 8 747), ORGANO satura a volume 100
  (fatto a 90). Tecnico: `09_triangolo_seno.wav`.

### Fase E - 64 memorie in 8 banchi, pannello a 8 pulsanti (17/12/2026)
Richiesta dell'utente (con un'immagine di riferimento): "non facciamo un Juno-60 ma qualcosa di compatibile e
migliore": suoni in 8 banchi da 8; pannello con 8 pulsanti e 8 encoder; display come prima con le curve ma
con banco, suono e nome ben visibili; pulsanti in una macchina a stati, l'ultimo = ENTER; strisce nei colori
PetraBit (rosso, bianco, blu, rosso). "Test essenziali".
- `suoni.h`: 64 suoni nostri in una tabella (una riga = i 33 valori nell'ordine di PARAMETRI, controllata
  da uno static_assert). Banchi: 1 ARCHI E PAD, 2 OTTONI E FIATI, 3 TASTIERE, 4 BASSI, 5 SOLISTI,
  6 PIZZICATI, 7 EFFETTI, 8 VARI (88 = INIZIALE; poi tradotti in inglese, vedi sotto; il suono "vuoto" da cui partire). I vecchi 8 suoni sono
  dentro (11 ARCHI 1, 14 PAD CALDO, 21 OTTONI 1, 32 CLAVI, 34 ORGANO, 41 BASSO 1, 51 SOLISTA 1, 61 PLUCK).
- `memorie.h`: 64 memorie con nome (10 caratteri) nel firmware, lette dal core 0 al cambio di programma e
  scritte dal core 1 quando si salva (prima del cambio di programma in coda). Blocco di byte per file/flash
  che non dipende dalla disposizione di Suono: "PSM1", numero di parametri, nome + un byte per parametro;
  un blocco di un firmware vecchio (meno parametri) si legge lo stesso, i valori oltre il massimo si fermano.
- Pannello a stati (`pannello.h`): 1 PLAY (numero grande, nome, banco, gli 8 suoni del banco; E1 banco,
  E2 suono 11-88 di fila, E3-E7 taglio/risonanza/attacco/rilascio/chorus, E8 volume), 2-7 le pagine di prima,
  8 ENTER -> SALVA (E1-E2 destinazione, E3 posizione, E4 lettera; ENTER conferma, PLAY o una pagina annulla).
  Pulsante di un encoder = il parametro torna al valore salvato. Pallino rosso nel titolo (e MODIFICATO in
  PLAY) se il suono e' diverso dalla sua memoria; SALVATO in verde per 2 s.
- Livelli: `strumenti/misura_suoni.cpp` misura ogni suono (accordo di 4 note, RMS piu' alto su 100 ms) e
  trova il livello per -14 dB con il picco sotto -1 dB; `applica_livelli.py` lo scrive nella tabella.
  Quasi tutti a -14 dB; restano piu' piani i percussivi limitati dal picco (PLUCK -19,5, STAB -19,
  RULLANTE -22, ONDE -19 dB). Prima ho aperto un po' il filtro dei suoni troppo cupi (PLUCK, PIZZICATO, STAB,
  VENTO, ONDE, NEBBIA, BASSO ACID e GOMMA). Lezione: la media su 2 s puniva i suoni che si spengono.
- Emulatore: pannello nuovo (strisce PetraBit, PSYNTH, display a sinistra, encoder a destra con il nome della
  casella sotto ognuno, 8 pulsanti con LED del colore della pagina), pulsanti = clic, F1-F8, pad della MPK in
  modo CC; registrazione spostata su F11; memorie in `memorie.psy` (lette all'avvio, scritte a ogni
  salvataggio); Pag su/giu' = 64 suoni, tastierino 1-8 = suono nel banco.
- Prove (`prova_pannello`): memorie (valori di fabbrica entro i limiti, nomi, andata e ritorno del blocco,
  blocco guasto/corto/vecchio), coerenza pannello-strumento con 20 000 azioni anche con salvataggi, macchina a
  stati, PLAY, SALVA (ruota delle lettere, nome vuoto -> SENZA NOME, annulla), curve delle pagine.
  Mutazioni del pannello: 66 su 66 (tolte le 12 della vecchia pagina SUONI, 23 nuove su memorie, PLAY e SALVA). Lezione: una
  mutazione che non compila ferma lo script (set -e) e quelle dopo non girano: guardare sempre la fine.
- WAV (musica vera): `strumenti/wav/bach_e_NN_nome.wav` con 11 ARCHI 1, 15 PAD VETRO, 23 FANFARA,
  31 PIANO EL, 33 CLAVICEMB, 36 ORG CHIESA, 62 ARPA, 81 POLISINTE (volume 100, nessuna saturazione).
  `suona_brano brano prefisso 11 31 ...` per scegliere i suoni.

### Correzioni dell'utente al pannello dell'emulatore (17/12/2026)
- Pad della MPK in modo CC: CC 16-23 (canale 10) = pulsanti 1-8 (prima supposti 20-27).
- Strisce PetraBit piu' sottili (4 px), nome PSYNTH-60 (logo e titoli delle finestre).
- Tutte le scritte dell'emulatore in inglese (pannello, pulsanti, LED, finestra tecnica, messaggi dell'audio).
- Tolto l'help dal pannello (restano i LED); i tasti del PC sono nella riga sopra la tastiera.
- Display in inglese: pagine PLAY, OSCILLATOR, FILTERS, FILTER ENV, AMP ENV, LFO, MODE, SAVE; parametri
  (WAVE, WIDTH, CUTOF, RESO, ENV, KEYTR, ATT/DEC/SUS/REL, RATE, DELAY, UNISN, DETUN...), valori (SAW, SQUAR,
  PULSE, TRI, SINE, S+PUL, OFF; MAN/LFO/ENV; ADSR/GATE; RAND), scritte delle curve, BANK/PATCH/EDITED/SAVED,
  banchi (STRINGS/PADS, BRASS/WINDS, KEYS, BASS, LEADS, PLUCKED, EFFECTS, MISC) e i 64 nomi dei suoni
  (11 STRINGS 1 ... 88 INIT). I nomi lunghi dei parametri (finestra tecnica, documenti) restano in italiano.
- Emulatore compatto (1000 x 655): display a pixel veri 1:1 (prima ingrandito 2 volte), PSYNTH-60 e i LED nel
  riquadro degli encoder, strisce a tutta larghezza in alto.
- Attenzione: `emulatore/memorie.psy` (scritto dall'utente salvando un suono) contiene tutte le 64 memorie con
  i nomi italiani di prima; finche' c'e' vince sui suoni di fabbrica.
- WAV rifatti con i nomi nuovi: `strumenti/wav/bach_e_11_strings_1.wav` ... `bach_e_81_polysynth.wav` (stesso suono).

### Banchi JSON (formato Juno-60) e reset di fabbrica (17/12/2026, richiesta dell'utente)
- Cancellato `emulatore/memorie.psy` (su richiesta). Ctrl+R nell'emulatore = tutte le memorie ai suoni di
  fabbrica (chiede conferma), poi file riscritto e suono in uso ricaricato.
- `emulatore/banchi_json.cpp` (lato PC, lettore JSON scritto da zero): Ctrl+O importa, Ctrl+S esporta le 64
  memorie. Formato del file dell'utente `resource/juno60_all_presets_0_127.json` (59 suoni, id 11-83, valori
  0-127): DCO (range, lfo_mod = vibrato, pwm = larghezza, pwm_mode, pulse/saw -> forma, sub, noise), LFO
  (rate, delay), HPF 0-3, VCF (freq, res, env, polarity, lfo, kybd), VCA (ENV/GATE, level), ENV (un solo
  inviluppo -> volume e filtro), CHORUS. In piu' la sezione "PSYNTH" (wave, lfo_wave, filter_env,
  velocity_filter, velocity_amp, glide, unison, detune): un banco Juno puro si legge lo stesso. Tutto o
  niente (un file guasto non tocca le memorie); valori fuori scala fermati ai bordi; nomi in 10 caratteri
  ("Axel F Lead (Harold Faltermeyer)" -> AXEL F LEA, "Effect Sound 1" -> EFFECT S 1).
- `suona_brano ... --json file 11 14 ...` suona il brano con i suoni di un banco JSON. Prima osservazione:
  con il file dell'utente ORGAN 1 satura (fatto a volume 50) e PIANO 1 / HARPSICH 1 escono a -13/-14 dB di
  picco: il "level" e forse altre scale del file non sono le nostre (da capire confrontando a orecchio).
  WAV: `strumenti/wav/juno_11_strings_1.wav`, `juno_14_organ_1`, `juno_21_piano_1`, `juno_25_harpsich_1`.
- `prova_json.sh` (in prova_tutto): corrispondenze, limiti, nomi, sezione PSYNTH, file guasti, andata e ritorno
  di 64 suoni a caso, e la sola parte Juno (senza PSYNTH) basta per i suoni che un Juno sa fare: 12 mutazioni
  su 12 (una sfuggiva finche' non c'era quest'ultima prova: la sezione PSYNTH copriva l'errore).

## 17/12/2026 - Confronto con il "Juno-60 Patch Book" (PDF dell'utente), banco 1
- `strumenti/libro_juno/leggi_libro.py`: estrae le pagine JPEG dal PDF (senza programmi esterni) e legge i
  disegni: 18 cursori (cappuccio sulla scala di 11 tacche), selettori (altezza del pallino nel pannello),
  LED di forme d'onda e chorus. Nomi dei pannelli in `nomi_libro.json` (letti a occhio). Uscita nello
  stesso formato JSON "Juno-60 0-127" (+ `BOOK_RAW_0_10` con le letture grezze): si importa con Ctrl+O.
  Controllata a occhio su 11 STRINGS 1, sui selettori PWM di STRINGS 1/ORGAN 2/BRASS/PHASE BRASS e sul
  trigger di STRINGS 3.
- Il terzo pulsante del DCO e' l'interruttore del SUB: spento -> il cursore SUB OSC non conta (sub = 0).
  Il range del DCO non e' disegnato nel libro: si assume 8'.
- `confronta.py` -> `confronto_banco1.md`: il JSON dell'utente coincide col libro solo in 100 casi su 192
  (entro una tacca). Differenze sistematiche: KYBD sempre 64-89 (libro 10/10), VCA LEVEL 85-95 (libro 3-7),
  HPF 1-2 (libro 0), LFO DELAY e RES quasi sempre diversi. Il JSON sembra ricostruito, il libro (dal
  manuale Roland) e' la fonte piu' affidabile.
- WAV con i suoni del libro: `wav/libro_11_strings_1`, `12_strings_2`, `14_organ_1`, `17_brass`,
  `18_phase_bras`. BRASS esce molto piano (picco 5622: filtro a 0 aperto solo dall'inviluppo) e STRINGS 2
  piano (risonanza 6): primi indizi per avvicinare filtro e inviluppo al Juno.
- Letti tutti i 56 suoni di fabbrica (pagine 3-16: il Juno-60 ha 7 banchi da 8, 11-78; dalla pagina 17
  il libro mostra esempi del Juno-6). Selettori in gruppi netti, nessuna lettura ambigua; pagina 11
  controllata a occhio. `correggi_json.py` -> `libro_juno/juno60_corretto_dal_libro.json` (59 suoni):
  valori del libro, range del DCO dal banco dell'utente cercato per NOME (nel banco i nomi dei banchi 5-7
  sono in ordine diverso), 81-83 (non nel libro) tenuti; il 78 "Special Effect / Laser" del banco non
  esiste (nel libro 78 = Synthesizer Drum). `resource/` non e' stato toccato.
  WAV: `wav/libro_21_piano_1`, `31_bass_1`, `42_trumpet` (piano: picco 6966), `58_pwm_chorus`.
- Decisioni dell'utente: (1) i suoni del libro diventano quelli di fabbrica: `libro_juno/fabbrica_libro.json`
  (56 suoni, nomi accorciati a 10 caratteri) -> `strumenti/json_a_suoni.cpp` (stesso import dell'emulatore)
  -> righe di `suoni.h`; banco 8 = i nostri 8 di prima; nomi dei banchi STRINGS/ORG, KEYBOARDS,
  BASS/PLUCKED, ORCHESTRA, SYNTH/REEDS, SPACE/FX, PERCUSSION, PSYNTH. (2) Scala 0.0-10.0 sul display per i
  20 cursori stile Juno (VAL_SCALA10, `scala10_testo`); GLIDE, VEL, DETUN e HPF (0-3) restano numeri.
  (3) Pulsante menu a tre stanghette nell'emulatore (import/export, reset, REC, finestra tecnica).
- Prove: prova_pannello resa indipendente dai nomi di fabbrica (+ scala 0-10: 3 mutazioni su 3 trovate),
  prova_json e prova_strumento TUTTO BENE. `memorie.psy` dell'emulatore ha ancora i suoni vecchi: menu ->
  Factory reset.
- WAV: `wav/fabbrica_11_strings_1`, `18_phasebrass`, `22_piano_2`, `37_xylophone`, `45_flute`,
  `58_pwm_chorus`. Livelli molto diversi (FLUTE picco 4330, PIANO 2 e PWM CHORUS al limite): il nostro
  motore non risponde ai cursori come il Juno (VCA LEVEL, inviluppo del filtro, risonanza). E' il prossimo
  lavoro: avvicinare le scale del motore a quelle del Juno, suono per suono.

## 17/12/2026 - PIANO 1 come il Juno, fase 1: scale dei cursori
L'utente ha fatto il reset di fabbrica: i valori dei suoni ora sono quelli del libro, senza ambiguita'.
PIANO 1 dal libro (controllato a occhio): impulso, PWM 6 MAN, FREQ 1.0, ENV 7.0, KYBD 4.0, VCA ENV 7.0,
A 0 D 8.6 S 1.5 R 3.6, DCO LFO 3.6 con DELAY 1.5 e RATE 6, chorus spento. Da noi suonava come un tonfo
scuro e stonato: tre scale non erano quelle di un cursore del Juno.
- Inviluppo -> taglio: era quadratico fino a 96 semitoni (ENV 7 = 47 semitoni: il filtro si apriva fino a
  ~280 Hz). Ora LINEARE, 10 = tutta la corsa di FREQ (136 semitoni): BRASS (FREQ 0, ENV 8.6) si apre fino a
  qualche kHz, come deve.
- Vibrato (DCO LFO): era quadratico fino a 12 semitoni (3.6 = +-1,6 semitoni). Ora tabella `vibrato_prof`,
  esponenziale: 1.5 ~ 12 cent, 2.2 ~ 22, 3.6 ~ 52, 10 = un'ottava. STIMA: nel libro i vibrati "naturali"
  stanno fra 1.5 e 4.1.
- Ritardo dell'LFO: era esponenziale 5 ms - 3 s (1.5 = 12 ms: vibrato subito). Ora lineare 0-2,5 s
  (1.5 = 0,37 s). STIMA.
- Prove: prova_tabelle (vibrato e ritardo, 12 mutazioni su 12), prova_voce (nuova `prova_scale_juno`,
  3 mutazioni della voce su 3), strumento e pannello TUTTO BENE.
- WAV: `wav/fase1_21_piano_1` (prima: `libro_21_piano_1`), `fase1_17_brass` (picco da 5622 a 20894),
  `fase1_42_trumpet` (da 6966 a 21479).
- Mancano rispetto al Juno-60 (da fare a fasi): posizione 0 dell'HPF = rinforzo dei bassi; trigger MAN
  dell'LFO; ARPEGGIO (UP/DOWN/U&D, 1-3 ottave, RATE), HOLD, KEY TRANSPOSE; leva del bender con
  profondita' DCO/VCF e tasto LFO; curve di LFO -> VCF e di attacco/decadimento da verificare.

## 17/12/2026 - ENV LINK e confronto con Hera
- L'utente sentiva cambiare solo l'attacco muovendo l'ADSR di PIANO 1: erano due inviluppi separati e nella
  pagina FILTER ENV decay/release quasi non contano (filtro gia' chiuso, misurato). Fatto ENV LINK
  (`Suono::inviluppo_unico`, CC 88, pagina 3 casella 4, ultimo parametro della tabella: le memorie vecchie
  restano leggibili e lo trovano acceso): acceso = il motore usa l'inviluppo del volume anche per filtro e
  PWM; il pannello muove i due inviluppi insieme da tutte e due le pagine; accenderlo copia volume -> filtro.
  Lucchetto (chiuso/aperto) nella casella e in alto a destra nel grafico delle due pagine degli inviluppi.
  JSON: `PSYNTH.env_link`; se manca, acceso solo se i due inviluppi sono uguali. Fabbrica: acceso in 57
  suoni (i 56 del Juno e INIT), spento nei 7 nostri del banco 8 con due inviluppi diversi (suono uguale).
- Prove: pannello (`prova_link`), voce (link 0/1, valore di partenza), JSON (env_link, deduzione): TUTTO
  BENE; 7 mutazioni su 7 trovate (2 sfuggivano: valore di partenza e forma del lucchetto, prove rinforzate).
- Hera (jpcima, GPL-3.0-or-later): letti i sorgenti (non copiati). Curve: FREQ 7,8 Hz x 2^(x * 200/12 ottave)
  (+ 0,5 ottave per RES), ENV +-12 ottave lineare, LFO -> VCF +-3 ottave per l'inviluppo del volume, KYBD 1
  ottava/ottava, attacco {1, 30, 240, 650, 3250} ms, decadimento/rilascio {2, 96, 984, 4449, 19783} ms,
  LFO {0,3, 0,85, 3,39, 11,49, 22,22} Hz, ritardo {0, 64, 850, 1200, 2685} ms + entrata {1, 53, 188, 348,
  1150} ms, vibrato +-3 semitoni lineare, PWM 50%-5%, VCA 0,1-1,0 lineare in dB, HPF {140, 250, 520, 1220}
  Hz senza rinforzo dei bassi, chorus I 0,513 Hz / II 0,863 Hz / I+II 9,75 Hz. Sono curve stimate (fit),
  non misure. I preset 000-001 (STRINGS 1-2) coincidono con il libro letto da noi (salvo RES/decay di
  STRINGS 2: da ricontrollare sul disegno).

## 17/12/2026 - Fase 2: le curve dei cursori come Hera
Decisione dell'utente: curve di risposta di Hera (solo i numeri; codice nostro). Tolte le mie stime della fase 1.
- `genera_tabelle.py`: tabelle a 5 punti interpolati (come Hera) per attacco {1, 30, 240, 650, 3250} ms
  (verso 1,632, arriva a 1,0 nel tempo del cursore), decadimento/rilascio {2, 96, 984, 4449, 19783} ms
  (tau = T / ln 41), LFO {0,3 ... 22,22} Hz, attesa dell'LFO {0 ... 2,685} s + entrata {1 ... 1150} ms
  (`lfo_attesa`, `lfo_entrata` per blocco di 16), uscita dell'LFO in 0,1 s a tasti rilasciati
  (`LFO_USCITA_K`), LEVEL -20 ... 0 dB (`livello_guadagno`), `TAGLIO_ZERO` = 7,8 Hz. Via `lfo_ritardo`
  e `vibrato_prof`.
- `voce.h`: `taglio_base()` = 7,8 Hz + FREQ x 200 semitoni + RES x 6 semitoni (oltre FREQ ~7 il filtro e'
  tutto aperto); ENV +-12 ottave, LFO -> VCF +-3 ottave per l'inviluppo del volume (o la porta), vibrato
  +-3 semitoni, tutti lineari. `lfo.h` riscritto: attesa, entrata, pieno, uscita, fermo. Lo strumento
  fa uscire l'LFO quando non c'e' piu' nessun tasto (ne' pedale).
- Grafica: forme dell'ADSR (genera_grafica.py), taglio del grafico del filtro (stesso `taglio_base`, fermo
  nella tabella come il filtro vero), ritardo dell'LFO disegnato come attesa + entrata.
- Banco 8 (suoni nostri): `strumenti/converti_banco8.py` ha cercato per ogni cursore il valore nuovo con lo
  stesso tempo / frequenza / profondita' delle curve con cui erano stati tarati (una volta sola). I 56 del
  Juno restano i valori del libro. Per averli nell'emulatore: menu -> Factory reset.
- Prove: tabelle (formule di Hera, 12 mutazioni su 12), voce (scale, LEVEL, LFO con attesa/entrata/uscita),
  strumento (uscita dell'LFO con tasti e pedale), pannello (forme e filtro del display): TUTTO BENE;
  9 mutazioni del codice nuovo su 9 (3 sfuggivano: prove rinforzate).
- WAV: `wav/fase2_21_piano_1`, `fase2_11_strings_1`, `fase2_17_brass`, `fase2_42_trumpet`,
  `fase2_81_polysynth`, `fase2_84_bells`: livelli molto piu' uniformi (picchi 16-31 mila).
- Da fare (fasi dopo): HPF (Hera: 140/250/520/1220 Hz, nessun rinforzo dei bassi), chorus (I 0,513 Hz,
  II 0,863 Hz, I+II 9,75 Hz, ritardi 1,5-5,4 ms), livelli di miscela (sega 0,2, impulso 0,2, sub 0,195,
  rumore 0,21), saturazione d'uscita, preset di Hera da confrontare con il libro (STRINGS 2: RES e decay).

### Prossimi passi (promemoria per la prossima sessione: `doc/promemoria.md`)
1. Ascolto dell'utente (emulatore con la MPK e WAV) e correzioni "piano piano" di pannello e suoni.
2. D2: tempi veri (ms/s) nelle caselle. F: lettore di file MIDI.
3. Ottimizzare le divisioni a 64 bit per blocco (prova a campioni identici): con 2 inviluppi, unisono e
   chorus il bilancio sul Pico va rifatto. B: misure sul Pico (dopo), compreso il tempo per mandare
   un'immagine all'ILI9341 (320x240x16 bit = 1,2 Mbit: ~25 ms a 50 MHz). Sul Pico le memorie andranno
   nella flash (stesso blocco di byte).

### Hardware a disposizione
- 2 Pico 2 (uno sul prototipo dell'AV-BOARD), LM358, materiale del prototipo audio dell'AV-BOARD.

## 17/12/2026 – Riferimento KR-106: suoni dal nastro e curve del Juno-60
- L'utente ha scelto come riferimento ultramaster_kr106 al posto di Hera. Confronto dei suoni di fabbrica in
  `strumenti/libro_juno/confronto_kr106.md`: il libro coincide con il manuale (a parte un errore di lettura
  sulle tacche 2 e 3), ma il KR-106 usa il **dump del nastro** di un Juno-60 vero, che per i cursori dei tempi e
  dell'LFO e' su un'altra scala.
- Banchi 1-7 = nastro (`strumenti/libro_juno/nastro_a_json.py` -> `fabbrica_nastro.json` -> `json_a_suoni`);
  banco 8 convertito alle curve nuove (`strumenti/converti_banco8_kr106.py`).
- Curve del modo Juno-60 del KR-106 (genera_tabelle.py): attacco verso 1,2 con tau misurate, decadimento verso
  il sostegno, rilascio verso -0,1 fino a -100 dB (R conta anche con S = 0), curva del VCA (transistore), LFO dal
  circuito (0,14-21 Hz) con ritardo RC (tau 1,5 s) e triangolo arrotondato, niente uscita dell'LFO; taglio
  28 Hz e^(7,262 s), ENV 10 ottave (11,2 invertito), LFO->VCF 36 s^1,2 semitoni, vibrato e sub misurati,
  rumore del Juno-60, HPF piatto/122/269/571 Hz. Le regole di Hera sull'inviluppo (provate prima) sono tolte.
- Prove aggiornate (tabelle 16/16 mutazioni, voce tutte le mutazioni). WAV: `strumenti/wav/kr106_*.wav`.
- Da fare: LFO TRIG MAN, chorus del KR-106, livelli del mixer, controllo all'ascolto.
- Cursori dei tempi e dell'LFO del nastro riportati in posizione (esponenti ricavati da nastro/manuale):
  Strings 1 con A 4.0, R 4.5 come nel libro. WAV `strumenti/wav/kr106pos_11_strings_1.wav`.
- Guardato `resource/juno60tapespec.pdf` (formato del nastro, Guy Taylor): conferma i campi; il suo
  abbinamento dell'HPF torna con il libro solo in 14 suoni su 56 (quello del KR-106 in 53): si tiene il KR-106.
- **Nuovo riferimento (utente): pendragon-andyh/Juno60**, registrazioni di un Juno-60 vero (MIT). Primo
  controllo: le curve di attacco per posizione tornano (0,001/0,03/0,24/0,65/3,25 s misurati contro
  0,001/0,029/0,22/0,98/3,0). Il libro resta giusto per i suoni (posizioni = stessa scala delle registrazioni).
  Prossimo: strumento di misura sui WAV del Juno-60 + stesse prove suonate dal nostro motore, coppie di WAV.
- Registrazioni copiate in `resource/juno60_registrazioni/` (167 WAV, fuori da git, PROVENIENZA.txt).
- Banchi 1-7 di nuovo **dal libro** (`fabbrica_libro.json`; utente: il libro e' giusto). Il nastro coincide in
  media entro mezza tacca (differenze di HPF/chorus solo in 23, 72, 74). WAV `strumenti/wav/libro_11_strings_1.wav`.
  Prossimo: misurare le registrazioni e tarare le curve (decay, release, LFO, filtro, chorus).

## 18/12/2026 - Confronto con il Juno-60 vero: DCO, passi 1 e 2 (solo misure, motore non toccato)
- `strumenti/misura_juno/misura.py` (numpy del Python di KiCad): frequenza, livelli, duty, armoniche contro
  l'ideale, periodo medio, spettro del rumore. `suona_prove.cpp`: le 37 prove DCO del piano di prova
  (`TestPlan/Juno60_ToneTestPlan.xlsx`, impostazioni di base tradotte) suonate dal nostro motore.
  `confronta.sh` fa tutto: WAV e misure in `strumenti/wav/juno_prove/`.
- Note delle prove: La basso = A2, La alto = A6 (ottava al centro). Volume del Juno ignoto: si confrontano
  livelli relativi (riferimento = quadra sul La centrale). VCA=+5 del Juno arriva a 0 dBFS (forse tosato).
- Primi esiti (da decidere con l'utente): SEGA+IMPULSO da noi suona come una sega un'ottava sopra (impulso
  in fase opposta rispetto al Juno, che invece rinforza le armoniche dispari); cursore PWM a 2,5 = 45% sul
  Juno, 39% da noi; sub a 5 = -7,3 dB dal massimo sul Juno, -15,5 dB da noi, e sub a 10 +1,8 dB troppo
  forte; rumore del Juno filtrato (-3 dB a ~4,9 kHz), il nostro bianco; altezze, sega, quadra, rumore 5/10
  e LEVEL tornano.
- **Correzioni fatte** (utente: "fai tutti e 4 i punti"), numeri misurati sulle registrazioni:
  1. Impulso invertito (`oscillatore.h`, e il disegno in `grafica.cpp`): basso all'inizio del giro, scende
     insieme alla sega. Sega+impulso ora +3,4 dB sulla quadra (Juno +3,3), prima -4,8 (una sega un'ottava sopra).
  2. PWM: tabella `pwm_riduzione` dalle 5 tacche misurate con le armoniche (50 / 44,95 / 30,65 / 17,40 / 5,40 %),
     in linea retta; usata dalla voce e dal disegno.
  3. Sub: tacca 5 = 0,433, tacca 10 = 0,950 della quadra, parabola fra i punti (prima KR-106: 0,151 e 1,19).
  4. Rumore: due passa-basso a un polo a 6450 Hz (`RUMORE_K`), livello tacca 10 = 0,4064 efficace.
- Dopo: tutte le prove DCO entro 0,5 dB dal Juno (VCA -5: 0,9 dB; il +5 del Juno e' tosato); bande del rumore
  entro 0,8 dB fino a 8 kHz (-15,9 contro -13,8 a 16 kHz). Prove toccate: tabelle (18 mutazioni), oscillatore
  (17, con la prova nuova del rumore filtrato contro il modello in double), voce (prova nuova: larghezza
  dell'impulso nella voce e somma sega+impulso), pannello (disegno dell'onda): tutte trovate.
  Nel pannello restano 3 mutazioni non trovate in parametri.h / pannello.cpp (parti non toccate oggi).
- Sub notato ma NON cambiato: nel Juno il sub cambia a meta' del periodo della sega (col fronte dell'impulso),
  da noi al salto della sega. Lo spettro non cambia (armoniche separate), cambiano solo forma e picchi.
- WAV: `strumenti/wav/dco_12_strings_2`, `dco_13_strings_3`, `dco_14_organ_1`, `dco_31_bass_1`, `dco_65_funk`;
  coppie Juno/PSYNTH in `strumenti/wav/juno_prove/`. Confronto del DCO completo (utente: "sono completi e tornano").
- Livelli dei suoni: NON si ricalcolano (utente). I banchi 1-7 hanno il LEVEL del libro: con il DCO uguale al
  Juno l'equilibrio fra i suoni e' quello del Juno vero; misura_suoni/applica_livelli (fase E) non servono piu'
  per quei suoni. Banco 8 (nostro): eventuali ritocchi a orecchio. Da tenere d'occhio: picco di 13 STRINGS 3.

## 18/12/2026 - Confronto con il Juno-60 vero: inviluppo (stesso metodo del DCO)
- `strumenti/misura_juno/misura_inviluppo.py`: inviluppo (valore efficace su 2,5 ms, dB dal picco della nota),
  tempi di salita, livello prima dell'ultima discesa, tempi di discesa da -1 dB (non serve sapere quando e'
  stato lasciato il tasto), larghezza dell'impulso nel tempo (|H2/H1| = cos(pi d)). Componente continua tolta
  con una media mobile su 25 ms; l'inizio della nota si misura sul segnale grezzo (la media lo anticipava di
  ~12 ms). `suona_prove inviluppo`: le 22 prove di attacco/decadimento/rilascio e le 5 della PWM
  dall'inviluppo; `sh confronta.sh inviluppo`. WAV in `strumenti/wav/juno_prove/inviluppo/` (quelli del DCO
  spostati in `juno_prove/dco/`). Le 8 prove del filtro dall'inviluppo si fanno con il filtro.
- Esiti prima: attacco 7,5 lento del 50%; decadimento e rilascio fino a 2-2,5 volte piu' lenti; nel Juno
  decadimento con S = 0 e rilascio da S = 10 hanno gli STESSI tempi.
- Correzioni (utente: "fai decadimento/rilascio e attacco"; VCA lineare scelto dall'utente perche' con la
  curva del KR-106 le code non tornavano: errore 0,72 contro 0,32):
  - VCA lineare (`vca_guadagno` in voce.h, via la tabella `vca_curva`).
  - Decadimento e rilascio: una sola curva, costanti di tempo alle tacche 0/2,5/5/7,5/10 = 0,95 ms /
    27 ms / 0,282 / 1,097 / 4,943 s (interpolate in log), rilascio verso -0,01; decadimento con S = 0 verso
    -0,01 fermandosi a 0 (via ENV_SOSTEGNO_MIN).
  - Attacco: verso 1,76 (era 1,2), costanti 1,19 ms / 41,8 ms / 0,254 / 0,774 / 3,899 s.
  - Display: forma dell'attacco verso 1,76 (genera_grafica.py).
- Dopo: attacco entro il 3% a tutte le tacche; discese -6/-20/-40 dB entro il 5-10% (le prove D 7,5 e
  R 7,5 del Juno differiscono fra loro del 37%: cursori messi a mano); fine con R = 10 dopo ~25 s (Juno 24).
  Restano: sostegno 5 a -5,9 dB (Juno -7,2) e discesa da S = 5 un po' piu' veloce del Juno.
- Prove (solo le parti toccate): tabelle (18 mutazioni), voce (27, nuove: S = 0, fermata a 0, VCA, e la
  prova "decadimento con S 0 = rilascio"), pannello e strumento senza mutazioni: TUTTO BENE.
- WAV: `strumenti/wav/env_11_strings_1`, `env_21_piano_1`, `env_23_celesta`, `env_33_clavich_1`,
  `env_62_effect_1`. Da guardare con il filtro: CELESTA molto basso (picco 3840; taglio 13, RES 102, KYBD 121).

## 18/12/2026 - Sostegno come il Juno e suoni di fabbrica corretti con manuale e nastro
- Sostegno (scelta A dell'utente, il VCA resta lineare): livello (S / 10)^1,2, tabella `env_sostegno` in
  genera_tabelle.py; S = 5 -> -7,2 dB come il Juno, S = 0 e S = 10 invariati. Verificato prima sui dati:
  il VCA lineare e' il migliore sui tempi (anche contro una curva a potenza e il KR-106), sbagliava solo
  il sostegno. Disegno ADSR, prove di tabelle (20 mutazioni) e voce aggiornati.
- STRINGS 2 (12) suonava "da tromba" e con una coda lunghissima: il **libro stesso** lo disegna con FREQ 5,
  RES 6, D 4, R 8,6, mentre manuale Roland e nastro di un Juno vero danno 7 / 0 / 0 / 4,5 (il disegno di
  STRINGS 1 sopra ha proprio questi valori). Utente: "correggi tutto". `libro_juno/correggi_dal_manuale.py`:
  cursori a piu' di 0,6 tacche dal manuale -> manuale; interruttori e chorus diversi -> decide il nastro.
  71 cursori e 2 interruttori in 40 suoni (molti erano tacche 2 e 3 lette 2,6 e 3,6; CELESTA FREQ 1 -> 3,5;
  CLAVICH PWM 5 -> 8; OBOE livello 7 -> 10). Elenco in `libro_juno/correzioni_manuale.md`; suoni.h
  riscritto con json_a_suoni (controllato: cambiano solo le 103 celle corrette). Niente prove (utente:
  "sono solo parametri").
- WAV: `strumenti/wav/env_12_strings_2.wav`, `env_23_celesta.wav` (CELESTA ancora bassa, picco 4043: filtro).

## 18/12/2026 - Confronto con il Juno-60 vero: filtro, fase 1 (cursore FREQ e VCF ENV)
- `strumenti/misura_juno/misura_filtro.py`: armoniche della prova divise per quelle della stessa nota a filtro
  aperto = risposta del filtro; adattamento a 4 poli con risonanza (taglio, k, guadagno) o passa-alto a un
  polo; `--tempo`: taglio a finestre di 40 ms (prove inviluppo -> filtro). `suona_prove filtro` (40 prove),
  `sh confronta.sh filtro`. WAV e misure in `strumenti/wav/juno_prove/filtro/`.
- Juno: FREQ 2,5 = 63 Hz, 5 = 1290 Hz, 7,5 = tutto aperto (noi 175 / 1060 / 6400 Hz); KYBD come il nostro (1:1,
  perno C4); HPF 252 / 554 / 1171 Hz (noi un'ottava sotto: fase 2); risonanza da rifare con il taglio giusto
  (fase 3). Le prove KYBD del Juno sono registrate con FREQ ~5, non 2,5 come dice il piano.
- Fase 1 (utente: "facciamo la A"): FREQ = 63,1 Hz * 2^(1,742 (tacca - 2,5)) (TAGLIO_ZERO, FREQ_CORSA);
  VCF ENV = tabella `inv_filtro_prof`, tarata sul sostegno (S = 5: +2,957 ottave con ENV 5, +6,551 con
  ENV 10, come il Juno); tabella del filtro fino a 23,7 kHz (nota 138) cosi' il filtro aperto e' davvero
  piatto. Invertito lasciato a 11,2 ottave lineari.
- Dopo: taglio statico 64,8 / 1308 Hz / aperto; sostegno con ENV: 496 Hz (Juno 483), 8,8 kHz (Juno 10 kHz).
  Resta: il nostro inviluppo a S = 5 vale 0,44 del picco, quello che arriva al filtro del Juno 0,66 (ENV
  positivo) - 0,8 (invertito): picco del taglio piu' alto del Juno e invertito troppo debole nel sostegno.
- Prove: tabelle (23 mutazioni), voce, pannello (le 3 mutazioni cieche di sempre). WAV: `strumenti/wav/
  filtro_11_strings_1`, `filtro_12_strings_2`, `filtro_17_brass`, `filtro_21_piano_1`, `filtro_23_celesta`
  (CELESTA ancora piu' bassa, picco 1615: FREQ 3,5 ora e' piu' scuro; da vedere con la risonanza).

## 18/12/2026 - Filtro, fase 2: passa-alto
- Juno misurato: 252 / 554 / 1171 Hz (un polo); noi 111 / 248 / 532 (impostati 122 / 269 / 571). Con lo stesso
  metodo il nostro legge ~9% sotto il valore impostato (la saturazione del filtro cambia di -0,4 dB il livello
  con il passa-alto acceso): impostati 276 / 600 / 1256 Hz, misurati 255 / 562 / 1188 (entro l'1,5%).
- Prove: tabelle (23 mutazioni), voce (mutazione del passa-alto aggiornata). WAV: `strumenti/wav/hpf_45...48`
  (FLUTE, CLARINET, OBOE, ENGL HORN).

## 18/12/2026 - Filtro, fase 3: risonanza
- Juno (FREQ 2,5, La 55 Hz): k ~0,55 a RES 2,5 e ~3 a 5 (modello a 4 poli con taglio fisso); da 7,5 oscilla da
  solo AGGANCIATO alla nota (fondamentale +6,7 / +8,3 dB, seconda armonica giu', terza su: oscillazione
  saturata). Noi prima: troppa a 2,5 (k 1,1), a 10 fischio separato a 64 Hz che batteva con la nota.
- Fatto: tabella `risonanza_k` (k 0 / 0,55 / 3,0 / 4,3 / 5,0 alle tacche, in linea retta), usata da voce e
  display (RISONANZA_MAX = risonanza_k[127]). Ora RES 0 / 2,5 / 5 come il Juno (-9,5 / -7,8 / 0,0 dB contro
  -9,5 / -8,0 / -0,3).
- Non fatto (da decidere): l'aggancio alla nota sopra 7. Provato su una copia: piu' "spinta" nella saturazione
  del filtro (x3) lo fa agganciare, ma comprime del ~40% anche il dente di sega a filtro aperto (cambia tutti i
  suoni e il DCO gia' tarato). k piu' alti (5-6) non aiutano. Possibile strada: saturare solo l'anello della
  risonanza.
- Prove: tabelle (25 mutazioni), voce (nuovo controllo del k nella voce: la mutazione "k lineare" era cieca),
  pannello. WAV: `strumenti/wav/ris_23_celesta` (picco 4656), `ris_14_organ_1`, `ris_52_wah_brass`,
  `ris_71_percuss_1`, `ris_73_whistle` (forte: volume portato a 90 dal programma, picco 32748).

## 18/12/2026 - Emulatore: marchio e niente aiuto
- Tolta la riga di aiuto sopra la tastiera (il nome della tastiera MIDI resta nella finestra tecnica, F9).
- "PetraBit" piu' piccolo prima di "PSYNTH-60", come il logo di petrabit.pages.dev: "Petra" bianco (#f2f2f2),
  "Bit" arancione (#ff5a36); tolto dalla riga sotto il nome.
- Regola dell'utente: i WAV musicali di prova solo con 11 STRINGS 1, 14 ORGAN 1, 21 PIANO 1.
- In sospeso: saturazione solo nell'anello della risonanza (provata su strumenti/build/anello1, non nel
  motore): prima l'utente vuole guardare i riferimenti tecnici del Juno-60.

## 18/12/2026 - Service Notes del Juno-60 e brani dei 56 suoni
- Brani: `resource/Roland Juno-60 - the 56 classic factory patches.wav` (intro 0-10,1 s, poi i 56 suoni).
  Tempi provvisori in `strumenti/misura_juno/tempi_56_suoni.md` (~40 stacchi sicuri, ~15 dubbi; due tratti
  senza pause, 624-673 e 718-771 s). Tagliati per lavorarci: `strumenti/wav/juno_brani/juno_13_strings3.wav`
  (35,6-53,0 s) e `juno_21_piano1.wav` (103,3-118,0 s), da confermare a orecchio.
- Service Notes (registrate in datasheet/LEGGIMI.md). Confronto con il nostro motore:
  - tornano: tracking 1:1 con perno C4 (C4 248 Hz, C6 992 Hz); pendenza di FREQ (~1,74 ottave per tacca:
    FREQ 3 -> 248 Hz, FREQ 3,5 -> ~450 Hz); PWM massimo 95% (noi 94,6%); LFO massimo 22 Hz (noi 21,1);
    LFO -> VCF a 10: +-3,3 ottave (noi +-3); VCA lineare (OTA BA662 con corrente proporzionale all'ENV).
  - non tornano: (1) FREQ ~1,1 ottave piu' alto del Juno di pendragon (taratura: FREQ 3 a 248 Hz, noi 115);
    (2) ENV 10 da FREQ 0 con S 10 -> ~30 kHz = 12-13 ottave, noi ~14,9 (picco troppo alto, gia' visto);
    (3) LFO minimo 0,3 Hz, noi 0,14; (4) ritardo dell'LFO: nel Juno l'LFO resta muto ~2 s (a 10) e poi sale,
    noi salita RC subito.
  - risonanza: anello con un OTA BA662 (saturazione tanh) che riceve l'uscita del 4o polo (100K) E l'ingresso
    del filtro (47K): la saturazione sta nell'anello e il segnale entra nell'oscillatore -> spiega l'aggancio
    alla nota (ipotesi da provare). Autooscillazione tarata a 4 Vp-p = come la quadra a filtro aperto (4 Vp-p).
- Confronto con i brani (script in `strumenti/build/confronto/`, stessi accordi suonati con `suona_brano`;
  WAV `strumenti/wav/cfr_*` = motore di oggi, `sper_*` = copia con FREQ della taratura):
  - DIFETTO: componente continua. Con l'impulso non al 50% (PIANO 1 WIDTH 76, STRINGS 3) il valore medio passa
    il passa-basso e resta (PIANO 1: meta' del segnale; a filtro chiuso quasi solo quella). Nel Juno la toglie
    C5 (10 uF) prima del VCF. Da correggere nel motore (passa-alto di ~1,5 Hz all'ingresso del filtro).
  - PIANO 1 (Do-7 C3 D#3 G3 A#3, tratto pulito 0-1,2 s): attacco uguale (baricentro 367 / 365 Hz), poi il
    nostro si chiude troppo e troppo presto (a 1,1 s banda 0,8-1,6 kHz -9 contro -34 dB; volume a 1,5 s
    -5,7 contro -12,9 dB).
  - STRINGS 3 (C2 + D#3): il nostro molto piu' scuro (baricentro 450-520 contro 150-215 Hz). Rilascio finale
    uguale (16,7 / 18,2 dB/s).
  - Prova su copia, FREQ +1,1 ottave (taratura Service Notes): archi piu' chiari ma ancora ~13 dB sotto sopra
    0,8 kHz (forse anche la disposizione dell'accordo); piano: picco ora troppo chiaro e calo ancora troppo
    veloce -> FREQ piu' alto va insieme a un inviluppo -> filtro piu' corto (come dicono le Service Notes).

## 18/12/2026 - Blocco della continua, ottave dei suoni, confronto su quattro suoni
- Motore: `BloccoContinua` (filtro.h) all'ingresso del filtro, passa-alto a 1 Hz come C5 del Juno-60
  (CONTINUA_K dal generatore). Prova in prova_voce (continua, risposta a 1/20/100 Hz, voce con impulso al 5%)
  con 4 mutazioni, tutte trovate. Continua che resta in uscita: STRINGS 2 46% -> 1%, STRINGS 3 60% -> 16%,
  PIANO 1 76% -> 9% (il resto nasce dopo il filtro; nel Juno lo toglie C8). Timbro e livello invariati.
- Suoni: l'ottava non era nel confronto col manuale. 19 suoni all'ottava sbagliata (manuale e nastro concordi
  su tutti), tra cui 13 STRINGS 3 (4' -> 8'), 22 PIANO 2, 23 CELESTA, 33/34 CLAVICH, 74/77/78 (16' -> 8').
  correggi_dal_manuale.py confronta ora anche la colonna Assign/Range; suoni.h aggiornato (solo l'ottava).
- Regola dell'utente: i confronti col Juno su STRINGS 1, 2, 3 e PIANO 1. Strumento:
  `strumenti/misura_juno/confronta_brani.sh` (+ .py, casi in brani_confronto/). Brani tagliati anche
  `juno_11_strings1.wav` e `juno_12_strings2.wav`.
- ATTENZIONE: la registrazione ha i bassi tagliati (fondamentale di D2 ~9 dB sotto): valgono le pendenze tra
  bande e i cambi nel tempo. Risultati: STRINGS 1 (accordo) e STRINGS 2 uguali al Juno; STRINGS 1 D2 un po'
  piu' scuro; STRINGS 3 molto piu' scuro (filtro basso: FREQ 5); PIANO 1 uguale fino a 0,5 s, poi chiude.
- Errore mio: cancellati i WAV cfr_* e sper_* (la regola dice di tenerli): rigenerati identici (stessi picchi).

## 18/12/2026 - Taratura del filtro sui cinque suoni, sequenze del Juno
- Cursore FREQ: forma C (A 2^(k t) + B) che passa per i tre punti misurati sul Juno di pendragon (tacca 0 /
  2,5 / 5 = 12 / 63,1 / 1290,4 Hz; il 12 Hz dalla registrazione LPF=0: fondamentale -54 dB, seconda -74 dB),
  portata da C a 248 Hz alla tacca 3 (taratura Roland, Service Notes). Risultato: 27 Hz a 0, 142 a 2,5, 2,9 kHz
  a 5. Il fondo "schiacciato" mancava: BRASS (FREQ 0) e PIANO 1 (FREQ 1) erano ~1,5 ottave troppo chiusi.
  Nuova tabella `taglio_freq` (tabelle.h), `taglio_base` la legge; via TAGLIO_ZERO e FREQ_CORSA.
- VCF ENV pieno = da FREQ 0 a 30 kHz (suono di prova 93): 10,12 ottave; il sostegno del filtro ha la sua curva
  `env_sostegno_filtro` = (S/127)^0,635 (S 5 -> 0,65 del pieno, come si leggeva nel tempo sulle registrazioni),
  anche con ENV LINK; la forma di inv_filtro_prof resta quella delle misure (2,957 / 6,551 ottave a S 5).
- Confronto (pendenze 0,8-1,6 / 1,6-3,2 / 3,2-6,4 kHz, Juno / nostro): STRINGS 1, 2 uguali come prima;
  STRINGS 3 ora -7..-8 contro -7..-10 dB (prima -13..-15); PIANO 1 vicino in tutto il calo; BRASS G2+C5 a 0,25 s
  -13 contro -12 (prima -28); BRASS accordo ancora piu' scuro nella banda piu' alta (-16 contro -5 dB).
- Parametri di fabbrica di 11 12 13 17 21: suoni.h = JSON corretto, 0 scarti dal manuale (solo il ritardo
  dell'LFO di 13 e 21 diverso dal nastro, come gia' noto).
- Prove: prova_tabelle (taglio_freq, ENV pieno, env_sostegno_filtro; 4 mutazioni nuove, 29/29 trovate),
  prova_voce (FREQ, ENV, due inviluppi; mutazioni del taglio e del sostegno del filtro), prova_pannello (FREQ).
- Regola nuova dell'utente: niente piu' Bach. Il WAV di musica = la sequenza dei brani del Juno rifatta da noi:
  `misura_juno/sequenze/` (trascritte con `misura_juno/trascrivi.py` e corrette a mano; le note "in piu'" che
  erano armoniche del basso tolte), `suona_brano` capisce ora `nota INIZIO FINE note` e `durata S`. WAV accanto ai
  brani del Juno: `wav/juno_brani/psynth_11/12/17/21_*.wav`. Gli altri WAV nostri cancellati (richiesta).
- Emulatore ricompilato: per avere le ottave corrette dei suoni di fabbrica serve Ctrl+R (reset delle memorie).

## 18/12/2026 - Confronto con il Juno-60 vero: LFO (solo misure, motore non toccato)
- Attrezzi: `misura_juno/misura_lfo.py` (altezza istantanea, larghezza periodo per periodo, taglio dalle
  armoniche; velocita', picco, ritardo) e gruppo `lfo` in suona_prove.cpp / confronta.sh (l'LFO guidato come in
  strumento_blocco). Le prove nostre ora vanno in `strumenti/build/juno_prove/` (non in wav/).
- Come erano messe le prove (letto dai WAV): Rate e Delay con il vibrato a 10; Delay con la velocita' a 10;
  "PWM 5 LFO Mod X" = PWM 5 mosso dall'LFO e vibrato X. Il Juno registrato ha FREQ 5 = 1290 Hz: per il filtro
  il nostro e' suonato allo stesso taglio (cursore 4,36).
- Velocita' (Hz, Juno / noi): 2,1 -> 1,06 / 0,50; 2,5 -> 0,84 / 0,61; 5 -> 3,42 / 2,08; 7,5 -> 11,7 / 6,3;
  10 -> 22,1 / 21,1. A 0 il Juno non si misura (in 2,2 s l'altezza si sposta di 0,1 semitoni); le Service Notes
  dicono 0,3 Hz, e la retta (in log) dei punti misurati porta proprio li'.
- Vibrato (semitoni di picco, Juno / noi): 2,5 -> 0,27 / 0,17; 5 -> 0,93 / 0,41 (due registrazioni uguali);
  7,5 -> 1,17 / 1,17; 10 -> 2,21 / 2,52 (sei registrazioni 2,19-2,23).
- Ritardo: nel Juno l'LFO e' MUTO e poi sale in linea retta: muto fino a ~0,03 / 0,45 / 1,08 / 2,55 s e salita
  di ~0,05 / 0,15 / 0,5 / 1,4 s alle tacche 2,5 / 5 / 7,5 / 10. Il nostro sale subito (RC, tau 1,5 s x cursore).
- LFO -> taglio (ottave di picco, stessa misura, Juno / noi): 2,5 -> 0,33 / 0,54; 5 -> 1,25 / 1,27;
  7,5 -> 2,46 / 2,02; 10 -> 3,15 / 2,52 (la misura legge poco a escursioni grandi; Service Notes: +-3,3 a 10).
- PWM: manuale come prima (larghezza media uguale entro 0,04); dall'LFO a PWM 5 stessa larghezza media (0,60)
  ma il Juno oscilla ~3/4 del nostro (+-0,072 contro +-0,096; una sola prova).
- APPLICATO (scelta dell'utente: velocita', ritardo, vibrato, LFO sul filtro; il PWM dall'LFO resta com'e'):
  - velocita' per punti in scala logaritmica: 0,3 Hz (Service Notes) / 0,943 a 2,3 (media delle due prove) /
    3,42 / 11,67 / 22,07 Hz alle tacche 0 / 2,3 / 5 / 7,5 / 10;
  - ritardo: nuovo stato LFO_MUTO in lfo.h; tabelle `lfo_attesa` (blocchi muti) e `lfo_salita` (passo Q30 per
    blocco, salita in linea retta) al posto di `lfo_entrata`; disegno del ritardo sul display con le stesse tabelle;
  - vibrato 0 / 0,27 / 0,93 / 1,17 / 2,21 semitoni e LFO -> VCF 0 / 4,2 / 15,5 / 31,0 / 39,6 semitoni alle
    tacche 0 / 2,5 / 5 / 7,5 / 10, in linea retta.
- Dopo (stessa misura, Juno / noi): velocita' 3,42 / 3,49, 11,67 / 11,52, 22,07 / 22,13 Hz; vibrato uguale a
  tutte le tacche (entro 0,01); ritardo uguale (muto e salita); LFO -> VCF 0,33 / 0,33, 1,25 / 1,27,
  2,46 / 2,44 ottave. Prove: prova_tabelle (velocita', attesa, salita, vibrato, VCF LFO; mutazioni nuove 30-32),
  prova_voce (ritardo muto + salita, vibrato, LFO -> taglio; mutazioni sul ritardo), prova_strumento.
- Livello d'uscita (prova_strumento falliva: picco 17284 invece di ~18579): non era un guasto. Cercato file per
  file: il picco del dente di sega pieno e' sceso da 0,567 a 0,527 quando il filtro aperto e' passato da 21 a
  23,7 kHz (nota 136 -> 138, filtro fase 1): meno sovraelongazione. Riferimento aggiornato in prova_strumento e
  nel commento di prova_voce; prova_strumento passa, 31 mutazioni trovate.
- Prossimo: chorus (8 registrazioni del Juno, stesso metodo). Dopo: mini sequencer (vedi sotto).

## Idee per il mini sequencer (richiesta dell'utente, 18/12/2026, da decidere nella sua fase)
- Pulsante **BANK A/B come nel Korg KP3**: dal MIDI si capisce dal banco dei pad della tastiera (i pad del banco
  B mandano messaggi diversi da quelli del banco A: arrivano "bottoni diversi" = A/B premuto); nell'emulatore lo
  si preme anche a mano con il mouse.

## 18/12/2026 - Confronto con il Juno-60 vero: chorus (solo misure, motore non toccato)
- Attrezzi: `misura_juno/misura_chorus.py` (ogni armonica = secco fermo + copia che gira su un arco: cerchio ai
  minimi quadrati -> rapporto copia/secco e ritardo nel tempo) e gruppo `chorus` in suona_prove.cpp /
  confronta.sh. Provato sul nostro chorus (valori noti): rapporto 1,00, ritardi entro 0,1 ms, velocita' esatte.
  In I+II l'arco sulle prime armoniche e' troppo corto: valgono le armoniche dalla 5a in su.
- Juno / noi: velocita' I 0,513 / 0,5 Hz, II 0,862 / 0,8, I+II 9,73 / 8,0; ritardo I e II UGUALI nel Juno,
  1,3 - 4,85/5,07 ms (centro ~3,15, +-1,77; noi I +-1,6, II +-2,0, centro 3,2); I+II +-0,17-0,21 ms (noi +-0,25)
  e sinistro e destro si muovono INSIEME (correlazione L-R 0,98, quasi mono; noi in senso opposto); forma a
  triangolo in tutti. Copia 1,38 volte il secco (noi 1:1 per 0,72): col chorus acceso il Juno e' +2,7/+3,3 dB
  piu' forte, il nostro -1,5 dB. Incerto: nel Juno (I e II) la parte ferma perde gli acuti (-2 dB a 3,3 kHz,
  -15 a 6,6 kHz) e la copia quasi no (+2,7 dB in basso, +0,9 a 6,6 kHz): il contrario di un BBD, da capire.

## 18/12/2026 - Chorus come il Juno-60 (applicato, anche il volume)
- `chorus.h`: I 0,513 Hz, II 0,862 Hz, I+II 9,73 Hz; I e II stesso ritardo 3,05 +- 1,85 ms (la misura legge il
  4,5% in meno: provato sul nostro), letture sinistra/destra in senso opposto; I+II +-0,19 ms con le due letture
  INSIEME (`opposte` = 0). Copia = 1,38 volte il secco (`CHORUS_COPIA` 353/256), tolta la compensazione 0,72:
  col chorus acceso il suono sale come nel Juno. Display: in I+II si disegna una sola linea.
- Rimisurato con lo stesso attrezzo (Juno / noi): ritardo I 1,33-4,84 / 1,33-4,83 ms, II 1,29-4,84 / 1,25-4,83,
  copia/secco 1,38 / 1,38, velocita' 0,861 / 0,859 Hz, I+II 9,74 / 9,71 Hz, livello col chorus +3,3 / +3,1 dB.
- Non applicato (incerto): la parte ferma del Juno che perde gli acuti.
- Attenzione: con molte voci e il chorus acceso il picco sale di ~3 dB: tenere d'occhio il contatore delle
  saturazioni nell'emulatore. Prove: prova_strumento (34 mutazioni trovate), prova_pannello (restano le 3
  mutazioni cieche gia' note). Rifatte le 4 sequenze del Juno in `wav/juno_brani/psynth_*.wav`.

## 18/12/2026 - Mini sequencer: decisioni dell'utente
- A passi + tempo reale, 1-32 passi da 1/16, accordi fino a 4 note per passo (durata e velocity per nota).
- BANK A/B come nel KP3: banco B = 8 pattern sui pad (lancia a fine giro, ripremuto = stop, tenuto + ENTER =
  registra); nell'emulatore anche col mouse. Messaggi dei pad in banco B da leggere con monitor_midi.
- Tempo interno (encoder, tap tempo) + clock MIDI quando arriva. 8 pattern globali in un file a parte.
- Pagina SEQ con la griglia dei passi. Non ora: swing, trasposizione da tastiera, overdub.

## 18/12/2026 - Mini sequencer, fase 1: il motore (firmware/strumento/sequencer.h)
- Pad della MPK mini mk3 col banco B (A/B premuto): **CC 24-31** canale 10 (banco A: CC 16-23), letti dall'utente.
- `sequencer.h` (portabile, solo interi, inline): 8 pattern, 1-32 passi da 1/16, 4 note per passo (nota,
  velocity, durata in tick); 24 tick per semiminima come il clock MIDI, 6 per passo. Tempo interno contato
  in campioni (Q16: 97 BPM per 300 giri senza deriva, sempre entro un blocco di 16 campioni); col clock
  MIDI (0xF8 negli ultimi 0,5 s) i tick li da' il clock, 0xFA = parte il pattern scelto al prossimo 0xF8,
  0xFC ferma, 0xFB riprende.
- Lancio: da fermo parte subito; mentre ne suona un altro parte a fine giro (anche suono e tempo del
  pattern nuovo); rilanciare quello che suona = stop subito (spegne le sue note).
- Registrazione in tempo reale: un giro, il pattern si svuota, ogni nota va sul passo piu' vicino (posizione
  dal tick e dalla frazione passata, anche col clock MIDI), durata dal tenuto; le note scritte su un passo
  non ancora suonato si saltano una volta (le sta gia' suonando chi registra); poi suona. Mentre suona un
  altro pattern la registrazione parte a fine giro. A passi: accordo = tasti premuti insieme, si va avanti
  quando si alzano tutti, PAUSA = passo vuoto, durata 5/6 del passo.
- Comandi dal pannello attraverso la coda: messaggio 0xF4 comando valore (`psynth_comando_seq`); la tastiera
  va allo strumento e anche al sequencer; le note del sequencer vanno allo strumento. File "PSQ1"
  (`seq_scrivi` / `seq_leggi`, 3 KB). 4 pattern di fabbrica nostri (La minore, 112 BPM): basso, accordi a
  colpi, arpeggio, accordi lunghi; 5-8 vuoti.
- Prove: `prova_sequencer.sh` (tempo, deriva, lunghezze, accordi, note ripetute, 32 accese al massimo, lanci,
  registrazione, a passi, clock MIDI, conservazione, aggancio a psynth): passa, 44 mutazioni trovate.
- Musica: `wav/sequencer/psynth_sequencer_demo.wav` (`suona_sequencer.cpp`, firmware intero): i 4 pattern con
  cambio di suono a fine giro (82 STAB, 21 PIANO 1, 31 BASS 1, 11 STRINGS 1), poi una melodia suonata "a
  mano" fino a +-1100 campioni fuori tempo registrata su 17 BRASS: tutte e 10 le note sul passo giusto.
- Da notare: 82 STAB (nostro, LEVEL 127, S+PUL, unisono 2) satura a volume 100 con accordi di 3 note; gli
  altri suoni no. Prossimo (fase 2): pannello (BANK A/B, pad, pagina SEQ, file dei pattern), emulatore
  (clock MIDI e CC 24-31 lasciati passare).

## 18/12/2026 - Mini sequencer, fase 2: pannello ed emulatore
- REC (utente): in banco B ENTER e' il pad 8, quindi "pad tenuto + ENTER" non si poteva fare: **pad tenuto 1 s
  = registra** (tempo reale o a passi secondo E4), tocco breve = lancia / coda / stop (deciso al rilascio).
- Pannello (`pannello.h/.cpp`): BANK A/B (`pannello_banco`, `pannello_ab`), pagina **SEQ** (titolo "B"):
  numero del pattern mostrato, stato (PLAY / REC / STEP REC / NEXT lampeggiante), BPM (o quello del clock
  MIDI, in giallo), passi, gli 8 pad colorati, griglia dei passi (note come barre lunghe quanto la durata,
  colonna del passo che suona, cornice rossa del passo in scrittura). Encoder: E1 pattern, E2 BPM, E3 passi,
  E4 REC REAL/STEP, E5 banco, E6 suono, E7 REST (premuto), E8 volume. Tornando in A si torna alla pagina di
  prima (SALVA si annulla). Ritoccare il pad scritto a passi = fine.
- Emulatore: pulsante **BANK A/B** a sinistra degli 8 pulsanti (LED verde = B) e F10; in B le scritte
  diventano PAD 1-8 con LED verde suona / giallo in coda / rosso registra / grigio con note. Pad della MPK
  CC 16-23 = A, CC 24-31 = B (automatico); rilascio dei pad (mouse, F1-F8, MPK) per tocco e tenuto. Clock
  MIDI (0xF8, FA, FB, FC) lasciato passare. Pattern in `pattern.psq`, letti all'avvio e riscritti quando
  cambiano (non durante la registrazione) e all'uscita. `--foto-pagina 9` = pagina SEQ.
- 82 STAB: LEVEL da 127 a 90 (utente); nel demo le saturazioni a volume 100 passano da 382 a 6. Rifatto
  `wav/sequencer/psynth_sequencer_demo.wav`. Nell'emulatore vale il suono salvato in memorie.psy: per avere
  il 90 serve il reset di fabbrica o salvare lo STAB a mano.

## 18/12/2026 - Saturazione nell'anello della risonanza; pannello
- Emulatore: BANK A/B spostato come ultimo pulsante a destra; tolta la scritta "TFT 2.8 320 x 240" sotto il display.
- Schema del VCF (Service Notes p. 9): l'OTA BA662 della risonanza ha l'uscita del 4o polo sull'ingresso
  invertente (R3 100K) e l'ingresso del filtro sul non invertente (R5 47K); la sua corrente va all'ingresso della
  scala. Motore (filtro.h): u = 2 tanh(x/2) - k L tanh((y4 - c xs)/L), L = 1/4 (uno spostamento di 3 bit, niente
  divisioni), c = 0,3; RES 0 = campioni identici a prima. Tabella risonanza_k ritarata tacca per tacca:
  0 / 0,385 / 1,8 / 5,16 / 7,0 (prima 0 / 0,55 / 3,0 / 4,3 / 5,0).
- Confronto con il Juno vero (LPF 2,5 Res 2,5 / 5 / 7,5 / 10, prove suonate allo stesso taglio, 63 Hz =
  cursore 21; suona_prove aggiornato): scarto medio delle 5 armoniche 7,3 dB -> 2,9 dB. Da RES 7,5 l'oscillazione
  si aggancia alla nota (fondamentale +4,9 / +6,9 dB contro +6,7 / +8,3, terza armonica che sale).
  Auto-oscillazione senza ingresso: ampiezza 0,49 = la quadra a filtro aperto (taratura Roland: 4 Vp-p), 2,7 cent.
  Ricerca (copia del motore fuori dal firmware): c 0 (solo l'uscita nell'OTA) non aggancia; c con il segno
  sbagliato (sottrae l'ingresso) toglie 5-8 dB a RES 2,5.
- Effetto collaterale: l'ingresso nell'anello compensa la perdita di bassi della risonanza (guadagno in banda
  (1 + 0,3 k) / (1 + k) invece di 1 / (1 + k)): 39 suoni con RES escono piu' forti (misura_suoni, RMS: da +0,3
  a +7 dB; ORGAN 1 +5,6, CELESTA +6,6, SPACE HARP +7,0). Le registrazioni del Juno con RES hanno la nota vicino
  al taglio e non dicono quanto perde in banda: DA DECIDERE con l'utente (verifica sui brani, livelli).
- Prove: prova_voce (risposta lineare con (1 + c k), modello in double nuovo, segnale piccolo 0,0005; 6
  mutazioni nuove, 57/57 trovate), prova_tabelle (k nuovi, tutte trovate), prova_pannello (k nuovi, passa).
- WAV: `strumenti/wav/risonanza/prima_*` e `nuovo_*` (14 ORGAN 1, 23 CELESTA, 52 WAH BRASS, 71 PERCUSS 1 sulle
  sequenze dei brani); i brani 11 12 17 21 hanno RES 0: invariati.
- Utente: "sono piu' belli i nuovi". LEVEL: banchi 1-7 come il Patch Book; banco 8 riportato al volume di prima
  (POLYSYNTH 109->103, STAB 90->69, ARPEGGIO 127->89, CRYSTAL 127->86, FAR ECHO 93->83; RMS entro 0,2 dB).
- Sequencer multitraccia deciso dall'utente (vedi CLAUDE.md, "Decisioni prese"): da fare a fasi.

## 18/12/2026 - Sequencer multitraccia, fase 1: motore multitimbrico
- Utente: la registrazione resta accesa finche' non la si ferma e dove non si suona restano le note gia'
  presenti (overdub continuo; scritto in CLAUDE.md per la fase 2).
- Strumento (strumento.h/.cpp): 8 parti (canale MIDI & 7) con suono, LFO, pitch bend, modulazione, pedale,
  glide e volume propri (CC 11, 100 = 0 dB, legge quadratica); CC 7 = volume generale da ogni canale. Voci in
  comune: la stessa nota si ripete solo nella stessa parte; oltre 16 si ruba la piu' vecchia di qualunque parte
  e la voce prende il suono della parte nuova. Chorus su 3 bus (I, II, I+II) + miscela diretta: ogni voce va nel
  bus del suono della sua parte; un bus con la linea vuota e niente in entrata non si calcola (stessi campioni).
  strumento_cambia_suono(s, parte, suono); psynth: cambio di programma sulla parte del canale (p.suono = parte 1);
  pannello ed emulatore seguono la parte 1 (il pannello prende il volume generale da ogni canale).
- Prove (prova_strumento): con una parte sola 2.624.000 campioni identici alla copia congelata
  `strumenti/congelato/strumento_v1` (anche con silenzi lunghi e chorus); due parti insieme = somma delle due da
  sole (scarto 1 su 32767); stessa nota, rilascio, pedale (anche su due parti), bend, tutto spento, LFO, note
  rubate, cambio di suono e parametri per parte, volume per parte. Mutazioni: 20 nuove, tutte trovate (una
  "cieca" era una riga che non cambiava niente: tolta dal codice). prova_pannello: messaggi da fuori su canali
  1-3, le 2 mutazioni nuove trovate.
- Utente: meno mutazioni. Gli script prova_*.sh accettano `SOLO="n1 n2"` (solo quelle mutazioni).
- WAV: `strumenti/wav/sequencer/psynth_multitimbrico.wav` (38 s; suona_parti.cpp): basso 31 BASS 1, arpeggio
  21 PIANO 1, accordi 82 STAB, archi 11 STRINGS 1 insieme, entrano ed escono a battute; nessuna nota rubata.
- Prossimo (fase 2): sequencer a 8 tracce.

## 18/12/2026 - Sequencer multitraccia, fase 2: il sequencer (6 tracce)
- Utente: 6 tracce invece di 8; i pad 7-8 restano liberi per le pagine delle impostazioni generali (fase 3).
- sequencer.h riscritto: 8 song (lunghezza 1-32 passi e BPM per song) da 6 tracce (suono, volume, 32 passi da 4
  note). Battuta = 16 passi. A fermo una traccia parte subito; mentre gira entra ed esce alla battuta dopo
  (ripremuta prima = annullata); nessuna traccia accesa = si ferma da solo. REC = interruttore sulla traccia
  scelta: le note si aggiungono sul passo piu' vicino (la stessa nota si riscrive, le altre restano); a fermo una
  battuta di click di attesa, in moto parte alla battuta dopo; cambiando traccia mentre si registra si registra
  sulla nuova, che suona subito. STEP sulla traccia scelta. Click (0xF5, accento sul primo tempo, click.h: onda
  quadra 1 / 2 kHz smorzata, sommata all'uscita). Song nuova: a fermo subito, in moto a fine giro.
  Suono e volume delle tracce allo strumento come cambio di programma e CC 11 sul canale della traccia, anche
  all'accensione (psynth_inizia: prima le parti 2-6 restavano col suono iniziale). File "PSQ2" (song.psq); il
  "PSQ1" del mini sequencer diventa la song 1.
- psynth: tastiera, CC e bend da fuori vanno alla parte della traccia scelta (il rilascio dove la nota era stata
  premuta); cambio di programma / CC 11 da fuori = suono / volume della traccia scelta.
- Pannello (adattato, la fase 3 lo completa): pad 1-6 = tracce (colori: vuota, con note, in attesa, suona,
  registra), tenuto 1 s = sceglie la traccia e REC/STEP; E1 = traccia scelta; pagina SEQ con la griglia della
  traccia scelta. Emulatore: song.psq.
- Prove: prova_sequencer riscritta (tempo esatto e senza deriva, tracce insieme sui loro canali, entrata e uscita
  alla battuta, annullo, stop da solo, registrazione con attesa / in moto / cambio di traccia, passo pieno,
  click, STEP, song, clock MIDI, 48 note accese, file PSQ2 e PSQ1, psynth). Mutazioni: lista nuova e corta (28),
  tutte trovate; 3 erano cieche: una riga inutile tolta dal codice, due prove strette (cambio di song con 32
  passi, durata che si arrotonda). prova_pannello: mutazioni del sequencer aggiornate al codice nuovo, tutte
  trovate (una cieca: prova della cornice sulla traccia 3 aggiunta).
- WAV: `strumenti/wav/sequencer/psynth_song.wav` (38 s; suona_sequencer.cpp, firmware intero): la song 1 di
  fabbrica con le tracce accese una alla volta dal pannello (basso, arpeggio, accordi, archi), poi una melodia
  17 BRASS registrata dal vivo "da umano" sulla traccia 5 (9 note, tutte sul passo giusto) che continua a
  suonare con le altre; escono a gruppi e il sequencer si ferma da solo alla battuta 17. Nessuna nota persa o
  rubata. suona_parti.cpp tolto (sostituito).
- Prossimo (fase 3): pannello ed emulatore completi (pagina MIX, scelta della song, click, pad 7-8).

## 19/12/2026 - Sequencer multitraccia, fase 3: pannello ed emulatore
- Utente: pad 7 = MIX e pad 8 = SETUP come proposto; la registrazione deve avere una battuta di attesa (o
  comunque una sincronizzazione), non puo' partire subito.
- Registrazione: prima c'e' sempre almeno una battuta INTERA di attesa con il click (anche a metronomo spento).
  A fermo: una battuta di click (come prima). Mentre suona: prima la registrazione partiva alla battuta dopo,
  anche se mancava un attimo; ora si finisce la battuta in corso, si conta quella dopo e si registra da quella
  ancora dopo (premuto proprio all'inizio di una battuta: quella e' l'attesa). Sulla pagina SEQ "REC IN n" in
  rosso conta i tempi che mancano (seq_tick_attesa).
- Sequencer: SC_VOLUME_TRACCIA (0x20 + traccia: volume senza cambiare la traccia scelta), SC_CLICK_LIVELLO
  (0-10, 8 = il click di prima; va allo psynth nel messaggio del click), SC_CLOCK (INT = il clock MIDI si
  ignora; AUTO = come prima).
- Pannello: pad 7 MIX (6 cursori dei volumi, verdi se la traccia suona, con il suono di ognuna; la song con
  NEXT se cambia a fine giro; E8 CLEAR: un tocco chiede "SURE?", il secondo entro 3 s svuota la traccia
  scelta), pad 8 SETUP (metronomo, volume del click, clock, modo REC, il conto fisso di 1 battuta); ritoccati
  tornano a SEQ, LED bianco = pagina aperta. Cambiando song il pannello mostra il suono della traccia scelta
  nella song nuova. E1 della pagina SEQ si chiama TRACK. Emulatore: scritte TRACK 1-6 / 7 MIX / 8 SETUP sui pad,
  `--foto-pagina 10` (MIX) e `11` (SETUP).
- Prove: prova_sequencer (attesa in moto con 7 click e conto alla rovescia, attesa chiesta all'inizio della
  battuta, volume di una traccia, livello del click anche nello psynth, clock INT / AUTO) e prova_pannello (MIX,
  SETUP, CLEAR con conferma e scadenza, song che cambia il suono mostrato, conto alla rovescia). Mutazioni solo
  delle righe nuove: 10 + 10, tutte trovate (una cieca: prova della conferma scaduta aggiunta); aggiornate 5
  del sequencer e 2 del pannello che puntavano a righe cambiate.
- WAV: `strumenti/wav/sequencer/psynth_song.wav` rifatto: la registrazione si chiede a meta' della battuta 7,
  la battuta 8 e' l'attesa col click, la melodia registrata dalla 9 (tutte e 9 le note sul passo giusto).
- Le impostazioni di SETUP (metronomo, volume del click, clock) non si salvano ancora: si perdono spegnendo.

## 19/12/2026 - Manuale d'uso in PDF
- Utente: un manuale del synth in PDF, con il sequencer spiegato bene (e come si cancella una traccia).
- `doc/manuale/manuale.html` (sorgente) -> `doc/manuale/PSYNTH-60_manuale.pdf` (A4, ~17 pagine), stampato con Edge
  senza finestra (`msedge --headless --print-to-pdf`: sul PC non c'e' reportlab). Immagini del display in
  `doc/manuale/img/`, fatte con `psynth.exe --foto-pagina 1-11` da una cartella vuota (suoni e song di fabbrica).
  Capitoli: pannello, PLAY, pagine dei parametri, SAVE, i 64 suoni, sequencer (concetti, tracce, registrazione,
  a passi, MIX e CLEAR, SETUP, esempio passo passo), emulatore, MIDI con i CC, domande frequenti.
- Da tenere aggiornato quando cambia lo strumento (rifare le immagini e il PDF).

## 19/12/2026 - REPLACE / OVERDUB e giro forte delle manopole
- Utente: le manopole della MPK sono in modo relativo; vuole poter "premere" un encoder dalla MPK; registrando
  vuole di solito sostituire, ma dove non suona le note devono restare. Decisioni: REC = REPL / OVER / STEP con
  REPL per default; giro forte = pulsante su CLEAR e REST.
- Sequencer: SC_SOSTITUISCI; in REPLACE la prima nota suonata su un passo in questo giro lo svuota (le altre
  dell'accordo si aggiungono); un bit per passo (`pulito`) si azzera a meta' del passo dopo, quando nessuna nota
  puo' piu' cadere su quel passo: cosi' un accordo suonato a cavallo del passo resta intero e al giro dopo si
  sostituisce di nuovo. Le note tenute da piu' di un giro su un passo svuotato si lasciano andare.
- Pannello: E4 REC = REPL / OVER / STEP (SETUP: REPLACE / OVERDUB / STEP); giro forte su CLEAR / REST (8 passi
  in 0,5 s orario = premuto, antiorario = annulla; per 0,5 s il resto del giro non conta).
- Prove: prova_sostituisci (accordo a cavallo del passo, passi non suonati, giro dopo, OVERDUB); la prova della
  registrazione di prima gira in OVERDUB; pannello: tre modi e il giro forte (piccolo, lento, resto del giro,
  annulla, doppia conferma). Mutazioni nuove 4 + 6 (+1 aggiornata), tutte trovate. WAV psynth_song.wav rifatto
  in REPLACE: stesse note.
- Manuale aggiornato (capitoli 2, 9, 10, 11, 12, 14, 16 e immagini).

## 19/12/2026 - Reset di fabbrica a scelta e impostazioni di SETUP salvate
- Utente: il reset di fabbrica deve far scegliere suoni, song o tutto; le impostazioni si salvano da sole.
- Sequencer: SC_FABBRICA (core 0: ferma, song di fabbrica, song 1, annuncia suoni e volumi; impostazioni
  restano; contatore `rifatte` perche' il pannello ricarichi il suono della traccia anche a song uguale).
  `song.psq` ha in fondo 5 byte di impostazioni ('S', metronomo, volume del click, solo tempo interno, REPLACE):
  SEQ_BYTE_SONG = vecchia misura, SEQ_BYTE = con le impostazioni. Un file vecchio si legge lo stesso e le
  impostazioni restano quelle di partenza (il song.psq dell'utente resta buono).
- Emulatore: Ctrl+R e la voce del menu aprono un menu "patches / songs / everything", poi la conferma. Dopo la
  lettura del file il pannello prende REPL / OVER dal sequencer (STEP non si salva).
- Prove: andata e ritorno delle impostazioni, file vecchio, file corto, prova_fabbrica; pannello: suono ricaricato
  dopo il reset delle song. Mutazioni nuove 7 + 1 (+2 aggiornate), tutte trovate. Manuale e PDF aggiornati.

## 19/12/2026 - 64 passi, QUANT e STEPS in SETUP
- Utente: song fino a 4 battute (64 passi); griglia della registrazione a scelta 1/16, 1/8, 1/4 (una sola, in
  SETUP: "tanto posso cambiare il quant"); la lunghezza della song va in SETUP per liberare la pagina SEQ.
- Sequencer: SEQ_PASSI = 64, `pulito` a 64 bit. SC_QUANT (1, 2, 4 passi): la nota cade sul passo della griglia
  piu' vicino; REPLACE libera il bit del passo QUANT passi prima (a meta' del passo: cosi' un accordo a cavallo
  di mezza griglia resta intero); a passi l'accordo dura QUANT*6-1 tick e il cursore salta di QUANT, REST pure.
  File: i passi stanno nell'intestazione e la lettura si adatta (i song.psq da 32 passi si leggono, passi
  33-64 vuoti); impostazioni con un sesto byte (QUANT), quelle mancanti restano.
- Pannello: SETUP E5 QUANT, E6 STEPS (righe QUANTIZE e SONG LENGTH; tolta COUNT-IN, sempre 1 battuta); SEQ E3
  libero; griglia SEQ con colonne da 4 pixel oltre 32 passi.
- Prove: prova_quant, file da 32 passi, troppi passi, PSQ1 oltre la lunghezza; pannello: E5, E6, griglia da 64.
  Mutazioni nuove 12 + 5 (+5 aggiornate), tutte trovate. Letto il song.psq dell'utente: buono. Manuale e PDF
  aggiornati (capitoli 9, 10, 12, 13, 16 e immagini).
- Poi (utente): QUANT anche su E3 della pagina SEQ (stessa impostazione di SETUP E5). Prova e 1 mutazione;
  manuale, immagini e PDF aggiornati.
