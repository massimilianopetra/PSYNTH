"""
genera_tabelle.py - tabelle COSTANTI del motore di PSYNTH: scrive ../firmware/motore/tabelle.h

Regola del progetto (dal PPS3): il motore usa solo interi e tabelle costanti nel sorgente, uguali sul PC e
sul Pico. Esponenziali, tangenti e logaritmi si calcolano qui una volta sola; il programma non usa mai
exp/pow/tan, che su librerie diverse potrebbero arrotondare in modo diverso. Per ogni valore arrotondato si
controlla che la parte frazionaria non sia troppo vicina a 0,5 (risultato indipendente dalla libreria).

Unità usate dal motore (le stesse scritte come commento nel file generato):
  - frequenza di campionamento 48 000 Hz;
  - altezza ("passo") in 1/256 di semitono: nota MIDI n = n * 256 (la 69 = 440 Hz);
  - fase degli oscillatori e degli LFO a 32 bit: un giro = 2^32;
  - livelli dell'inviluppo in Q30 (1,0 = 2^30), coefficienti in Q31.

Si lancia dalla cartella strumenti:
    "/c/Program Files/KiCad/10.0/bin/python.exe" -I genera_tabelle.py
"""

import math
import os
import sys

QUI = os.path.dirname(os.path.abspath(__file__))
USCITA = os.path.join(QUI, "..", "firmware", "motore", "tabelle.h")

FC = 48000					# frequenza di campionamento
MARGINE = 1e-6				# distanza minima della parte frazionaria da 0,5
vicini = []


def arrotonda(v, nome):
	"""Come lround() del C per valori positivi (meta' verso l'alto), con il controllo del margine."""
	f = v - math.floor(v)
	if abs(f - 0.5) < MARGINE:
		vicini.append("%s = %.12f" % (nome, v))
	return int(math.floor(v + 0.5))


def tabella(nome_c, tipo, valori, commento, per_riga=8):
	righe = ["// " + r for r in commento.split("\n")]
	righe.append("static const %s %s[%d] = {" % (tipo, nome_c, len(valori)))
	for i in range(0, len(valori), per_riga):
		righe.append("\t" + ", ".join(str(x) for x in valori[i:i + per_riga]) + ",")
	righe.append("};")
	return "\n".join(righe) + "\n"


def freq_nota(n):
	"""Frequenza della nota MIDI n (anche frazionaria), accordatura La = 440 Hz."""
	return 440.0 * 2.0 ** ((n - 69) / 12.0)


def tempo(v, t_min, t_max):
	"""Valore di manopola 0-127 -> tempo, in scala esponenziale da t_min a t_max."""
	return t_min * (t_max / t_min) ** (v / 127.0)


# ------------------------------------------------------------------ altezza -> incremento di fase
# Una sola ottava, la piu' alta (note 120-131,996), in 1/256 di semitono: 12 * 256 = 3072 valori.
# Le ottave sotto si ottengono spostando a destra: incremento = fase_ottava[p % 3072] >> (10 - p / 3072),
# per p da 0 (nota 0) a 132 * 256 - 1. Il valore massimo (~16,7 kHz) sta in 32 bit senza segno.
NOTA_ALTA = 120
fase_ottava = []
for i in range(12 * 256):
	inc = freq_nota(NOTA_ALTA + i / 256.0) * 2.0 ** 32 / FC
	fase_ottava.append(arrotonda(inc, "fase_ottava[%d]" % i))
assert fase_ottava[-1] < 2 ** 32

# ------------------------------------------------------------------ curve dei cursori (come il KR-106)
# Dal 17/12/2026 (decisione dell'utente) il riferimento e' ultramaster_kr106 (github.com/kayrockscreenprinting/
# ultramaster_kr106, GPL-3.0), modo Juno-60, che ha curve misurate su strumenti veri o ricavate dai circuiti:
# se ne prendono SOLO i numeri e le formule; il codice e' nostro. Cursore v = 0-127 -> s = v / 127.
# I suoni di fabbrica sono i byte del nastro di un Juno-60 (strumenti/libro_juno/nastro_a_json.py).
def coeff(tau, nome):
	return arrotonda((1.0 - math.exp(-1.0 / (tau * FC))) * 2.0 ** 31, nome)


# ------------------------------------------------------------------ inviluppo ADSR (IR3R01 del Juno-60)
# Ogni campione: livello += ((int64_t)(bersaglio - livello) * k) >> 31  (curva RC), k = 1 - e^(-1 / (tau * FC)).
# Tarato sulle registrazioni del Juno-60 vero (resource/juno60_registrazioni/Envelope, strumenti/misura_juno,
# 18/12/2026), con il VCA lineare (decisione dell'utente: con la curva del KR-106 le code erano troppo corte):
# - Attacco: punta a 1,76 e si ferma a 1,0. Costanti di tempo alle tacche 0 / 2,5 / 5 / 7,5 / 10, interpolate
#   in log: picco a 1 ms (manuale), 0,035 / 0,213 / 0,650 / 3,274 s (Juno: 0,036 / 0,213 / 0,649 / 3,256).
# - Decadimento e rilascio: la STESSA curva (nel Juno il decadimento con S = 0 e il rilascio da S = 10 hanno
#   gli stessi tempi). Decadimento verso il sostegno (con S = 0 verso -0,01 come il rilascio), rilascio verso
#   -0,01; la nota finisce sotto 1e-5 (-100 dB). Tempi da -1 dB a -6 / -20 / -40 dB entro il 5% del Juno.
ATT_TAU = [0.001191, 0.04180, 0.25375, 0.77400, 3.89887]		# secondi, tacche 0 / 2,5 / 5 / 7,5 / 10
CALO_TAU = [0.00095, 0.02707, 0.28171, 1.09696, 4.94264]		# secondi, tacche 0 / 2,5 / 5 / 7,5 / 10


def cinque(v, p):
	"""Cursore 0-127 -> valore, interpolando in log fra 5 punti misurati alle tacche 0, 2,5, 5, 7,5, 10."""
	x = v / 127.0 * 4
	k = min(int(x), 3)
	return math.exp(math.log(p[k]) + (x - k) * (math.log(p[k + 1]) - math.log(p[k])))


env_attacco = [coeff(cinque(v, ATT_TAU), "env_attacco[%d]" % v) for v in range(128)]
env_calo = [coeff(cinque(v, CALO_TAU), "env_calo[%d]" % v) for v in range(128)]
ENV_PICCO = 1.76
ENV_FONDO = -0.01
ENV_FINE = 1e-5

# Sostegno: livello = (S / 10) ^ 1,2. Nel Juno a S = 5 il volume e' -7,2 dB (0,437) e con il VCA lineare
# (S / 10) ^ 1,2 = 0,435 lo rimette a posto senza toccare S = 0 e S = 10 (scelta dell'utente, 18/12/2026).
# S = 0: il decadimento punta a -0,01 come il rilascio (ENV_FONDO).
SOST_ESP = 1.2
env_sostegno = [-arrotonda(-ENV_FONDO * 2 ** 30, "env_sostegno[0]") if v == 0 else
				arrotonda((v / 127.0) ** SOST_ESP * 2 ** 30, "env_sostegno[%d]" % v) for v in range(128)]
# il sostegno dell'inviluppo del FILTRO ha la sua curva (SOST_F_ESP, vedi VCF ENV piu' sotto): riempita dopo

# VCA: lineare (il guadagno e' il livello dell'inviluppo, voce.h). La curva del KR-106 (BA662 comandato da un
# transistore) e' stata tolta il 18/12/2026: con quella le code di decadimento e rilascio del Juno vero non
# tornavano (errore 0,72 contro 0,32 sui tempi misurati).

# ------------------------------------------------------------------ LFO
# Misure sul Juno-60 vero (resource/.../LFO, misura_juno/misura_lfo.py, 18/12/2026; prima: circuito del KR-106).
# Velocita': 2,1 -> 1,057 Hz e 2,5 -> 0,841 (cursori messi a mano, si contraddicono: si usa la media in log,
# 0,943 Hz a 2,3), 5 -> 3,42, 7,5 -> 11,67, 10 -> 22,07 Hz; a 0 la registrazione non si misura (l'LFO e' piu'
# lento di un giro in 2 s): 0,3 Hz delle Service Notes, dove arriva anche la retta dei punti misurati.
# In mezzo: interpolazione in scala logaritmica.
LFO_TACCHE = [0.0, 2.3, 5.0, 7.5, 10.0]
LFO_HZ = [0.3, 0.943, 3.42, 11.67, 22.07]
# Ritardo: l'LFO resta MUTO, poi l'ampiezza sale in linea retta fino al pieno (Juno-60: tacche 0 / 2,5 / 5 /
# 7,5 / 10 = muto per 0 / 0,04 / 0,41 / 1,0 / 2,52 s, salita in 0 / 0,05 / 0,20 / 0,62 / 1,40 s; in mezzo
# linea retta). Riparte alla prima nota dopo che tutti i tasti erano rilasciati. L'LFO si aggiorna una volta
# per blocco di 16 campioni: lfo_attesa = blocchi muti, lfo_salita = passo Q30 per blocco (per eccesso: al
# pieno ci arriva esattamente; 0 secondi = pieno al primo blocco).
RITARDO_MUTO = [0.0, 0.04, 0.41, 1.00, 2.52]
RITARDO_SALITA = [0.0, 0.05, 0.20, 0.62, 1.40]
BLOCCO = 16


def per_punti(t, tacche, valori, logaritmico=False):
	"""Tacca 0-10 -> valore, in linea retta (o in scala logaritmica) fra i punti misurati."""
	k = 0
	while k < len(tacche) - 2 and t > tacche[k + 1]: k += 1
	f = (t - tacche[k]) / (tacche[k + 1] - tacche[k])
	if logaritmico:
		return math.exp(math.log(valori[k]) + f * (math.log(valori[k + 1]) - math.log(valori[k])))
	return valori[k] + f * (valori[k + 1] - valori[k])


CINQUE = [0.0, 2.5, 5.0, 7.5, 10.0]
def lfo_hz(v): return per_punti(v * 10 / 127.0, LFO_TACCHE, LFO_HZ, True)
def ritardo_muto(v): return per_punti(v * 10 / 127.0, CINQUE, RITARDO_MUTO)
def ritardo_salita(v): return per_punti(v * 10 / 127.0, CINQUE, RITARDO_SALITA)


lfo_fase = [arrotonda(lfo_hz(v) * 2.0 ** 32 / FC, "lfo_fase[%d]" % v) for v in range(128)]
lfo_attesa = [arrotonda(ritardo_muto(v) * FC / BLOCCO, "lfo_attesa[%d]" % v) for v in range(128)]
lfo_salita = [2 ** 30 if ritardo_salita(v) * FC / BLOCCO <= 1 else
			  math.ceil((2.0 ** 30) / (ritardo_salita(v) * FC / BLOCCO)) for v in range(128)]

# ------------------------------------------------------------------ profondita' delle modulazioni
# DCO LFO (vibrato): semitoni di picco misurati sul Juno-60 vero alle tacche 0 / 2,5 / 5 / 7,5 / 10 (18/12/2026;
# 5 uguale in due registrazioni, 10 in sei), in linea retta fra i punti. Prima: 11 punti del KR-106 (5 = 0,41).
VIBRATO_PUNTI = [0.0, 0.27, 0.93, 1.17, 2.21]
vibrato_prof = [arrotonda(per_punti(v * 10 / 127.0, CINQUE, VIBRATO_PUNTI) * 256, "vibrato_prof[%d]" % v) for v in range(128)]
# VCF LFO: ottave di picco misurate sul Juno-60 vero (stessa misura sul nostro per togliere l'errore della misura)
# 0,35 / 1,29 / 2,58 alle tacche 2,5 / 5 / 7,5; a 10 +-3,3 ottave delle Service Notes (suono di prova 87; la
# misura li' non e' sicura). In semitoni, in linea retta fra i punti; tabella in 1/256 di semitono.
LFO_FILTRO_PUNTI = [0.0, 4.2, 15.5, 31.0, 39.6]
lfo_filtro_prof = [arrotonda(per_punti(v * 10 / 127.0, CINQUE, LFO_FILTRO_PUNTI) * 256, "lfo_filtro_prof[%d]" % v) for v in range(128)]
# Cursore FREQ (spiegato piu' sotto, "taglio del filtro"): servono gia' qui per la scala dell'inviluppo.
# Curva del cursore FREQ: taglio = C (A 2^(k tacca) + B). A, B, k dai tre punti misurati sul Juno di pendragon
# (Filter/VCF, LPF=0 / 2,5 / 5: 12 / 63,1 / 1290,4 Hz; a 0 la fondamentale di A1 esce a -54 dB e la seconda a
# -74 dB: filtro a 4 poli con taglio ~12 Hz, non 3,1 della retta: il fondo del cursore e' schiacciato). C porta
# la tacca 3 a 248 Hz come la taratura Roland (Service Notes, par. 8-2, suono di prova 84; 18/12/2026).
# Il fondo schiacciato si sente in BRASS (FREQ 0) e PIANO 1 (FREQ 1): con la retta erano ~1,5 ottave chiusi.
FREQ_HZ_0P, FREQ_HZ_25, FREQ_HZ_5 = 12.0, 63.1, 1290.4
_u = (FREQ_HZ_5 - FREQ_HZ_0P) / (FREQ_HZ_25 - FREQ_HZ_0P) - 1.0		# u = 2^(2,5 k)
FREQ_A = (FREQ_HZ_25 - FREQ_HZ_0P) / (_u - 1.0)
FREQ_B = FREQ_HZ_0P - FREQ_A
FREQ_K = math.log2(_u) / 2.5
FREQ_HZ_3 = 248.0
FREQ_C = FREQ_HZ_3 / (FREQ_A * 2 ** (3.0 * FREQ_K) + FREQ_B)
def freq_hz(tacca): return FREQ_C * (FREQ_A * 2 ** (FREQ_K * tacca) + FREQ_B)
# VCF ENV (Juno-60 misurato, strumenti/misura_juno/misura_filtro.py --tempo, 18/12/2026): nel sostegno con
# S = 5 il taglio sale di 2,957 ottave con ENV 5 (da FREQ 2,5 e da FREQ 5, uguale) e di 6,551 con ENV 10.
# Fra ENV 5 e ENV 10: ottave = INV_OTT_10 (v/127)^p (p dai due punti del sostegno).
# Invertito: lineare, 11,2 ottave al massimo (e^7,766), non misurato di nuovo (una sola prova leggibile).
# Taratura (18/12/2026): Service Notes par. 8-9 (suono di prova 93: FREQ 0, ENV 10, S 10 -> ~30 kHz): a
# inviluppo pieno ENV 10 sposta il taglio di log2(30000 / taglio a FREQ 0) = ~12,1 ottave, non 14,9. Per
# tenere anche le misure del sostegno (6,551 ottave a S 5) il filtro vede S 5 come ~0,65 del pieno (il volume
# come 0,44; lo stesso 0,66 si leggeva nel tempo sulle registrazioni): sostegno del filtro (S / 127) ^ SOST_F_ESP,
# tabella env_sostegno_filtro. Picco piu' basso, sostegno piu' aperto (PIANO 1 e BRASS del Juno restano chiari).
FREQ_HZ_0 = freq_hz(0.0)
INV_OTT_10 = math.log2(30000.0 / FREQ_HZ_0)
ENV_S5 = 6.551 / INV_OTT_10
SOST_F_ESP = math.log(ENV_S5) / math.log(64 / 127.0)
INV_OTT_5 = 2.957 / ENV_S5
INV_ESP = math.log(INV_OTT_10 / INV_OTT_5) / math.log(127 / 64.0)
inv_filtro_prof = [arrotonda(INV_OTT_10 * (v / 127.0) ** INV_ESP * 12 * 256, "inv_filtro_prof[%d]" % v) for v in range(128)]
env_sostegno_filtro = [-arrotonda(-ENV_FONDO * 2 ** 30, "env_sostegno_filtro[0]") if v == 0 else
					   arrotonda((v / 127.0) ** SOST_F_ESP * 2 ** 30, "env_sostegno_filtro[%d]" % v) for v in range(128)]
INV_FILTRO_MAX_INVERSO = arrotonda(7.766 / math.log(2) * 12 * 256, "INV_FILTRO_MAX_INVERSO")

# ------------------------------------------------------------------ impulso, sub-oscillatore e rumore
# Misurati sulle registrazioni del Juno-60 vero (resource/juno60_registrazioni/DCO, 18/12/2026, con
# strumenti/misura_juno). Livelli in 1/128 dell'ampiezza del dente di sega (= quella dell'impulso: nella
# registrazione "Pse+Saw" i due sono uguali entro 0,4 dB).
#
# PWM manuale: larghezza della parte stretta dell'impulso alle tacche 0 / 2,5 / 5 / 7,5 / 10, ricavata dalle
# armoniche (49,4 / 44,95 / 30,65 / 17,40 / 5,40 %; la tacca 0 si tiene al 50% esatto), interpolata in linea
# retta. Tabella = riduzione della fase dal 50%: larghezza = 2^31 - pwm_riduzione[v] (giro = 2^32).
PWM_PUNTI = [0.5, 0.4495, 0.3065, 0.1740, 0.0540]


def pwm_larghezza(v):
	x = v / 127.0 * 4
	k = min(int(x), 3)
	return PWM_PUNTI[k] + (x - k) * (PWM_PUNTI[k + 1] - PWM_PUNTI[k])


pwm_riduzione = [arrotonda((0.5 - pwm_larghezza(v)) * 2.0 ** 32, "pwm_riduzione[%d]" % v) for v in range(128)]

# Sub: ampiezza della fondamentale rispetto alla quadra: tacca 10 = 0,950, tacca 5 = 0,433. Fra i due punti
# misurati (piu' lo 0) una parabola s (A + B s), con A + B = 1 e il valore giusto a meta'.
SUB_MAX = 0.950
SUB_META = 0.433 / SUB_MAX
SUB_A = 4 * SUB_META - 1
SUB_B = 1 - SUB_A
sub_livello = [arrotonda(SUB_MAX * (v / 127.0) * (SUB_A + SUB_B * v / 127.0) * 128, "sub_livello[%d]" % v) for v in range(128)]

# Rumore: forma del cursore quasi lineare con un ginocchio all'11% (transistore + specchio di corrente, curva
# del KR-106: la tacca 5 contro la 10 torna con il Juno entro 0,3 dB),
#   (sqrt((s - 0,112)^2 + 0,0227^2) + s - 0,112) / 2, normalizzata a 1 alla tacca 10.
# Colore: il rumore del Juno e' filtrato (-0,7 / -2,6 / -6,7 / -13,8 dB alle bande di 2 / 4 / 8 / 16 kHz
# rispetto a 1 kHz): qui due passa-basso a un polo in cascata a 6450 Hz (stanno entro 0,6 dB).
# Livello: alla tacca 10 il valore efficace del rumore filtrato e' 0,4064 dell'ampiezza della quadra.
RUMORE_FC = 6450.0
RUMORE_K = arrotonda((1.0 - math.exp(-2 * math.pi * RUMORE_FC / FC)) * 65536, "RUMORE_K")

# Blocco della componente continua all'ingresso del filtro, come il condensatore C5 (10 uF) del Juno-60 (Service
# Notes, schema della scheda CPU): con ~17 kOhm attorno (R14 10K + sorgente R23 10K // 39K // 33K) e' un
# passa-alto a ~1 Hz. Senza, l'impulso non al 50% porta il suo valore medio fino all'uscita (18/12/2026).
# Media mobile a 1 polo con lo stato in Q28 * 2^20: media += (x - media) * K, uscita = x - media.
CONTINUA_HZ = 1.0
CONTINUA_K = arrotonda((1.0 - math.exp(-2 * math.pi * CONTINUA_HZ / FC)) * 2 ** 20, "CONTINUA_K")
RUMORE_RMS = 0.4064


def rumore_forma(v):
	d = v / 127.0 - 0.1120
	return (math.sqrt(d * d + 0.0227 ** 2) + d) * 0.5


# potenza del rumore bianco uniforme (+-1: 1/3) dopo i due poli, dalla risposta all'impulso (Q16 come il motore)
def _potenza_due_poli(k):
	a = b = 0.0
	somma = 0.0
	for n in range(20000):
		x = 1.0 if n == 0 else 0.0
		a += (x - a) * k
		b += (a - b) * k
		somma += b * b
	return somma / 3.0


RUMORE_MAX = RUMORE_RMS / math.sqrt(_potenza_due_poli(RUMORE_K / 65536.0))
rumore_livello = [0] + [arrotonda(rumore_forma(v) / rumore_forma(127) * RUMORE_MAX * 128, "rumore_livello[%d]" % v) for v in range(1, 128)]

# ------------------------------------------------------------------ livello del VCA
# KR-106: LEVEL = da -10 dB a +10 dB, lineare in dB (64 = 0 dB). Qui la stessa curva spostata di 10 dB in
# basso (Q15 non supera 1,0): da -20 dB a 0 dB, guadagno = 0,1 * 10^(v / 127). Q15 (1,0 = 32768).
livello_guadagno = [arrotonda(0.1 * 10.0 ** (v / 127.0) * 32768, "livello_guadagno[%d]" % v) for v in range(128)]

# ------------------------------------------------------------------ taglio del filtro e passa-alto
# Cursore FREQ del Juno-60 misurato sulle registrazioni (Filter/VCF, misura_filtro.py, 18/12/2026): taglio
# di ogni polo 63,1 Hz alla tacca 2,5 e 1290 Hz alla tacca 5 (4,354 ottave in 2,5 tacche, confermate dalle
# prove dell'inviluppo), alla tacca 7,5 tutto aperto (piatto fino a 16 kHz).
#   (curva definitiva: freq_hz() piu' sopra, con il fondo schiacciato e la taratura Roland; tabella taglio_freq)
# Taratura (18/12/2026): la PENDENZA resta quella misurata, il PUNTO viene dalla taratura Roland (Service Notes,
# par. 8-2 e Tab. 6, suono di prova 84: FREQ 3, RES 10, KYBD 0 -> 248 Hz; il 87 con FREQ 3,5 e LFO 10 va da
# 40-50 Hz a 4-5 kHz, centro ~450 Hz: 1,72 ottave per tacca, come la nostra misura). Il Juno di pendragon e'
# ~1,1 ottave piu' chiuso; i brani dei suoni di fabbrica (STRINGS 3, PIANO 1) danno ragione alla taratura.
# (freq_hz e i suoi punti: definiti prima, con l'inviluppo del filtro)
def _passo_hz(hz, nome):
	v = (69 + 12 * math.log2(hz / 440.0)) * 256
	return -arrotonda(-v, nome) if v < 0 else arrotonda(v, nome)
taglio_freq = [_passo_hz(freq_hz(v * 10 / 127.0), "taglio_freq[%d]" % v) for v in range(128)]
# Passa-alto del Juno-60 (condensatori scelti da un CD4051): 0 = piatto, 1-3 un polo. Misurato sulle
# registrazioni (Filter/HPF, misura_filtro.py, 18/12/2026): 252 / 554 / 1171 Hz, un'ottava sopra i 122 / 269 /
# 571 Hz di prima. Con lo stesso metodo il nostro passa-alto legge ~9% sotto il valore impostato (la saturazione
# del filtro cambia di -0,4 dB il livello con il passa-alto acceso): si impostano 276 / 600 / 1256 Hz, che
# misurati danno quelli del Juno.
PASSA_ALTO_HZ = [276.0, 600.0, 1256.0]
PASSA_ALTO = [arrotonda((69 + 12 * math.log2(f / 440.0)) * 256, "PASSA_ALTO %g" % f) for f in PASSA_ALTO_HZ]

# ------------------------------------------------------------------ risonanza
# Cursore RES del Juno-60 misurato (Filter/VCF, LPF 2,5, La 55 Hz; misura_juno): k (anello del filtro a 4 poli,
# 4 = oscilla nel modello lineare) alle tacche 0 / 2,5 / 5 / 7,5 / 10, in linea retta fra i punti. Da 7,5 il Juno
# oscilla da solo agganciato alla nota (fondamentale +6,7 / +8,3 dB, terza armonica che sale): k oltre 4.
# 18/12/2026: ritarati con la saturazione nell'anello (filtro.h: OTA che riceve anche l'ingresso, che con la
# sua saturazione abbassa il k efficace), cercando tacca per tacca il k che da' le armoniche del Juno (prima
# 0 / 0,55 / 3,0 / 4,3 / 5,0).
RIS_PUNTI = [0.0, 0.385, 1.8, 5.16, 7.0]
def ris_k(v):
	x = v / 127.0 * 4
	k = min(int(x), 3)
	return RIS_PUNTI[k] + (x - k) * (RIS_PUNTI[k + 1] - RIS_PUNTI[k])
risonanza_k = [arrotonda(ris_k(v) * 2 ** 28, "risonanza_k[%d]" % v) for v in range(128)]

# ------------------------------------------------------------------ filtro
# Coefficiente G = g / (1 + g), g = tan(pi * fc / Ff), di un passa-basso a un polo "senza ritardo"
# (trapezoidale): i 4 poli del filtro lo usano tutti. Il taglio e' un'altezza come quella delle note
# (stesse unita': 1/256 di semitono), cosi' inviluppo, LFO e tastiera si sommano come nei sintetizzatori
# analogici (convertitore esponenziale). Tabella in passi di 1/8 di semitono (32 unita'), note 0-138
# (8,2 Hz - 23,7 kHz, quasi la meta' di 48 kHz: in cima ogni polo lascia passare tutto, G = 0,98, e il
# filtro e' davvero aperto come quello del Juno-60 dalla tacca 7): il motore interpola linearmente.
# Due versioni: a 48 kHz e a 96 kHz (filtro sovracampionato x2); si sceglie misurando.
NOTA_FILTRO_MAX = 138


def tab_filtro(ff, nome):
	val = []
	for j in range(NOTA_FILTRO_MAX * 8 + 1):
		g = math.tan(math.pi * freq_nota(j / 8.0) / ff)
		val.append(arrotonda(g / (1.0 + g) * 2.0 ** 31, "%s[%d]" % (nome, j)))
	return val


filtro_g48 = tab_filtro(FC, "filtro_g48")
filtro_g96 = tab_filtro(2 * FC, "filtro_g96")

# ------------------------------------------------------------------ saturazione
# tanh(x) per x = 0-4 in passi di 1/64 (Q30), per la saturazione morbida del filtro; simmetrica
# (tanh(-x) = -tanh(x)), interpolata linearmente; oltre 4 vale circa 1.
satura = [arrotonda(math.tanh(i / 64.0) * 2.0 ** 30, "satura[%d]" % i) for i in range(257)]

# ------------------------------------------------------------------ seno
# Un giro di seno in 1024 passi (+1 per interpolare senza controlli), Q30. L'oscillatore interpola
# linearmente: errore massimo ~5e-6 (-106 dB).
seno = [arrotonda(math.sin(2 * math.pi * i / 1024) * 2.0 ** 30 + 2.0 ** 31, "seno[%d]" % i) - 2 ** 31 for i in range(1025)]

# ------------------------------------------------------------------ glide (portamento)
# Una volta per blocco (FC / 16 = 3000 volte al secondo) l'altezza si avvicina alla nota di una frazione
# fissa, come l'inviluppo: altezza += ((nota - altezza) * k) >> 31. Manopola 0 = niente glide (k massimo,
# la nota si raggiunge subito), 1-127 = 99% del percorso in 10 ms - 4 s.
GLIDE_MIN, GLIDE_MAX = 0.010, 4.0
glide_k = [2 ** 31 - 1]
for v in range(1, 128):
	t = GLIDE_MIN * (GLIDE_MAX / GLIDE_MIN) ** ((v - 1) / 126.0)
	glide_k.append(arrotonda((1.0 - math.exp(-math.log(100.0) / (t * FC / BLOCCO))) * 2.0 ** 31, "glide_k[%d]" % v))

# ------------------------------------------------------------------ scrittura

testa = """// tabelle.h - GENERATO da strumenti/genera_tabelle.py: non modificare a mano.
// Tabelle costanti del motore di PSYNTH (stesse su PC e Pico). Spiegazioni nel generatore.
#pragma once
#include <stdint.h>

constexpr int32_t FREQ_CAMPIONAMENTO = %d;
constexpr int32_t PASSI_SEMITONO     = 256;				// unita' di altezza: 1/256 di semitono
constexpr int32_t PASSO_MAX          = 132 * 256 - 1;	// limite superiore dell'altezza degli oscillatori
constexpr int32_t ENV_UNO            = 1 << 30;			// livello 1,0 dell'inviluppo (Q30)
constexpr int32_t ENV_PICCO_ATTACCO  = %d;		// l'attacco punta a 1,76 e si ferma a 1,0 (Juno-60 misurato)
constexpr int32_t ENV_FONDO_RILASCIO = %d;		// rilascio (e decadimento con S = 0) verso -0,01
constexpr int32_t ENV_SOGLIA_FINE    = %d;			// 1e-5 (-100 dB): sotto, il rilascio finisce e la voce e' libera
constexpr int32_t FILTRO_PASSO_MAX   = %d * 256;		// limite superiore del taglio del filtro
constexpr int32_t INV_FILTRO_MAX_INVERSO = %d;		// ... 11,2 ottave con l'inviluppo invertito
constexpr int32_t PASSA_ALTO_PASSO[4] = { 0, %d, %d, %d };	// passa-alto 0 = piatto, 276 / 600 / 1256 Hz (Juno-60 misurato: 252 / 554 / 1171)
constexpr int32_t LFO_BLOCCO         = %d;				// campioni per blocco dell'LFO (lfo_attesa, lfo_salita)
constexpr int32_t RUMORE_K           = %d;			// rumore: due passa-basso a un polo a 6450 Hz, coefficiente Q16
constexpr int32_t CONTINUA_K         = %d;				// blocco della continua (C5 del Juno-60): passa-alto a 1 Hz, coefficiente Q20
""" % (FC,arrotonda(ENV_PICCO * 2 ** 30, "ENV_PICCO_ATTACCO"), -arrotonda(-ENV_FONDO * 2 ** 30, "ENV_FONDO_RILASCIO"),
   arrotonda(ENV_FINE * 2 ** 30, "ENV_SOGLIA_FINE"),
   NOTA_FILTRO_MAX, INV_FILTRO_MAX_INVERSO, *PASSA_ALTO, BLOCCO, RUMORE_K, CONTINUA_K)

corpo = "\n".join([
	tabella("fase_ottava", "uint32_t", fase_ottava,
			"incremento di fase (giro = 2^32) delle note 120-131,996 in 1/256 di semitono;\n"
			"altezza p (0 - PASSO_MAX): fase_ottava[p % 3072] >> (10 - p / 3072)"),
	tabella("env_attacco", "int32_t", env_attacco,
			"coefficiente Q31 dell'attacco (Juno-60 misurato): tau alle tacche 0/2,5/5/7,5/10 = %s s, interpolata in log" % ATT_TAU),
	tabella("env_calo", "int32_t", env_calo,
			"coefficiente Q31 di decadimento e rilascio (Juno-60 misurato): tau alle tacche 0/2,5/5/7,5/10 = %s s, in log" % CALO_TAU),
	tabella("risonanza_k", "int32_t", risonanza_k,
			"cursore RES -> k del filtro (Q28; 4 = oscilla), Juno-60 misurato: tacche 0/2,5/5/7,5/10 = %s" % RIS_PUNTI),
	tabella("inv_filtro_prof", "int32_t", inv_filtro_prof,
			"VCF ENV -> taglio a inviluppo pieno, 1/256 di semitono: %.2f (v/127)^%.3f ottave (Juno-60 misurato)" % (INV_OTT_10, INV_ESP)),
	tabella("taglio_freq", "int32_t", taglio_freq,
			"cursore FREQ -> taglio in 1/256 di semitono: %.2f (%.3f 2^(%.4f t) + %.3f) Hz, t = tacca 0-10 (Juno-60: fondo"
			" misurato, tacca 3 = 248 Hz della taratura Roland): %.1f Hz a 0, %.0f a 2,5, %.0f a 5"
			% (FREQ_C, FREQ_A, FREQ_K, FREQ_B, freq_hz(0), freq_hz(2.5), freq_hz(5))),
	tabella("env_sostegno_filtro", "int32_t", env_sostegno_filtro,
			"livello Q30 del sostegno dell'inviluppo del FILTRO: (S / 127) ^ %.3f (S 5 -> %.3f del pieno; Service Notes"
			" + misure del sostegno); S = 0 -> -0,01" % (SOST_F_ESP, ENV_S5)),
	tabella("env_sostegno", "int32_t", env_sostegno,
			"livello Q30 del sostegno: (S / 127) ^ %.1f (Juno-60: S = 5 -> -7,2 dB); S = 0 -> -0,01 come il rilascio" % SOST_ESP),
	tabella("lfo_fase", "uint32_t", lfo_fase,
			"incremento di fase dell'LFO (Juno-60 misurato, in log fra %s Hz alle tacche %s): %.2f - %.2f Hz" % (LFO_HZ, LFO_TACCHE, lfo_hz(0), lfo_hz(127))),
	tabella("lfo_attesa", "uint32_t", lfo_attesa,
			"ritardo dell'LFO: blocchi di 16 in cui resta muto (tacche 0/2,5/5/7,5/10 = %s s, Juno-60 misurato)" % RITARDO_MUTO),
	tabella("lfo_salita", "int32_t", lfo_salita,
			"ritardo dell'LFO: passo Q30 per blocco della salita in linea retta (tacche = %s s; 2^30 = subito)" % RITARDO_SALITA),
	tabella("vibrato_prof", "int32_t", vibrato_prof,
			"DCO LFO: picco in 1/256 di semitono, tacche 0/2,5/5/7,5/10 = %s semitoni (Juno-60 misurato)" % VIBRATO_PUNTI),
	tabella("lfo_filtro_prof", "int32_t", lfo_filtro_prof,
			"VCF LFO: picco in 1/256 di semitono, tacche 0/2,5/5/7,5/10 = %s semitoni (Juno-60 misurato)" % LFO_FILTRO_PUNTI),
	tabella("pwm_riduzione", "uint32_t", pwm_riduzione,
			"PWM: riduzione della fase dal 50%% (larghezza = 2^31 - valore), tacche 0/2,5/5/7,5/10 = %s (Juno-60 misurato)" % PWM_PUNTI),
	tabella("sub_livello", "int32_t", sub_livello,
			"livello del sub-oscillatore in 1/128 del dente di sega (Juno-60 misurato: tacca 5 = 0,433, tacca 10 = 0,950)"),
	tabella("rumore_livello", "int32_t", rumore_livello,
			"livello del rumore filtrato in 1/128 (Juno-60: quasi lineare, ginocchio all'11%%; tacca 10 = %.4f efficace)" % RUMORE_RMS),
	tabella("livello_guadagno", "int32_t", livello_guadagno,
			"LEVEL del VCA: guadagno Q15 = 0,1 * 10^(v / 127), da -20 dB a 0 dB (KR-106: -10/+10 dB)"),
	tabella("filtro_g48", "int32_t", filtro_g48,
			"G = g/(1+g) Q31, g = tan(pi fc / 48000), fc = nota j/8 (taglio in passi da 32 unita' di altezza)"),
	tabella("filtro_g96", "int32_t", filtro_g96,
			"come filtro_g48 ma per il filtro sovracampionato a 96000 Hz"),
	tabella("satura", "int32_t", satura, "tanh(i / 64) in Q30, i = 0-256 (x da 0 a 4)"),
	tabella("seno", "int32_t", seno, "sin(2 pi i / 1024) in Q30, i = 0-1024 (un giro + 1 per interpolare)"),
	tabella("glide_k", "int32_t", glide_k,
			"coefficiente Q31 del glide per blocco di %d campioni, manopola 0 = spento, 1-127 = %g ms - %g s (99%%)"
			% (BLOCCO, GLIDE_MIN * 1000, GLIDE_MAX)),
])

if vicini:
	print("ATTENZIONE: valori troppo vicini a mezzo (l'arrotondamento dipende dalla libreria):")
	for v in vicini:
		print("  " + v)
	sys.exit(1)

os.makedirs(os.path.dirname(USCITA), exist_ok=True)
with open(USCITA, "w", encoding="utf-8", newline="\n") as f:
	f.write(testa + "\n" + corpo)
print("tabelle.h scritto (%d byte di tabelle); nessun valore vicino a mezzo (margine %g)" % (
	4 * (len(fase_ottava) + len(env_attacco) + len(env_calo) + len(env_sostegno) + len(env_sostegno_filtro) + len(taglio_freq) + len(inv_filtro_prof) + len(risonanza_k) + len(lfo_fase) + len(lfo_attesa) + len(lfo_salita) + len(vibrato_prof)
		 + len(lfo_filtro_prof) + len(pwm_riduzione) + len(sub_livello) + len(rumore_livello) + len(livello_guadagno)
		 + len(filtro_g48) + len(filtro_g96) + len(satura) + len(seno) + len(glide_k)), MARGINE))
