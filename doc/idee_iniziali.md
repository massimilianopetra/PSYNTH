# Idee iniziali e domande per la fase 0

Proposte del 16/12/2026, da discutere con l'utente: **niente è ancora deciso**. Ogni scelta dell'utente va
scritta in `CLAUDE.md` (sezione Decisioni) con la data.

## 1. Che tipo di sintetizzatore? (la domanda principale)

| Motore | Com'è | Pro | Contro |
|---|---|---|---|
| **FM** (a 2 o 4 operatori) | evoluzione del YM2413/YM3812 già scritti | codice e misure già pronti; suoni anni '80 (DX, OPL) | programmare i suoni FM è difficile senza un buon editor |
| **Sottrattivo "analogico"** | oscillatori (dente di sega, quadra con PWM) + filtro risonante + inviluppi + LFO | il più "musicale" e intuitivo con le manopole | da scrivere da zero; serve un filtro digitale a interi ben fatto e oscillatori senza aliasing |
| **Tabella d'onda** | come lo SCC ma con onde lunghe e morphing | leggero: molte voci | timbro più "freddo" senza filtro |
| **Campioni** (sample player) | suoni registrati in flash (4 MB sul Pico 2) | pianoforte, batteria realistici | flash limitata, meno "sintesi" |
| **Ibrido** | più motori, uno per Pico | ricco | più lavoro |

Proposta: cominciare dal **sottrattivo** o dall'**FM** per un Pico, con un motore a voci (non un chip emulato),
e tenere i chip del PPS3 come "modalità retro" quasi gratuita.

## 2. Uno o più Pico 2?

- **Un Pico**: core 0 = audio, core 1 = MIDI, manopole, display. Bilancio dalle misure: ~35 operatori FM per
  core, o (da misurare) 8–16 voci sottrattive.
- **Più Pico**: un "capo" che riceve il MIDI e assegna le note, più "voci" che calcolano; serve unire l'audio:
  - ogni Pico con la sua uscita PWM e mixer analogico (semplice, ma rumore e filtri ×N);
  - oppure le voci mandano i campioni al capo (I2S/PIO o SPI tra Pico) e il capo li somma e li suona
    (un solo DAC, tutto digitale, più difficile da sincronizzare).
- Con la PIO del RP2350 un collegamento seriale veloce tra Pico è fattibile; da progettare.

## 3. Ingresso delle note

- **USB-MIDI** (il Pico si presenta al PC o a una tastiera USB-host come strumento MIDI): niente hardware.
- **MIDI DIN 5 poli** classico (fotoaccoppiatore sull'ingresso, come da specifica MIDI): per tastiere con
  uscita MIDI tradizionale. Chip e pinout da scegliere sui datasheet.
- **Tastiera propria** (pulsanti/tasti a matrice): più avanti, se interessa.
- Domanda all'utente: con quale tastiera o controller lo suonerai?

## 4. Uscita audio – DECISO: DAC PCM5102A (16/12/2026, utente: "100% si lavora in PCM")

Uscita principale = **modulo con PCM5102A** (I2S dalla PIO, ~3 $). Il modulo è SMD ma già montato: rientra
nell'eccezione "modulo già montato" come il Pico. Il PWM dell'AV-BOARD resta solo come uscita di prova /
piano B (già collaudato).

### Confronto PWM contro PCM5102A (16/12/2026)

| | PWM + sigma-delta + LM358 (AV-BOARD) | PCM5102A |
|---|---|---|
| Risoluzione | ~10 bit per periodo (1267 livelli) | fino a 32 bit in ingresso |
| Segnale/rumore | ~60 dB grezzi, ~75 dB al massimo col sigma-delta (calcolo); in pratica meno | 112 dB (tipico, datasheet TI) |
| Banda | ~16 kHz (−3 dB a 15,9 kHz), il filtro deve togliere la portante a 199 kHz | 20 kHz piena, filtro digitale interno |
| Canali | mono | stereo |
| Campionamento | legato al clock (49 716 Hz con 252 MHz) | standard 44,1 / 48 / 96 kHz |
| Distorsione | dipende da LM358 e alimentazione | THD+N −93 dB (tipico, datasheet) |
| Rumore d'alimentazione | il PWM esce dai 3,3 V del Pico: il ripple del regolatore va nell'audio | alimentazione propria del DAC |
| CPU | sigma-delta a ogni campione (poco) | quasi zero: la PIO manda i campioni in I2S |
| Costo / montaggio | centesimi, foro passante, già funzionante | ~3 $ il modulo, chip SMD |

Cosa si sente in un sintetizzatore col PWM: code e dissolvenze "granulose" (pochi livelli a basso volume),
meno brillantezza sopra 16 kHz, niente stereo (chorus, panorama, spazio), ronzii e fischi dell'alimentazione
del Pico. Per i chip emulati a 8–10 bit invece il PWM basta.

### Da verificare prima di usare il modulo
- **Amplificatore**: il PCM5102A dà un'uscita di **linea** (2,1 V efficaci, carichi ≥ ~1 kΩ secondo il
  datasheet): non pilota bene le cuffie. Controllare se il modulo comprato ha davvero un amplificatore per
  cuffie e quale chip monta; altrimenti uscita di linea verso un amplificatore.
- **Collegamento**: 3 GPIO (BCK, LRCK, DIN) + una PIO; il PCM5102A ricava il clock interno da BCK (MCLK non
  serve). Pinout e ponticelli del modulo (FMT, XSMT, FLT, DEMP, SCK) dallo SCHEMA DEL MODULO e dal datasheet
  TI del PCM5102A, da scaricare in `datasheet/`: mai a memoria.
- Alimentazione del modulo (3,3 V o 5 V con regolatore a bordo) e masse: da leggere sul modulo vero.
- Acquisto: **su Amazon** (decisione dell'utente, 16/12/2026). All'arrivo: foto del modulo, controllare la
  sigla sul chip (PCM5102A), cercare lo schema del modulo (dalla pagina del venditore o dalle piste) e
  annotare in `datasheet/LEGGIMI.md` il modello comprato.

## 5. Controlli

- Manopole (potenziometri) → ADC con multiplexer analogico; encoder rotativi; pulsanti con pull-up esterne
  (errata E9); display piccolo; salvataggio dei suoni (flash del Pico o micro SD come sull'AV-BOARD).
- Editor dei suoni sul PC (Python, collegato via USB) come prima fase: niente pannello da costruire subito.

## 6. Proposta di fasi (da confermare)

0. **Decisioni** (questo documento): motore, numero di Pico, ingresso MIDI, uscita, controlli.
1. **Motore sul PC**: una voce, poi polifonia; WAV da ascoltare; prove con mutazioni; tabelle costanti.
2. **Un Pico che suona**: uscita I2S verso il PCM5102A (PWM dell'AV-BOARD solo per le prove iniziali), note da USB-MIDI o dalla seriale, misura del
   tempo per voce (tasto `b`), contatore dei blocchi mancati.
3. **Polifonia e suoni**: assegnazione delle voci, inviluppi, LFO, editor sul PC.
4. **Hardware**: prototipo su breadboard (ingresso MIDI, uscita, manopole), poi PCB con KiCad come nel PPS3.
5. **Più Pico** (se deciso): collegamento tra i Pico, miscela.
6. **Mobile/contenitore e documentazione** (manuale in stile libro, come il PPS3).

## Domande per l'utente (fase 0)
1. ~~Che suono hai in mente?~~ **Deciso il 16/12/2026: sottrattivo stile Juno-60, strumento proprio.**
2. ~~Con cosa lo suoni?~~ **Deciso il 16/12/2026: USB-MIDI.** Resta da chiarire chi fa da host (sotto).
3. ~~Polifonia?~~ **Deciso il 16/12/2026: 16 voci, un solo Pico 2.** Stereo (chorus) col PCM5102A.
4. ~~Pannello o editor?~~ **Deciso il 16/12/2026: encoder rotativi.** Restano numero, lettura, display (sotto).
5. ~~DAC I2S su modulo già montato ammesso, o restiamo sul PWM con filtro?~~ **Deciso il 16/12/2026: PCM5102A.**
6. Il nome PSYNTH è definitivo?

## Domande aperte dopo le decisioni del 16/12/2026
7. ~~Chi fa da host USB?~~ **Deciso il 16/12/2026: Pico come device, collegato al PC.**
8. ~~Quanti encoder?~~ **Deciso il 16/12/2026: 4–8 encoder + display a pagine.**
9. ~~Display?~~ **Deciso il 16/12/2026: OLED, poi TFT a colori 2,8" 320x240 ILI9341 senza touch.**
