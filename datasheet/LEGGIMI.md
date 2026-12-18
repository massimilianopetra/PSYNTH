# Datasheet e fonti di PSYNTH

Copie locali dei datasheet consultati (regola: pinout mai a memoria). Aggiungere qui ogni datasheet nuovo.
Le prime voci vengono dal PPS3 (copiate il 16/12/2026, descrizioni originali: "scheda video" = AV-BOARD).

| File | Uso | Contenuto e pagine utili | Fonte (data) |
|---|---|---|---|
| RP2350.pdf | scheda video: Pico 2 | Raspberry Pi RP2350 Datasheet, par. 14.8.2 Table 1673-1674 (GPIO0-25 "FT": fino a 5,5 V con IOVDD a 3,3 V), errata RP2350-E9; par. 14.9 VOH >= 2,62 V alla corrente impostata (2-12 mA), 100 mA massimi su tutti i GPIO; funzioni: GP20/21 = PWM2 A/B, GP26/27/28 = SPI1 SCK/TX/RX | datasheets.raspberrypi.com/rp2350/rp2350-datasheet.pdf (16/11/2026) |
| Pico2.pdf | scheda video: Pico 2 | Raspberry Pi Pico 2 Datasheet, Figure 2 (piedinatura: pin fisici dei GP, letta il 18/11/2026), par. 5.2 (GP26-28 non tolleranti a 5 V), alimentazione VSYS con Schottky, 3V3 max 300 mA | datasheets.raspberrypi.com/pico/pico-2-datasheet.pdf (16/11/2026) |
| AY-3-8910.pdf | scheda video: suono emulato (AY-3-8910) | General Instrument, pagine 5-19/5-24 del catalogo (scansione, registri numerati in OTTALE: R10 = 8): tono clock/(16 TP), rumore clock/(16 NP), inviluppo 256 EP/clock per rampa, forme Fig. 1, D/A logaritmico Fig. 3 | map.grauw.nl/resources/sound/generalinstrument_ay-3-8910.pdf (16/11/2026) |
| LM358.pdf | scheda video: filtro e buffer audio | TI SLOS068AB (ott. 2024): uscita fino a V+ - 1,35/1,5 V, ingresso fino a V+ - 1,5 V (V+ - 2 V in temperatura), vicino a 0 V assorbe 12-30 uA, PDIP-8: 1 OUT1, 2 IN1-, 3 IN1+, 4 V-, 5 IN2+, 6 IN2-, 7 OUT2, 8 V+ | ti.com/lit/ds/symlink/lm358.pdf (16/11/2026) |
| YM2413.pdf | FM YM2413 (OPLL) | Yamaha YM2413 application manual (copiato dal PPS3; regole interne in emu2413) | copia da PPS3/datasheet (16/12/2026) |
| YM3812.pdf | FM YM3812 (OPL2) | Yamaha YM3812 (copiato dal PPS3; regole interne in ymfm) | copia da PPS3/datasheet (16/12/2026) |
| ../resource/Roland Juno-60 Service Notes ( HI-RES ).pdf | riferimento del motore (stile Juno) | Roland Juno-60 Service Notes, 1a ed., 10/04/1983: 28 scansioni (alcune capovolte, ordine sparso). Specifiche (A 1 ms-3 s, D/R 2 ms-12 s, LFO 0,3-20 Hz, ritardo 0-1,5 s); descrizione dei circuiti pp. 14-15 (PWM 50-97%, Fig. 4 tensioni del VCF); tarature pp. 22-24 con la Tab. 6 dei suoni di prova 81-98 (VCF: FREQ 3 RES 10 KYBD 0 -> 248 Hz 4 Vp-p; KYBD 10: C4 248 Hz, C6 992 Hz; LFO 10 -> 40-50 Hz / 4-5 kHz; ENV 10 da FREQ 0 -> ~30 kHz; PWM 95%); schema della scheda CPU p. 9 (VCF IR3109 con risonanza tramite OTA BA662, VCA BA662, ADSR IR3R01). Messo in `resource/` dall'utente | dato dall'utente (18/12/2026) |

Sorgenti di terzi (solo consultazione) in `../riferimenti/licenze_terzi/`:

| File | Uso | Contenuto e pagine utili | Fonte (data) |
|---|---|---|---|
| YM2413_emu2413_emu2413.c/.h, _LICENSE, _README.md | scheda video: FM YM2413 (OPLL) emulato | Yamaha ha pubblicato solo il manuale applicativo: regole interne dal sorgente di emu2413 v1.6.3 di M. Okazaki (licenza MIT, intestazione conservata), basato sulle note di andete (smspower.org) e sui dati di Nuke.YKT: 15 strumenti in ROM + percussioni, log-seno 1024 / esponenziale 256, inviluppo a 7 bit (0,375 dB), passi degli inviluppi, tremolo (210 passi) e vibrato, rumore a 23 bit, un campione ogni 72 clock | raw.githubusercontent.com/digital-sound-antiques/emu2413/master/ (16/11/2026) |
| YM3812_ymfm_*.h/.ipp/.cpp, _LICENSE, _README.md | scheda video: FM YM3812 (OPL2) emulato, anche nel modo YM2413 | Yamaha non ha pubblicato i dettagli interni: regole dal sorgente di ymfm di A. Giles, la copia dentro MAME (3rdparty/ymfm, licenza BSD-3, intestazione conservata): tabelle log-seno e esponenziale (uguali al bit a quelle calcolate con le formule), inviluppo a 10 bit con PASSI_EG, KSL, moltiplicatore, LFO AM 210x64 e PM 8192 passi, rumore a 23 bit, percussioni (fasi di charleston, rullante, piatto), modulatore in ritardo di un campione, timer 1 (4 campioni) e 2 (16 campioni), stato | 0x06, DAC YM3014 (mantissa 10 bit) | raw.githubusercontent.com/mamedev/mame/master/3rdparty/ymfm/ (17/11/2026) |
