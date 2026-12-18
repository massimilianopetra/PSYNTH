# Suoni di fabbrica: libro (nostri banchi 1-7) contro ultramaster_kr106 (17/12/2026)

Riferimento scelto dall'utente il 17/12/2026: github.com/kayrockscreenprinting/ultramaster_kr106 (GPL-3.0,
commit bc15cae), al posto di Hera. Solo da leggere: se ne prendono i dati, il codice si scrive da zero.

Il KR-106 ha due fonti per i 56 suoni del Juno-60:
- `tools/juno60_patch_data.csv`: valori 0-10 del manuale (stessa fonte del nostro libro);
- `tools/juno60_group1.csv`: **dump del nastro di un Juno-60 vero** (byte 0-255 letti dalla CPU). Il plugin usa
  QUESTI (Source/KR106_Presets_JUCE.h: byte / 2 = 0-127).

## Libro contro manuale (scarto > 0,6 tacche): 111 su 1400 valori
- errore sistematico del nostro lettore dei disegni: le tacche 3 e 2 lette 3.6 e 2.6 (decine di casi);
- qualche lettura sbagliata: 12 Strings 2 (FREQ, RES, D, R), 15 Organ 2 (ENV 0 invece di 4),
  33/34 Clavichord (PWM 5.1 invece di 8, DCO LFO 0 invece di 4), 34 (LFO 5.9/8.1 invece di 1/0), 66 D;
- CHORUS: dove libro e manuale non coincidono, il nastro da' ragione al libro (14, 15, 17, 18, 24...: I).

## Nastro contro manuale
I cursori "lineari" (FREQ, RES, ENV, KYBD, PWM, livelli) coincidono entro mezza tacca. I cursori dei TEMPI
no: il byte salvato non e' la posizione disegnata (scala della CPU). Esempi costanti:
D 3 -> 5.3, D 4 -> 6.2, D 6 -> 7.5; R 2.5 -> 4.5-5.0; A 2.5 -> 4.4; LFO RATE 6 -> 3.6-4.7, 5 -> 2.9;
LFO DELAY 6 -> 8.3. Le curve del KR-106 (modo Juno-6/60) sono tarate su questi byte.

## HPF
Il nastro conferma che il libro disegna le posizioni 0-3 sulle prime tacche, ma con il KR-106:
posizione 0 = bassi rinforzati (+10 dB sotto 150 Hz), 1 = piatto, 2 = 240 Hz, 3 = 720 Hz (un polo).
