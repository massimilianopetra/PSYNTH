#!/bin/sh
# prova_sequencer.sh - prove del mini sequencer (devono passare), poi con copie guastate apposta di
# sequencer.h / psynth.cpp (devono fallire tutte).
#   cd strumenti && sh prova_sequencer.sh
set -e
cd "$(dirname "$0")"
export PATH=/c/msys64/mingw64/bin:$PATH
mkdir -p build
M=../firmware/motore; S=../firmware/strumento
g++ -O2 -std=c++17 -Wall -I$M -I$S -o build/prova_sequencer.exe prova_sequencer.cpp $S/strumento.cpp $S/psynth.cpp
./build/prova_sequencer.exe

cieche=0
rm -rf build/mut_seq
n=0
while IFS='|' read -r file da a; do
	n=$((n + 1))
	mkdir -p build/mut_seq/$n && cp $S/* build/mut_seq/$n/
	sed -i "s#$da#$a#" build/mut_seq/$n/$file
	if cmp -s build/mut_seq/$n/$file $S/$file; then
		echo "mutazione $n: testo non trovato in $file ($da)"; cieche=$((cieche + 1)); continue
	fi
	g++ -O2 -std=c++17 -Ibuild/mut_seq/$n -I$M -o build/mut_seq/$n/prova.exe prova_sequencer.cpp build/mut_seq/$n/strumento.cpp build/mut_seq/$n/psynth.cpp
	if ./build/mut_seq/$n/prova.exe > build/mut_seq/$n/esito.txt; then
		echo "mutazione $n: NON trovata  <-- prova cieca ($file: $a)"; cieche=$((cieche + 1))
	else
		echo "mutazione $n: trovata ($file: $a)"
	fi
done <<'MUT'
sequencer.h|while (s.acc >= per) { s.acc -= per; seq_tick(s, suona); }|if (s.acc >= per) { s.acc = 0; seq_tick(s, suona); }
sequencer.h|s.acc += (uint32_t)campioni << 16;|s.acc += (uint32_t)(campioni + 1) << 16;
sequencer.h|constexpr int32_t SEQ_TICK_BPM = FREQ_CAMPIONAMENTO \* 60 / 24;|constexpr int32_t SEQ_TICK_BPM = FREQ_CAMPIONAMENTO * 60 / 25;
sequencer.h|if (--s.accese\[i\].resta == 0)|if (--s.accese[i].resta == 1)
sequencer.h|if (s.accese\[i\].nota == n.nota) { suona(0x80, n.nota, 0);|if (false) { suona(0x80, n.nota, 0);
sequencer.h|if (++s.passo >= s.pattern\[s.corrente\].lunghezza) s.passo = 0;|if (++s.passo >= SEQ_PASSI) s.passo = 0;
sequencer.h|if (s.appena_partito) { s.appena_partito = false; return; }|if (s.appena_partito) { s.appena_partito = false; }
sequencer.h|s.corrente = s.scelto = s.prossimo;|s.scelto = s.prossimo;
sequencer.h|else if (v == s.corrente) seq_ferma(s, suona);|else if (v == s.corrente) {}
sequencer.h|else { s.prossimo = s.scelto = v; s.prossimo_registra = false; }|else seq_parti(s, v, suona);
sequencer.h|if (seq_gira(s)) { s.prossimo = s.scelto = v; s.prossimo_registra = true; break; }|if (seq_gira(s)) { s.prossimo = s.scelto = v; break; }
sequencer.h|if (s.prossimo_registra) { seq_svuota(s.pattern\[s.corrente\]);|if (s.prossimo_registra) {
sequencer.h|if (s.stato == SEQ_REGISTRA) { seq_chiudi_tutte(s, 0); s.stato = SEQ_SUONA; }|if (s.stato == SEQ_REGISTRA) { s.stato = SEQ_SUONA; }
sequencer.h|int32_t q = (assoluta + SEQ_TICK_PASSO \* 128) / (SEQ_TICK_PASSO \* 256);|int32_t q = assoluta / (SEQ_TICK_PASSO * 256);
sequencer.h|if (q \* SEQ_TICK_PASSO >= s.passo \* SEQ_TICK_PASSO + s.tick) s.salta|if (false) s.salta
sequencer.h|s.salta\[s.passo\] = 0;|
sequencer.h|return (s.passo \* SEQ_TICK_PASSO + s.tick - 1) \* 256 + (int32_t)fr;|return (s.passo * SEQ_TICK_PASSO + s.tick) * 256 + (int32_t)fr;
sequencer.h|if (fr > 256) fr = 256;|if (fr > 256) fr = 0;
sequencer.h|fr = (uint32_t)(((uint64_t)s.dal_clock << 24) / s.periodo_esterno);|fr = 0;
sequencer.h|d = (d + 128) >> 8;|d = d >> 8;
sequencer.h|int32_t d = ((pos - t.inizio) % giro + giro) % giro;|int32_t d = pos - t.inizio;
sequencer.h|if (s.tasti_giu++ == 0) memset|if (s.tasti_giu++ == 1) memset
sequencer.h|if (--s.tasti_giu == 0) s.passo = (s.passo + 1) % p.lunghezza;|if (--s.tasti_giu == 0) s.passo = s.passo + 1;
sequencer.h|if (!(g \& bit)) return;|
sequencer.h|(uint8_t)vel, SEQ_DURATA_PASSO };|(uint8_t)vel, SEQ_TICK_PASSO };
sequencer.h|memset(s.pattern\[s.corrente\].passo\[s.passo\], 0, sizeof s.pattern\[s.corrente\].passo\[s.passo\]);|
sequencer.h|if (s.dal_clock < SEQ_ESTERNO_SCADE) s.dal_clock += (uint32_t)campioni;|s.dal_clock += 0;
sequencer.h|(seq_esterno(s) |(false 
sequencer.h|case 0xFB: if (s.stato == SEQ_FERMO) s.stato = SEQ_SUONA; break;|case 0xFB: break;
sequencer.h|case 0xFA: seq_parti(s, s.scelto, suona); break;|case 0xFA: seq_parti(s, 0, suona); break;
sequencer.h|s.acc = seq_periodo(s.pattern\[n\].bpm);|s.acc = 0;
sequencer.h|for (int i = 0; i < s.n_accese; i++) suona(0x80, s.accese\[i\].nota, 0);|
sequencer.h|case SC_BPM: sc.bpm = (uint8_t)seq_limita(v, SEQ_BPM_MIN, SEQ_BPM_MAX);|case SC_BPM: sc.bpm = v;
sequencer.h|sc.lunghezza = (uint8_t)seq_limita(v, 1, SEQ_PASSI);|sc.lunghezza = v;
sequencer.h|bool pat_ok = v < SEQ_PATTERN;|bool pat_ok = v < 16;
sequencer.h|b\[3\] != '1'|b[3] != b[3]
sequencer.h|else if (!n.durata) n.durata = 1;|
sequencer.h|p.lunghezza = (uint8_t)seq_limita(q\[0\], 1, SEQ_PASSI);|p.lunghezza = q[0];
sequencer.h|if (s.n_accese == SEQ_ACCESE) { s.note_perse++; return; }|
sequencer.h|s.note_perse++;									// passo gia' pieno|
psynth.cpp|if ((m.stato \& 0xE0) == 0x80) seq_tasto|if ((m.stato \& 0xF0) == 0x80) seq_tasto
psynth.cpp|if (m.stato >= 0xF8) { seq_tempo_reale(p.seq, m.stato, suona); return; }|if (m.stato >= 0xF8) return;
psynth.cpp|		seq_blocco(p.seq, VOCE_BLOCCO,|		if (0) seq_blocco(p.seq, VOCE_BLOCCO,
psynth.cpp|	seq_inizia(p.seq);|
MUT
if [ $cieche -gt 0 ]; then echo "PROVA DA CORREGGERE: $cieche mutazioni non trovate"; exit 1; fi
echo "tutte le $n mutazioni trovate"
