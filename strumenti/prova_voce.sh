#!/bin/sh
# prova_voce.sh - compila e lancia le prove di filtro, inviluppo, LFO e voce (devono passare), poi le
# ripete con copie dei file del motore guastate apposta (devono fallire tutte), poi scrive i WAV tecnici.
#   cd strumenti && sh prova_voce.sh
set -e
cd "$(dirname "$0")"
export PATH=/c/msys64/mingw64/bin:$PATH
mkdir -p build wav
g++ -O2 -std=c++17 -Wall -I../firmware/motore -o build/prova_voce.exe prova_voce.cpp
./build/prova_voce.exe

# mutazioni: "file|testo originale|testo guasto" (sed, separatore #; i caratteri speciali vanno protetti)
cieche=0
# una cartella per mutazione: riusarne una sola falliva a caso su Windows (file ancora aperto)
rm -rf build/mut
n=0
while IFS='|' read -r file da a; do
	n=$((n + 1))
	# SOLO="3 17": solo le mutazioni con quei numeri (quelle delle righe toccate)
	if [ -n "$SOLO" ]; then case " $SOLO " in *" $n "*) ;; *) continue ;; esac; fi
	mkdir -p build/mut/$n && cp ../firmware/motore/*.h build/mut/$n/
	sed -i "s#$da#$a#" build/mut/$n/$file
	if cmp -s build/mut/$n/$file ../firmware/motore/$file; then
		echo "mutazione $n: testo non trovato in $file ($da)"; cieche=$((cieche + 1)); continue
	fi
	g++ -O2 -std=c++17 -Ibuild/mut/$n -o build/mut/$n/prova.exe prova_voce.cpp
	if ./build/mut/$n/prova.exe > build/mut/$n/esito.txt; then
		echo "mutazione $n: NON trovata  <-- prova cieca ($file: $a)"; cieche=$((cieche + 1))
	else
		echo "mutazione $n: trovata ($file: $a)"
	fi
done <<'MUT'
filtro.h|f.s\[i\] = y + v;|f.s[i] = y;
filtro.h|int64_t den = (1ll << 28) +|int64_t den = (1ll << 28) -
filtro.h|f.a\[1\] = (int32_t)(((int64_t)G2 \* uG) >> 31);|f.a[1] = (int32_t)(((int64_t)G3 * uG) >> 31);
filtro.h|t >>= 1;|t >>= 2;
filtro.h|uint32_t i = a >> 23;|uint32_t i = a >> 22;
filtro.h|return x - lp;|return lp;
filtro.h|int32_t i = passo >> 5, f = passo \& 31;|int32_t i = passo >> 5, f = 0;
filtro.h|if (a < -INT32_MAX) a = -INT32_MAX;|
filtro.h|constexpr int32_t RIS_INGRESSO = -80530637;|constexpr int32_t RIS_INGRESSO = 80530637;
filtro.h|constexpr int RIS_SATURA_BIT = 3;|constexpr int RIS_SATURA_BIT = 2;
filtro.h|int64_t a = ((int64_t)y4 + cx) << RIS_SATURA_BIT;|int64_t a = ((int64_t)y4) << RIS_SATURA_BIT;
filtro.h|int32_t xs = satura_q28(x);|int32_t xs = x;
filtro.h|int32_t xe = xs - (int32_t)(((int64_t)f.k \* cx) >> 28);|int32_t xe = xs;
filtro.h|int32_t r = satura_q28((int32_t)a) >> RIS_SATURA_BIT;|int32_t r = (int32_t)(a >> (2 * RIS_SATURA_BIT));
inviluppo.h|e.stato = ENV_DECADIMENTO; }|e.stato = ENV_RILASCIO; }
inviluppo.h|{ e.stato = ENV_ATTACCO; }|{ e.stato = ENV_ATTACCO; e.livello = 0; }
inviluppo.h|e.sostegno = sostegni\[s \& 127\];|e.sostegno = (s \& 127) ? sostegni[s \& 127] : 0;
inviluppo.h|if (e.livello < 0) e.livello = 0;|
inviluppo.h|e.k_rilascio = env_calo\[r \& 127\];|e.k_rilascio = env_calo[(r + 1) \& 127];
inviluppo.h|ENV_FONDO_RILASCIO, e.k_rilascio|0, e.k_rilascio
tabelle.h|{ 0, 15597, 19039, 22313 }|{ 0, 11979, 15483, 18819 }
voce.h|: inv_filtro_prof\[s.inviluppo_filtro \& 127\];|: (s.inviluppo_filtro \& 127) * INV_FILTRO_MAX_INVERSO / 127;
voce.h|lfo_filtro_prof\[s.lfo_filtro \& 127\]) >> 28)|lfo_filtro_prof[s.lfo_filtro \& 127]) >> 29)
voce.h|vibrato_prof\[s.vibrato \& 127\]) >> 28)|vibrato_prof[s.vibrato \& 127] * 2) >> 28)
voce.h|return g <= 0 ? 0 : g >= ENV_UNO ? ENV_UNO : g;|return g <= 0 ? 0 : g >= ENV_UNO ? ENV_UNO - 1 : g / 2;
voce.h|filtro_imposta(v.pb, taglio, risonanza_k\[s.risonanza \& 127\]);|filtro_imposta(v.pb, taglio, (int32_t)((int64_t)RISONANZA_MAX * (s.risonanza \& 127) / 127));
voce.h|return taglio_freq\[s.taglio \& 127\];|return taglio_freq[s.taglio \& 127] + (s.risonanza \& 127) * 6;
voce.h|return taglio_freq\[s.taglio \& 127\];|return taglio_freq[0] + (s.taglio \& 127) * 17 * 12 * 256 / 127;
voce.h|s.f_sostegno, s.f_rilascio, env_sostegno_filtro);|s.f_sostegno, s.f_rilascio, env_sostegno);
voce.h|op.sub = sub_livello\[s.sub \& 127\];|op.sub = s.sub;
voce.h|uint32_t riduzione = pwm_riduzione\[s.larghezza \& 127\];|uint32_t riduzione = (uint32_t)((uint64_t)(uint32_t)(0.45 * 4294967296.0) * (s.larghezza \& 127) / 127);
oscillatore.h|t < p.larghezza ? -OSC_UNO : OSC_UNO;|t < p.larghezza ? OSC_UNO : -OSC_UNO;
lfo.h|onda = (int32_t)(((int64_t)t \* ((3 << 27) - (t2 >> 1))) >> 28);|onda = t;
lfo.h|? l.ampiezza + l.salita : LFO_UNO;|? l.ampiezza + l.salita / 2 : LFO_UNO;
lfo.h|if (l.attesa) l.attesa--;|if (l.attesa) l.attesa = 0;
voce.h|PASSA_ALTO_PASSO\[s.passa_alto \& 3\]|PASSA_ALTO_PASSO[(s.passa_alto + 1) \& 3]
inviluppo.h|if (e.livello < ENV_SOGLIA_FINE)|if (e.livello < 0)
lfo.h|int32_t t = (int32_t)(a >> 2) - (1 << 28);|int32_t t = (int32_t)(a >> 3) - (1 << 28);
lfo.h|inline void lfo_riparti(Lfo\& l) { l.stato = LFO_MUTO; l.attesa = l.blocchi_muti; l.ampiezza = 0; }|inline void lfo_riparti(Lfo\& l) { l.stato = LFO_MUTO; l.attesa = l.blocchi_muti; }
voce.h|int32_t x = osc_campione(v.osc, op) >> 1;|int32_t x = osc_campione(v.osc, op) << 1;
voce.h|if (!voce_attiva(v)) return;|if (!voce_attiva(v)) { mix[0] += 1; return; }
voce.h|op.triangolo = forma == ONDA_TRIANGOLO ? 128 : 0;|op.triangolo = forma == ONDA_SENO ? 128 : 0;
voce.h|glide_k\[s.glide \& 127\] + (1ll << 30)) >> 31)|glide_k[s.glide \& 127]) >> 31)
voce.h|- 1) \* 12 \* 256|) * 12 * 256
voce.h|(127 - v.velocita) \* 32768|(127 - v.velocita) * 16384
voce.h|(v.velocita - 64) / 64;|(v.velocita - 32) / 64;
voce.h|inviluppo_imposta(v.env_f, s.f_attacco|inviluppo_imposta(v.env_f, s.attacco
voce.h|		inviluppo_campione(v.env_f);|
voce.h|v.altezza = (da >= 0 ? da : nota \* 256) << 8;|v.altezza = nota << 16;
lfo.h|onda = l.fase < 0x80000000u ? (1 << 28) : -(1 << 28);|onda = l.fase < 0x40000000u ? (1 << 28) : -(1 << 28);
lfo.h|onda = (int32_t)(l.fase >> 3) - (1 << 28);|onda = (1 << 28) - (int32_t)(l.fase >> 3);
lfo.h|l.tenuto = (int32_t)r >> 3;|l.tenuto = (int32_t)r >> 4;
lfo.h|if (nuova < l.fase) {|if (nuova < 0) {
tabelle.h|CONTINUA_K         = 137;|CONTINUA_K         = 0;
voce.h|x = blocco_continua_campione(v.bc, x);|
filtro.h|int32_t m = (int32_t)(b.media >> 20);|int32_t m = (int32_t)(b.media >> 19);
tabelle.h|CONTINUA_K         = 137;|CONTINUA_K         = 1370;
MUT
if [ $cieche -ne 0 ]; then echo "PROVA DA CORREGGERE: $cieche mutazioni non trovate"; exit 1; fi
echo "tutte le mutazioni trovate"
# musica vera (regola dell'utente, 18/12/2026: niente Bach ne' WAV tecnici): le sequenze dei brani del Juno-60
# rifatte con il nostro motore, accanto alle registrazioni (wav/juno_brani/psynth_*.wav contro juno_*.wav)
g++ -O2 -std=c++17 -Wall -I../firmware/motore -I../firmware/strumento -I../emulatore -o build/suona_brano.exe suona_brano.cpp ../firmware/strumento/strumento.cpp ../emulatore/banchi_json.cpp
for c in 11_strings1:11 12_strings2:12 17_brass:17 21_piano1:21; do
	./build/suona_brano.exe misura_juno/sequenze/${c%%:*}.txt juno_brani/psynth ${c##*:}
done
