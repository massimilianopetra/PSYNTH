#!/bin/sh
# prova_pannello.sh - prove di parametri, display e pannello (devono passare), poi con copie guastate
# apposta dei file di firmware/strumento (devono fallire tutte).
#   cd strumenti && sh prova_pannello.sh
set -e
cd "$(dirname "$0")"
export PATH=/c/msys64/mingw64/bin:$PATH
mkdir -p build
M=../firmware/motore; S=../firmware/strumento
"/c/Program Files/KiCad/10.0/bin/python.exe" -I genera_font.py
"/c/Program Files/KiCad/10.0/bin/python.exe" -I genera_grafica.py
g++ -O2 -std=c++17 -Wall -I$M -I$S -o build/prova_pannello.exe prova_pannello.cpp $S/strumento.cpp $S/psynth.cpp $S/pannello.cpp $S/grafica.cpp
./build/prova_pannello.exe

cieche=0
# una cartella per mutazione: riusarne una sola falliva a caso su Windows (file ancora aperto)
rm -rf build/mut
n=0
while IFS='|' read -r file da a; do
	n=$((n + 1))
	# SOLO="3 17": solo le mutazioni con quei numeri (quelle delle righe toccate)
	if [ -n "$SOLO" ]; then case " $SOLO " in *" $n "*) ;; *) continue ;; esac; fi
	mkdir -p build/mut/$n && cp $S/* build/mut/$n/
	sed -i "s#$da#$a#" build/mut/$n/$file
	if cmp -s build/mut/$n/$file $S/$file; then
		echo "mutazione $n: testo non trovato in $file ($da)"; cieche=$((cieche + 1)); continue
	fi
	g++ -O2 -std=c++17 -I$M -Ibuild/mut/$n -o build/mut/$n/prova.exe prova_pannello.cpp build/mut/$n/strumento.cpp build/mut/$n/psynth.cpp build/mut/$n/pannello.cpp build/mut/$n/grafica.cpp
	# timeout: una linea guastata puo' non finire mai (anche questo e' un guasto trovato)
	if timeout 60 ./build/mut/$n/prova.exe > build/mut/$n/esito.txt; then
		echo "mutazione $n: NON trovata  <-- prova cieca ($file: $a)"; cieche=$((cieche + 1))
	else
		echo "mutazione $n: trovata ($file: $a)"
	fi
done <<'MUT'
parametri.h|return (cc \* p.max + 63) / 127;|return (cc * p.max) / 127;
parametri.h|return (uint8_t)(v \* 127 / p.max);|return (uint8_t)(v * 126 / p.max);
parametri.h|\&Suono::tastiera,          127, 104,|\&Suono::tastiera,          127, 103,
parametri.h|\&Suono::rilascio,          127, 113,|\&Suono::rilascio,          127, 77,
parametri.h|VAL_NUMERO,   2, 0 },|VAL_NUMERO,   2, 1 },
parametri.h|"S+PUL", "OFF" };|"S+PUL", "OF" };
parametri.h|"ENV" }, \*ottava\[3\] = { "16'", "8'", "4'" };|"ENV" }, *ottava[3] = { "4'", "8'", "16'" };
display.h|d.mem\[y \* DISPLAY_L + x\] = colore;|d.mem[x * DISPLAY_A + y] = colore;
display.h|x1 = x + l > DISPLAY_L ? DISPLAY_L : x + l;|x1 = x + l;
display.h|((g >> 2) << 5)|((g >> 3) << 5)
display.h|if (c >= 'a' \&\& c <= 'z') c -= 32;|
display.h|x += 6 \* scala;|x += 6;
display.h|display_rettangolo(d, x + i \* scala, y + j \* scala,|display_rettangolo(d, x + i, y + j * scala,
display.h|uscita\[x\] = TAVOLOZZA\[r\[x\]\];|uscita[x] = r[x];
display.h|int err = dx + dy;|int err = dx;
display.h|x0 += sx; }|x0 += 2 * sx; }
grafica.cpp|return t\[k\] + (((t\[k + 1\] - t\[k\]) \* f) >> 8);|return t[k];
grafica.cpp|w.a = 3 + (a \& 127) \* (massimo - 3) / 127;|w.a = 3 + (a \& 127) * (massimo - 3) / 128;
grafica.cpp|return S + (int32_t)(((int64_t)(32768 - S) \*|return S + (int32_t)(((int64_t)(32768) *
grafica.cpp|t < larghezza ? -4096 : 4096|t < larghezza ? 4096 : -4096
grafica.cpp|larghezza -= pwm_riduzione\[s.larghezza \& 127\];|larghezza -= (uint32_t)((uint64_t)(uint32_t)(0.45 * 4294967296.0) * (s.larghezza \& 127) / 127);
grafica.cpp|somma += 128 \* (4096 - (int32_t)(m >> 18));|somma += 128 * (4096 - (int32_t)(m >> 17));
grafica.cpp|if (op.seno) { somma += 128 \* (seno\[t >> 22\] >> 18);|if (op.seno) { somma += 128 * (seno[t >> 22] >> 17);
grafica.cpp|case LFO_SEGA:   return (int32_t)(fase >> 19) - 4096;|case LFO_SEGA:   return 4096 - (int32_t)(fase >> 19);
grafica.cpp|uint32_t h = (uint32_t)giro \* 2654435761u + 12345u;|uint32_t h = 12345u;
grafica.cpp|return unisono_scarto(k, n, desintonia) \* meta_larghezza / 128;|return unisono_scarto(k, n, desintonia) * meta_larghezza / 64;
grafica.cpp|(int64_t)S \* forma(CURVA_CALO, x, w.r)) >> 15|(int64_t)S * forma(CURVA_CALO, x, w.r)) >> 14
grafica.cpp|m = (m \* m) >> 30;|m = (m * m) >> 31;
grafica.cpp|int32_t r = n << 16;|int32_t r = n << 15;
grafica.cpp|-((-delta + 3071) / 3072)|-((-delta) / 3072)
grafica.cpp|4096 - 6 \* w2 + w4 + k|4096 - 4 * w2 + w4 + k
grafica.cpp|im = 4 \* w - 4 \* w3;|im = 4 * w - 3 * w3;
grafica.cpp|>> 16;	// Q28 -> Q12|>> 17;	// Q28 -> Q12
grafica.cpp|h2 + (1ll << 24)|h2 + (1ll << 23)
grafica.cpp|DB_PER_OTTAVA_Q16 = 197283;|DB_PER_OTTAVA_Q16 = 196608;
grafica.cpp|somma += sub \* (secondo ? 4096 : -4096);|somma += sub * (secondo ? -4096 : 4096);
grafica.cpp|(int32_t)(t >> 19) - 4096)|(int32_t)(t >> 19) - 2048)
grafica.cpp|if (op.impulso) { somma += 128 \* (t < larghezza|if (op.impulso) { somma += 128 * (t > larghezza
pannello.cpp|evidenziata ? scuro : C_CASELLA|C_CASELLA
pannello.cpp|display_rettangolo(d, 0, 0, 22, 20, chiaro);|display_rettangolo(d, 0, 0, 22, 20, scuro);
pannello.cpp|if (i >= 0) p.suono.\*PARAMETRI\[i\].campo = parametro_da_cc(PARAMETRI\[i\], d2 \& 127);|
pannello.cpp|if ((stato \& 0xF0) == 0xB0 \&\& d1 == CC_VOLUME) { p.volume = d2 \& 127; return; }|
pannello.cpp|ms - p.ms_toccato < 2000|ms - p.ms_toccato < 20000
pannello.cpp|if (PARAMETRI\[i\].pagina == p.pagina \&\& PARAMETRI\[i\].casella == e) return i;|if (PARAMETRI[i].pagina == p.pagina \&\& PARAMETRI[i].casella == (e ^ 1)) return i;
strumento.cpp|else if (d1 == CC_VOLUME) s.volume = d2;|
pannello.cpp|if (p.pagina == PAG_MODO \&\& e == CASELLA_DEL_VOLUME) return CASELLA_VOLUME;|
pannello.cpp|v = limita(v, 0, par.max);|v = limita(v, 0, 255);
pannello.cpp|if (v == p.suono.\*par.campo) return;|
pannello.cpp|case PAG_INV_FILTRO: grafica_adsr(d, RIQUADRO, s.f_attacco,|case PAG_INV_FILTRO: grafica_adsr(d, RIQUADRO, s.attacco,
pannello.cpp|case PAG_MODO: grafica_modo(d, RIQUADRO, s, chiaro, scuro); break;|case PAG_MODO: break;
pannello.cpp|case PAG_FILTRI: grafica_filtro(d, RIQUADRO,|case PAG_FILTRI: grafica_oscillatore(d, RIQUADRO,
pannello.cpp|\* SUONI_PER_BANCO + nel_banco;|* SUONI_PER_BANCO;
pannello.cpp|int n = limita(p.numero_suono + passi, 0, NUM_SUONI - 1);|int n = limita(p.numero_suono + passi, 0, NUM_SUONI);
pannello.cpp|if (t == TASTO_ENTER) { salva(p, ms); p.pagina = p.pagina_prima; }|if (t == TASTO_ENTER) { p.pagina = p.pagina_prima; }
pannello.cpp|else p.pagina = t;					// PLAY|else p.pagina = PAG_PLAY;					// PLAY
pannello.cpp|while (fine > 0 \&\& p.nome\[fine - 1\] == ' ') fine--;|
pannello.cpp|p.numero_suono = p.destinazione;|
pannello.cpp|cambia_parametro(p, c, p.memorie->m\[p.numero_suono\].s.\*PARAMETRI\[c\].campo);|cambia_parametro(p, c, 0);
pannello.cpp|CARATTERI_NOME\[k < 0 ? k + NUM_CARATTERI_NOME : k\];|CARATTERI_NOME[k < 0 ? 0 : k];
pannello.cpp|const Suono\& m = p.memorie->m\[p.numero_suono\].s;|const Suono m = Suono();
pannello.cpp|p.destinazione = limita(p.destinazione + passi, 0, NUM_SUONI - 1);|p.destinazione = limita(p.destinazione + passi, 0, NUM_SUONI - 2);
pannello.cpp|{ \&Suono::taglio, \&Suono::risonanza,|{ \&Suono::sostegno, \&Suono::risonanza,
pannello.cpp|bool scelto = n == p.numero_suono;|bool scelto = k == 0;
memorie.h|for (int i = 0; i < np; i++, q++)|for (int i = 0; i < NUM_PARAMETRI; i++, q++)
memorie.h|\*q > PARAMETRI\[i\].max ? PARAMETRI\[i\].max : \*q;|*q;
memorie.h|(LUNGO_NOME + 1 + np)) return false;|(LUNGO_NOME + np)) return false;
psynth.cpp|(uint8_t)(m.d1 % NUM_SUONI), suona)|(uint8_t)(m.d1 % 8), suona)
suoni.h|t\[1\] = (char)('1' + k % SUONI_PER_BANCO);|t[1] = (char)('0' + k % SUONI_PER_BANCO);
pannello.cpp|if (!p.pad_usato) tocca_pad(p, t);|tocca_pad(p, t);
pannello.cpp|ms - p.ms_pad < MS_PAD_TENUTO) return;|ms - p.ms_pad <= MS_PAD_TENUTO) return;
pannello.cpp|p.modo_rec == REC_A_PASSI) manda(p, 0xF4, SC_A_PASSI|p.modo_rec != REC_A_PASSI) manda(p, 0xF4, SC_A_PASSI
pannello.cpp|if (b == p.banco_b) return;|
pannello.cpp|p.pagina_a = p.pagina == PAG_SALVA ? p.pagina_prima : p.pagina;|p.pagina_a = p.pagina;
pannello.cpp|p.pagina = PAG_SEQ; }|}
pannello.cpp|if (p.seq \&\& p.seq->stato == SEQ_A_PASSI|if (false \&\& p.seq->stato == SEQ_A_PASSI
pannello.cpp|manda(p, 0xF4, SC_PAUSA, 0); return; }|manda(p, 0xF4, SC_FERMA, 0); return; }
pannello.cpp|seq_song(\*p.seq).bpm + passi,|seq_song(*p.seq).bpm + 1,
pannello.cpp|seq_song(\*p.seq).lunghezza + passi,|seq_song(*p.seq).lunghezza - passi,
pannello.cpp|scegli_traccia(p, limita(p.seq->scelta + passi,|scegli_traccia(p, limita(passi,
pannello.cpp|if (s.cambio\[k\]) return 2;|
pannello.cpp|if (k == s.scelta \&\& (s.rec|if (k == 0 \&\& (s.rec
pannello.cpp|p.numero_suono = seq_song(\*p.seq).traccia\[k\].suono % NUM_SUONI;|
pannello.cpp|int ora = s.tick ? s.passo :|int ora = 1 ? s.passo :
pannello.cpp|if (j == k) display_cornice|if (j == 0) display_cornice
pannello.cpp|int m = limita(p.modo_rec + passi, REC_SOSTITUISCI, REC_A_PASSI);|int m = p.modo_rec + passi;
pannello.cpp|if (p.banco_b) {						// un pad|if (false) {						// un pad
pannello.cpp|else p.pagina = p.pagina_a;|
pannello.cpp|ra - 1 : 1, i < song.lunghezza ? C_VERDE : C_SPENTO);|ra - 1 : 1, C_SPENTO);
pannello.cpp|if (k == PAD_MIX) return p.pagina == PAG_MIX ? 5 : 0;|if (k == PAD_MIX) return 0;
pannello.cpp|p.pagina = p.pagina == PAG_MIX ? PAG_SEQ : PAG_MIX;|p.pagina = PAG_MIX;
pannello.cpp|if (e < SEQ_TRACCE) return CASELLA_VOL_TRACCIA - e;|if (e < SEQ_TRACCE) return CASELLA_VOL_TRACCIA;
pannello.cpp|(uint8_t)(SC_VOLUME_TRACCIA + t), (uint8_t)limita(|(uint8_t)(SC_VOLUME_TRACCIA), (uint8_t)limita(
pannello.cpp|if (p.ms_cancella && ms - p.ms_cancella < MS_CANCELLA) {|if (p.ms_cancella) {
pannello.cpp|if (p.ms_cancella && ms - p.ms_cancella >= MS_CANCELLA) p.ms_cancella = 0;|
pannello.cpp|if (p.seq \&\& (p.seq->corrente != p.song_vista|if (false \&\& (p.seq->corrente != p.song_vista
pannello.cpp|stato = conto; col = C_ROSSO;|stato = conto;
pannello.cpp|manda(p, 0xF4, SC_CLOCK, passi > 0);|manda(p, 0xF4, SC_CLOCK, 0);
pannello.cpp|suona ? C_VERDE : C_GIALLO_SCURO|C_VERDE
pannello.cpp|if (m != REC_A_PASSI) manda(p, 0xF4, SC_SOSTITUISCI|if (0) manda(p, 0xF4, SC_SOSTITUISCI
pannello.cpp|if (p.ms_gesto_fatto && ms - p.ms_gesto_fatto < MS_GESTO) return;|
pannello.cpp|ms - p.ms_gesto > MS_GESTO |ms - p.ms_gesto > 99999 
pannello.cpp|else if (pannello_casella(p, e) == CASELLA_CANCELLA) p.ms_cancella = 0;|
pannello.cpp|if (premi) pannello_pulsante(p, e, ms);|if (!premi) pannello_pulsante(p, e, ms);
pannello.cpp|if (p.gesto_passi > -GESTO_PASSI && p.gesto_passi < GESTO_PASSI) return;|if (p.gesto_passi > -4 \&\& p.gesto_passi < 4) return;
pannello.cpp|p.seq->rifatte != p.rifatte_viste))|false))
pannello.cpp|SEQ_COL = visti > 32 ? 4 : 9;|SEQ_COL = 9;
pannello.cpp|case CASELLA_QUANT:								// 1/16|case CASELLA_VUOTA:								// 1/16
pannello.cpp|(p.seq->quant >= 2 ? 4 : 2)|(2)
pannello.cpp|(p.seq->quant <= 2 ? 1 : 2)|(1)
pannello.cpp|CASELLA_QUANT, CASELLA_PASSI, CASELLA_VUOTA|CASELLA_QUANT, CASELLA_VUOTA, CASELLA_VUOTA
pannello.cpp|CASELLA_PATTERN, CASELLA_BPM, CASELLA_QUANT,|CASELLA_PATTERN, CASELLA_BPM, CASELLA_VUOTA,
MUT
if [ $cieche -ne 0 ]; then echo "PROVA DA CORREGGERE: $cieche mutazioni non trovate"; exit 1; fi
echo "tutte le mutazioni trovate"
