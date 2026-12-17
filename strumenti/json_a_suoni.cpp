// json_a_suoni.cpp - scrive le righe di SUONI_FABBRICA (firmware/strumento/suoni.h) da un banco JSON: importa
// il file con lo stesso codice dell'emulatore (emulatore/banchi_json.cpp) sopra i suoni di fabbrica attuali e
// stampa le 64 righe. Le memorie senza id nel file restano quelle di oggi.
//   json_a_suoni libro_juno/fabbrica_libro.json > righe.txt
#include <cstdio>
#include <fstream>
#include <sstream>
#include "banchi_json.h"

int main(int argc, char** argv)
{
	if (argc < 2) { fprintf(stderr, "uso: json_a_suoni BANCO.json\n"); return 1; }
	std::ifstream f(argv[1], std::ios::binary);
	std::stringstream ss; ss << f.rdbuf();
	static Memorie mm; memorie_fabbrica(mm);
	std::string e;
	int n = banco_json_importa(ss.str(), mm, e);
	if (n < 0) { fprintf(stderr, "errore: %s\n", e.c_str()); return 1; }
	fprintf(stderr, "%d suoni importati\n", n);
	for (int k = 0; k < NUM_SUONI; k++) {
		if (k % SUONI_PER_BANCO == 0) printf("\t// banco %d\n", k / SUONI_PER_BANCO + 1);
		char nome[16]; snprintf(nome, sizeof nome, "\"%s\",", mm.m[k].nome);
		printf("\triga(%-13s {", nome);
		for (int i = 0; i < NUM_PARAMETRI; i++) printf("%s%3d", i ? "," : "", mm.m[k].s.*PARAMETRI[i].campo);
		printf(" }),\n");
	}
	return 0;
}
