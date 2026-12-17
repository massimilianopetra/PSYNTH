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
