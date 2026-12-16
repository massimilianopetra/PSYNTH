# L'esperienza dell'AV-BOARD (PPS3) – base di partenza per PSYNTH

Raccolta il 16/12/2026 dal progetto PPS3 (`D:\HobbyMassi\PPS3\Hardware\SchedaVideo`: `diario.md`,
`prototipo.md`, `analisi.md`, firmware in `firmware/scheda/`, generatori in `Emulator/src/video/`).
Tutto quello che qui è scritto come **misurato** è stato misurato sul Pico 2 vero (14-16/12/2026); il resto è
calcolato o preso dai datasheet (indicato).

---

## 1. Il Raspberry Pi Pico 2 (RP2350)

### Clock e memoria
- Il firmware gira a **252 MHz** (sopra i 150 MHz garantiti): sul Pico vero nessun problema nelle prove del
  14-16/12/2026 (VGA, audio, USB insieme). Ripiego previsto e mai servito: 150 MHz (`sh compila.sh 150000`).
  252 MHz era scelto per la VGA (25,2 MHz × 10); per un sintetizzatore si può scegliere il clock in base alla
  frequenza di campionamento (vedi par. 3).
- **Tutto il programma in RAM** (`pico_set_binary_type(... copy_to_ram)`): tempi regolari, niente attese
  della flash. La RAM è 520 KB: l'AV-BOARD ne usava ~490 KB (VRAM da 128 KB + buffer), quindi per un
  sintetizzatore c'è molto spazio per tabelle d'onda e campioni.
- Due core Cortex-M33 con FPU, ma la regola del progetto è **solo interi** (stesso risultato al bit su PC e
  Pico, e sono anche veloci).

### Ingressi e uscite (dal datasheet RP2350, par. 14.8–14.9, e Pico2.pdf)
- GPIO0–25 tolleranti a 5 V **solo con IOVDD presente** (3,3 V); senza alimentazione massimo 3,63 V.
  GP26–28 (quelli dell'**ADC**) NON tollerano i 5 V.
- **Errata RP2350-E9**: un ingresso lasciato a metà strada resta a ~2,2 V e la pull-down interna non basta.
  Servono pull-down/pull-up **esterne** (sull'AV-BOARD 4,7 kΩ) sugli ingressi che possono restare liberi.
  Importante per pulsanti, interruttori, linee tra più Pico.
- Uscite: VOH ≥ 2,62 V alla corrente impostata (2–12 mA), massimo 100 mA in tutto.
- ADC: solo 3 ingressi esterni (GP26–28) → per molte manopole servirà un multiplexer analogico
  (da scegliere e verificare sul datasheet: pinout mai a memoria).

### Caricare il firmware
- Senza premere BOOTSEL: aprire la COM del Pico a **1200 baud** lo riavvia come disco RP2350, poi si copia
  il file `.uf2`. Fallisce se PuTTY (o altro) tiene aperta la COM. Se il Pico resta nel disco, basta copiarci
  il file.
- Il picotool compilato con l'SDK non ha la USB: si usa il trucco dei 1200 baud.
- Capire il motivo dell'avvio: POWMAN CHIP_RESET con HAD_POR/HAD_BOR = accensione vera (sull'AV-BOARD la
  sigla d'avvio suona solo lì, non dopo un caricamento del firmware o un reset dal pin RUN).

### USB seriale (CDC) – due trappole trovate sul pezzo vero
1. Con i valori dell'SDK la ricezione arriva a ~**64 KB/s** (buffer da 64 byte, servizio USB ogni 1 ms).
   Con `CFG_TUD_CDC_EP_BUFSIZE=512`, `CFG_TUD_CDC_RX_BUFSIZE=4096`, `PICO_STDIO_USB_TASK_INTERVAL_US=200`
   si arriva a ~**800 KB/s** (misurato).
2. Lato Windows: la scrittura sincrona con attesa breve riceve l'errore 121 (ERROR_SEM_TIMEOUT, 0 byte
   scritti) e il programma crede il Pico staccato. Soluzione: scrittura e lettura **asincrone** (overlapped).
- Il flusso dal PC porta il tempo: ogni messaggio veniva applicato sul suo campione, con una riserva di
  ~40 ms; banda da tenere bassa (non spedire ciò che non cambia nulla: da 1,2 MB/s a 46 KB/s).
- Per un sintetizzatore la USB del Pico può fare anche da **USB-MIDI** (TinyUSB è già nell'SDK): da
  valutare in fase 0, mai provato nel PPS3.

---

## 2. L'uscita audio: PWM + sigma-delta + DMA (funziona, misurata)

File: `riferimenti/da_pps3/uscita/audio.cpp`, `pwm_audio.cpp` (+ `.h`).

- Pin **GP21**, canale B di una slice PWM (sull'AV-BOARD il canale A, GP20, era usato dalla PIO per la VGA:
  si scrive comunque il registro CC intero, spostando il valore di 16 bit per il canale B).
- Frequenza di campionamento **49 716 Hz** (= 3 579 545 / 72, il ritmo del YM3812); vera: ~49 723 Hz.
- **4 periodi PWM per campione**: a 252 MHz il contatore ha TOP + 1 = 1267 → ~10,3 bit per periodo.
  Portante del PWM **198,9 kHz calcolata, 198,8 kHz misurata**.
- **Sigma-delta del primo ordine**: il resto della quantizzazione passa al periodo dopo; la media dei 4
  periodi segue il campione con 1/4 di livello di precisione, l'errore è spinto in alto dove il filtro lo toglie.
- Escursione PWM **dal 10% al 90%**: dopo il filtro il segnale sta tra ~0,3 e ~2,7 V, dentro i limiti
  dell'LM358 a 5 V.
- **DMA a ping-pong**: due blocchi da 256 campioni (latenza 5–10 ms); un canale suona, l'altro aspetta,
  l'interrupt segna libero il blocco finito; il core 0 riempie quello libero. Se non lo riempie in tempo il DMA
  ripete il blocco vecchio e si conta un **blocco mancato** (`audio_buchi`): è IL numero da guardare.
- Limiti per un sintetizzatore: ~10 bit "veri" + sigma-delta è buono per i chip a 8 bit, ma per un
  sintetizzatore di qualità si può volere di più (DAC I2S esterno, più periodi PWM, sigma-delta di ordine
  superiore, due PWM sommati). Vedi `idee_iniziali.md`.

### Il filtro analogico (prototipo.md, montato e funzionante il 16/12/2026)
```
 GP21 - 220R - A - 2,7k - B - 2,7k - P -> LM358 pin 3 (IN1+)
              |          |          |
            2,2k 22nF    4,7nF      2,2nF        pin 2 (IN1-) collegato al pin 1 (OUT1): inseguitore
              |  |      (verso OUT) |
             GND GND               GND           OUT1 - 1k - GND ; OUT1 - 10uF(+) - trimmer 10k - uscita
```
- Primo polo RC + **Sallen-Key a guadagno 1** (2,7 k / 2,7 k, 4,7 nF verso l'uscita, 2,2 nF a massa):
  −3 dB a 15,9 kHz, −57 dB sulla portante (calcolato).
- **1 kΩ dall'uscita a massa**: l'uscita dell'LM358 deve sempre fornire corrente, mai assorbirne (niente
  distorsione di incrocio). LM358 alimentato a 5 V (VBUS/VSYS), 100 nF vicino al pin 8.
- Seconda metà dell'LM358 inutilizzata: pin 5 a GND, pin 6 al pin 7.
- Sulla AV-BOARD l'uscita è un partitore 470 Ω / 1 kΩ: livello di **linea** (~1,6 V picco-picco al massimo).
  In cuffia (32 Ω) si sente poco: per le cuffie serve un vero stadio per cuffie.
- Limite di fondo: banda fino a ~16 kHz, LM358 lento (0,3 V/µs). Per un sintetizzatore si vorrà 20 kHz e meno
  rumore → altro operazionale o un DAC esterno.

### Errori fatti montando l'audio sulla breadboard (16/12/2026) – da non ripetere
1. Pin 4 dell'LM358 senza massa.
2. Una resistenza al posto di un condensatore del Sallen-Key → nodo B a 2,3 V, uscita a 3,14 V (saturata).
   Controllo utile: con il silenzio (PWM al 50%) A, B, pin 3 e pin 1 devono stare tutti a ~1,4 V.
3. Due resistenze che si toccavano → volume variabile e "massa strana" con le casse.
- Per provare l'uscita senza musica: tono di prova **onda quadra 994 Hz a ±26 000** (~0,9 V AC al pin 1),
  beep forte. Un solo canale FM a volume normale (rms 725 su 32 768) è quasi inudibile: **il guadagno della
  miscela conta**, va pensato fin dall'inizio (volume generale, nessuna saturazione).

---

## 3. Quanto calcola un Pico 2 – misure vere (core 0, 252 MHz, un secondo di suono a 49 716 Hz)

| Generatore | Core 0 | Note |
|---|---|---|
| YM3812 (OPL2, 9 canali FM a 2 operatori, 18 operatori) | **48,6%** | opl2.cpp, regole di ymfm |
| YM2413 (OPLL, 9 canali, 18 operatori) prima | 82,5% | opll.cpp, regole di emu2413 |
| YM2413 **dopo l'ottimizzazione** | **47,9%** | campioni identici al bit |
| AY-3-8910 (3 toni + rumore + inviluppo) | 16,6% | |
| SCC Konami (5 canali a tabella d'onda 32 campioni) | 9,7% | |
| YM2413 + AY + SCC insieme | 74,2% | + USB e collegamento: nessun blocco mancato |

Ordine di grandezza (stima, da verificare): **~2,5–2,7% di core per operatore FM** a ~50 kHz, cioè
~35 operatori per core al massimo teorico; con 2 core e un margine sano ~40–50 operatori, cioè 20+ voci FM a
2 operatori, oppure ~10 a 4 operatori. Più Pico = più voci (vedi idee).

### Come si è ottimizzato il YM2413 (82,5% → 47,9%) senza cambiare un campione
- Ricalcolare voce, incremento di fase, maschere e passi dell'inviluppo **solo quando si scrive un registro**
  (in `applica()`), non a ogni campione.
- Campi dell'operatore a **32 bit** (gli `uint8_t` costringono il compilatore a rileggere/estendere).
- Rumore avanzato 8 passi alla volta; tremolo ricalcolato solo quando cambia.
- Prova: `prova_opll_veloce.cpp` confronta 32 milioni di campioni con la copia congelata (misura, percussioni,
  strumento utente, 150 sequenze casuali) e trova 3 guasti inseriti apposta.

### Altre misure utili
- Il core 1 disegnava la VGA (una coppia di righe in ≤ 52 µs su 63,5): con due core si può dedicare un core
  intero all'audio e l'altro a interfaccia/MIDI/schermo, oppure dividere le voci.
- Operazioni lunghe (decine di ms) vanno fatte **a fette** (0,5 ms) per non svuotare la riserva dell'audio.
- Stato condiviso tra i core: spinlock attorno alle modifiche (sul PC le stesse funzioni sono vuote).

---

## 4. Il metodo che ha funzionato

1. **Codice portabile** per tutta la parte di calcolo (generatori, sigma-delta, miscela): compila sul PC con
   g++ di MSYS2 e sul Pico con l'SDK. Sul Pico si aggiunge solo l'hardware (PWM, DMA, USB, pin).
2. **Tabelle costanti** generate da Python (`genera_tabelle_fm.py` → `opl2_tab.h`, `opll_tab.h`): seno,
   esponenziale, scale, tremolo/vibrato. Il generatore si ferma se un valore arrotondato cade a meno di 1e-6 da
   mezzo (arrotondamenti ambigui = risultati diversi tra macchine).
3. **Ascolto sul PC prima del Pico**: lo stesso codice scrive un WAV (`sigla_wav.sh` faceva l'anteprima della
   sigla d'avvio). Si decide "suona bene?" a orecchio dell'utente (il traduttore YM2413→YM3812 è stato
   scartato dopo l'ascolto, anche se le misure erano buone).
4. **Prove con mutazioni**: ogni prova viene controllata inserendo guasti apposta; se non li trova, la prova è
   sbagliata (è successo: una prova "passava" senza provare niente).
5. **Misure sul pezzo vero** con un tasto del firmware (sull'AV-BOARD: `b` tempi, `i` contatori e stato,
   `s`/`t` suoni di prova). Fin dal primo firmware: comandi da seriale per misurare.
6. Il **diario** a ogni sessione (cosa fatto, cosa da sapere, prossimi passi): ha permesso di riprendere dopo
   le ferie senza perdere nulla.

---

## 5. Cosa si può riusare subito

- `riferimenti/da_pps3/chip/`: AY-3-8910, SCC, YM2413 (OPLL, 15 strumenti + percussioni), YM3812 (OPL2), con
  le tabelle. Un Pico con questi file è già un "modulo sonoro" stile anni '80; il YM2413 ottimizzato è il punto
  di partenza per un motore FM a voci.
- `ricampiona.h`: dal ritmo dei chip (49 716 Hz) ai 44 100 Hz del PC.
- `riferimenti/da_pps3/uscita/`: uscita PWM + DMA + sigma-delta (pronta), CMakeLists con le opzioni USB veloci
  e copy_to_ram, `compila.sh` con i percorsi degli strumenti.
- Schema del filtro con l'LM358 (par. 2): funziona, è il "piano B" economico.
