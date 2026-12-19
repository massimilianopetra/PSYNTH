#!/bin/sh
# prova_sequencer.sh - prove del sequencer multitraccia (devono passare), poi con copie guastate apposta di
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
	# SOLO="3 17": solo le mutazioni con quei numeri (quelle delle righe toccate)
	if [ -n "$SOLO" ]; then case " $SOLO " in *" $n "*) ;; *) continue ;; esac; fi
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
sequencer.h|s.acc -= per;|s.acc = 0;
sequencer.h|if (--s.accese\[i\].resta == 0)|if (--s.accese[i].resta == 1)
sequencer.h|if (!seq_gira(s)) { s.accesa\[v\] = true; seq_parti(s); break; }|if (!seq_gira(s)) { s.accesa[v] = true; seq_parti(s); }
sequencer.h|if (s.cambio\[v\]) s.cambio\[v\] = 0;|if (0) s.cambio[v] = 0;
sequencer.h|if (!qualcuna) { seq_ferma(s, suona); return; }|if (0) { seq_ferma(s, suona); return; }
sequencer.h|suona(SEQ_CLICK, fatti == 0, s.click_livello);|suona(SEQ_CLICK, 0, s.click_livello);
sequencer.h|if (posti\[j\].velocity && posti\[j\].nota == nota) k = j;|if (0) k = j;
sequencer.h|if (s.rec == REC_SI && seq_gira(s)|if (s.rec != REC_NO \&\& seq_gira(s)
sequencer.h|if (s.rec == REC_SI) s.accesa\[v\] = true;|
sequencer.h|--s.attesa_battute <= 0) { s.rec = REC_SI; s.accesa\[s.scelta\] = true; }|--s.attesa_battute <= 0) { s.rec = REC_SI; }
sequencer.h|^\t\t\ts.rec = REC_ATTESA;|\t\t\ts.rec = REC_SI;
sequencer.h|if ((s.click |if ((true 
sequencer.h|if (s.passo == 0 && s.prossima >= 0)|if (s.prossima >= 0)
sequencer.h|^\tseq_annuncia(s, suona);$|
sequencer.h|if (q \* SEQ_TICK_PASSO >= s.passo \* SEQ_TICK_PASSO + s.tick) s.salta|if (false) s.salta
sequencer.h|d = (d + 128) >> 8;|d = d >> 8;
sequencer.h|int32_t q = (assoluta + qg / 2) / qg \* s.quant;|int32_t q = assoluta / qg * s.quant;
sequencer.h|if (s.n_accese == SEQ_ACCESE) { s.note_perse++; return; }|
sequencer.h|if (s.tasti_giu++ == 0) memset|if (s.tasti_giu++ == 1) memset
sequencer.h|^\t\ts.accesa\[s.scelta\] = true;$|
sequencer.h|^\t\tseq_tick(s, suona);$|
sequencer.h|for (int i = l; i < lung; i++) memcpy|for (int i = l; i < 0; i++) memcpy
sequencer.h|byte < seq_byte_song(passi) |byte < seq_byte_song(passi) - 1 
psynth.cpp|if (st == SEQ_CLICK) { click_suona(p.click, d1 != 0, d2); return; }|if (st == SEQ_CLICK) { return; }
psynth.cpp|if (tipo == 0xC0) { seq_comando(p.seq, SC_SUONO,|if (0) { seq_comando(p.seq, SC_SUONO,
psynth.cpp|else parte = p.parte_nota|else if (0) parte = p.parte_nota
psynth.cpp|if (parte == p.seq.scelta) p.suono = n;|
psynth.cpp|	seq_annuncia(p.seq, \[\&\]|	if (0) seq_annuncia(p.seq, [\&]
sequencer.h|s.attesa_battute = 2;|s.attesa_battute = 1;
sequencer.h|--s.attesa_battute <= 0|--s.attesa_battute <= 1
sequencer.h|s.rec == REC_ATTESA) && t_giro % 24|false) \&\& t_giro % 24
sequencer.h|s.passo % SEQ_PASSI_BATTUTA == 0, s.click_livello|s.passo % SEQ_PASSI_BATTUTA == 0, 8
sequencer.h|if (s.attesa_battute > 1) n +=|if (0) n +=
sequencer.h|if (s.tick == 0 && s.passo % SEQ_PASSI_BATTUTA == 0) fine = s.passo;|
sequencer.h|if (s.solo_interno) return;|
sequencer.h|if (s.solo_interno) s.dal_clock = SEQ_ESTERNO_SCADE;|
sequencer.h|const int t = cmd - SC_VOLUME_TRACCIA;|const int t = 0;
psynth.cpp|click_suona(p.click, d1 != 0, d2);|click_suona(p.click, d1 != 0);
sequencer.h|if (s.sostituisci && !((s.pulito\[t\] >> passo) & 1)) {|if (s.sostituisci) {
sequencer.h|for (uint64_t\& b : s.pulito) b \&= ~(1ull << prima);|
sequencer.h|memset(posti, 0, sizeof(NotaSeq) \* SEQ_NOTE);|
sequencer.h|case SC_SOSTITUISCI: s.sostituisci = v != 0; break;|case SC_SOSTITUISCI: break;
sequencer.h|s.click_livello = (uint8_t)seq_limita(q\[2\]|s.click_livello = (uint8_t)seq_limita(q[1]
sequencer.h|if (byte >= fatti + 5 \&\& q\[0\] == 'S')|if (q[0] == 'S')
sequencer.h|s.sostituisci = q\[4\] != 0;|
sequencer.h|\*q++ = s.solo_interno;|*q++ = 0;
sequencer.h|seq_fabbrica(s);	// solo le song|// solo le song
sequencer.h|^\t\ts.corrente = 0;$|
sequencer.h|\t\ts.rifatte++;|
sequencer.h|prima = ((s.passo - s.quant) % lung + lung) % lung;|prima = ((s.passo - 1) % lung + lung) % lung;
sequencer.h|const int32_t qg = s.quant \* SEQ_TICK_PASSO \* 256;|const int32_t qg = SEQ_TICK_PASSO * 256;
sequencer.h|(uint8_t)(s.quant \* SEQ_TICK_PASSO - 1)|(uint8_t)(SEQ_DURATA_PASSO)
sequencer.h|s.passo = (s.passo + s.quant) % seq_song(s).lunghezza;|s.passo = (s.passo + 1) % seq_song(s).lunghezza;
sequencer.h|for (int i = 0; i < s.quant; i++) {|for (int i = 0; i < 1; i++) {
sequencer.h|case SC_QUANT: s.quant = (uint8_t)seq_quant_valido(v); break;|case SC_QUANT: s.quant = v; break;
sequencer.h|if (byte >= fatti + 6) s.quant|if (byte >= fatti + 5) s.quant
sequencer.h|\*q++ = s.sostituisci; \*q++ = s.quant;|*q++ = s.sostituisci; *q++ = 1;
sequencer.h|memset(t.passo, 0, sizeof t.passo);|
sequencer.h|b\[4\] > SEQ_PASSI|b[4] > 200
sequencer.h|for (int i = lung; i < SEQ_PASSI; i++) memset|for (int i = lung; i < 0; i++) memset
sequencer.h|g.lunghezza = (uint8_t)seq_limita(q\[0\], 1, passi);|g.lunghezza = (uint8_t)seq_limita(q[0], 1, SEQ_PASSI);
MUT
if [ $cieche -gt 0 ]; then echo "PROVA DA CORREGGERE: $cieche mutazioni non trovate"; exit 1; fi
echo "tutte le $n mutazioni trovate"
