#!/bin/sh
# prova_strumento.sh - prove dello strumento a 16 voci (devono passare), poi con copie guastate apposta di
# strumento.cpp / coda.h (devono fallire tutte).
#   cd strumenti && sh prova_strumento.sh
set -e
cd "$(dirname "$0")"
export PATH=/c/msys64/mingw64/bin:$PATH
mkdir -p build
M=../firmware/motore; S=../firmware/strumento
g++ -O2 -std=c++17 -Wall -I$M -I$S -o build/prova_strumento.exe prova_strumento.cpp $S/strumento.cpp
./build/prova_strumento.exe

cieche=0
# una cartella per mutazione: riusarne una sola falliva a caso su Windows (file ancora aperto)
rm -rf build/mut
n=0
while IFS='|' read -r file da a; do
	n=$((n + 1))
	mkdir -p build/mut/$n && cp $S/* $M/chorus.h build/mut/$n/
	sed -i "s#$da#$a#" build/mut/$n/$file
	originale=$S/$file; [ -f $originale ] || originale=$M/$file
	if cmp -s build/mut/$n/$file $originale; then
		echo "mutazione $n: testo non trovato in $file ($da)"; cieche=$((cieche + 1)); continue
	fi
	g++ -O2 -std=c++17 -Ibuild/mut/$n -I$M -o build/mut/$n/prova.exe prova_strumento.cpp build/mut/$n/strumento.cpp
	if ./build/mut/$n/prova.exe > build/mut/$n/esito.txt; then
		echo "mutazione $n: NON trovata  <-- prova cieca ($file: $a)"; cieche=$((cieche + 1))
	else
		echo "mutazione $n: trovata ($file: $a)"
	fi
done <<'MUT'
strumento.cpp|if (!presa\[i\] \&\& voce_attiva(s.voci\[i\]) \&\& s.voci\[i\].nota == nota) return i;|if (false) return i;
strumento.cpp|bool ok = classe == 0 ? !voce_attiva(s.voci\[i\])|bool ok = classe == 0 ? true
strumento.cpp|: classe == 1 ? !tasto_giu(s, i)|: classe == 1 ? true
strumento.cpp|s.orologio - s.eta\[i\] > s.orologio - s.eta\[migliore\]|s.orologio - s.eta[i] < s.orologio - s.eta[migliore]
strumento.cpp|if (tasto_giu(s, migliore)) s.note_rubate++;|
strumento.cpp|if (d2) { nota_on(s, d1, d2); break; }|nota_on(s, d1, d2); break;
strumento.cpp|if (s.pedale) s.tenuta\[i\] = true;|if (false) s.tenuta[i] = true;
strumento.cpp|if (s.tenuta\[i\]) { s.tenuta\[i\] = false; voce_rilascia(s.voci\[i\]);|if (s.tenuta[i]) { s.tenuta[i] = false;
strumento.cpp|\* BEND_SEMITONI \* 256) / 8192;|* BEND_SEMITONI * 256) / 4096;
strumento.cpp|v.scarto = s.bend;|v.scarto = 0;
strumento.cpp|d1 == 123) tutte_off(s);|d1 == 122) tutte_off(s);
strumento.cpp|if (x > 32767) { x = 32767; s.saturazioni++; }|if (x > 32767) { x = 32767; }
strumento.cpp|uscita\[2 \* i + 1\] = a_16(dx\[i\]);|uscita[2 * i + 1] = a_16(sx[i]);
strumento.cpp|return meta \* (2 \* k - (n - 1)) / (n - 1);|return meta * (2 * k - n) / (n - 1);
strumento.cpp|UNISONO_GUADAGNO\[n >= 8 ? 3 : n >= 4 ? 2 : n >= 2 ? 1 : 0\]|UNISONO_GUADAGNO[0]
strumento.cpp|int n = 1 << (s.suono.unisono \& 3);|int n = 1 + (s.suono.unisono \& 3);
strumento.cpp|		presa\[i\] = true;|
strumento.cpp|s.ultima_nota \* 256 : -1;|nota * 256 : -1;
strumento.cpp|	s.ultima_nota = nota;|
strumento.cpp|nota_on(s, d1, d2); break; }|nota_on(s, d1, 100); break; }
strumento.cpp|ingresso\[i\] = mix\[i\] >> 4;|ingresso[i] = mix[i] >> 5;
strumento.cpp|v.scarto_unisono = unisono_scarto(|v.scarto_unisono = 0 * unisono_scarto(
chorus.h|sx\[i\] = entrata\[i\] + (int32_t)(((int64_t)chorus_leggi(c, ra)|sx[i] = entrata[i] + (int32_t)(((int64_t)chorus_leggi(c, rb)
chorus.h|rb = m.opposte ? m.centro - spost : ra;|rb = m.opposte ? m.centro + spost : ra;
chorus.h|rb = m.opposte ? m.centro - spost : ra;|rb = m.centro - spost;
chorus.h|CHORUS_COPIA = 353;|CHORUS_COPIA = 256;
chorus.h|chorus_inc(9.73)|chorus_inc(8.0)
chorus.h|f = pos \& 0xFFFF;|f = 0;
chorus.h|c.linea\[(i + 1) \& CHORUS_MASCHERA\]|c.linea[(i - 1) \& CHORUS_MASCHERA]
chorus.h|chorus_leggi(c, rb) \* CHORUS_COPIA) >> 8);|chorus_leggi(c, rb) * CHORUS_COPIA) >> 9);
chorus.h|int32_t tri = (int32_t)(a >> 14) - 65536;|int32_t tri = (int32_t)(a >> 15) - 65536;
chorus.h|{ sx\[i\] = dx\[i\] = entrata\[i\]; continue; }|{ sx[i] = dx[i] = 0; continue; }
coda.h|>= (uint32_t)N) { persi|> (uint32_t)N) { persi
coda.h|if (c == testa.load(std::memory_order_acquire)) return false;|if (c > testa.load(std::memory_order_acquire)) return false;
MUT
if [ $cieche -ne 0 ]; then echo "PROVA DA CORREGGERE: $cieche mutazioni non trovate"; exit 1; fi
echo "tutte le mutazioni trovate"
