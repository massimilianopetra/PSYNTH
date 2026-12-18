# Libro (nostri banchi 1-7) contro i 56 preset di Hera (17/12/2026)

Confronto campo per campo (cursori 0-10, interruttori, chorus, forme): 1288 valori, **36 diversi**
(scarto > 1,1 tacche). Formato: campo libro/Hera.

| suono | differenze |
|---|---|
| 12 Strings 2 | vcf_freq 5.1/7.0; vcf_res 6.0/0.0; env_d 4.2/0.0; env_r 8.6/4.5 |
| 15 Organ 2 | vcf_env 0.0/4.0 |
| 21 Piano 1 | lfo_delay 1.5/3.0; trig AUTO/MAN |
| 23 Celesta | vcf_freq 1.0/3.5; env_r 8.6/5.5; chorus I/OFF; hpf 0.0/3.5 |
| 33 Clavichord 1 | dco_lfo 0.0/4.0; dco_pwm 5.1/8.0 |
| 34 Clavichord 2 | dco_pwm 5.1/8.0; lfo_rate 5.9/1.0; lfo_delay 8.1/0.0; hpf 1.0/3.5 |
| 38 Glockenspiel | vcf_freq 5.9/4.5; hpf 1.0/3.5 |
| 47 Oboe | vca_level 7.1/10.0; hpf 3.6/10.0 |
| 66 Space Sound 1 | env_d 5.2/8.0 |
| HPF di 25 26 27 37 41 45 46 48 51 55 71 72 73 74 | libro 1.0-2.0 (o 3.6), Hera 3.5 (o 6.5 / 10) |

Riguardando i disegni del libro, i valori letti sono quelli disegnati: le differenze vengono da Hera.
Unico punto aperto: l'**HPF** del Juno ha 4 scatti (0-3); il libro lo disegna su tacche 0-10 e noi
arrotondiamo `round(v/10*3)` (1.0 -> 0 = spento), Hera invece lo legge come scatto 1.

Il **22 Piano 2** e' identico in tutti i campi (A 0, D 7.6, S 0, R 3.6).
