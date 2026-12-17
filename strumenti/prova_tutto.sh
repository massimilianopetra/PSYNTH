#!/bin/sh
# prova_tutto.sh - lancia tutte le prove (con le mutazioni) e dice in una riga per ognuna come e' andata.
#   cd strumenti && sh prova_tutto.sh
cd "$(dirname "$0")"
esito=0
for s in prova_tabelle prova_oscillatore prova_voce prova_strumento prova_pannello prova_manopole prova_json; do
	if sh $s.sh > build/$s.txt 2>&1 && grep -q "tutte le mutazioni trovate" build/$s.txt; then
		echo "$s: bene"
	else
		echo "$s: PROBLEMA (dettagli in strumenti/build/$s.txt)"; esito=1
	fi
done
exit $esito
