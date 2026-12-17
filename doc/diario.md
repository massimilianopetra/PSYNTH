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

### Prossimi passi (promemoria per la prossima sessione: `doc/promemoria.md`)
1. Ascolto dell'utente (emulatore con la MPK e WAV) e correzioni "piano piano" di pannello e suoni.
2. D2: tempi veri (ms/s) nelle caselle. F: lettore di file MIDI.
3. Ottimizzare le divisioni a 64 bit per blocco (prova a campioni identici): con 2 inviluppi, unisono e
   chorus il bilancio sul Pico va rifatto. B: misure sul Pico (dopo), compreso il tempo per mandare
   un'immagine all'ILI9341 (320x240x16 bit = 1,2 Mbit: ~25 ms a 50 MHz). Sul Pico le memorie andranno
   nella flash (stesso blocco di byte).

### Hardware a disposizione
- 2 Pico 2 (uno sul prototipo dell'AV-BOARD), LM358, materiale del prototipo audio dell'AV-BOARD.
