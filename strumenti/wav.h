// wav.h - scrive un file WAV PCM 16 bit (solo sul PC, per ascoltare le prove).
#pragma once
#include <stdint.h>
#include <cstdio>
#include <cstdlib>
#include <vector>

// campioni gia' a 16 bit; canali 1 (mono) o 2 (stereo, campioni alternati sinistro/destro)
inline bool scrivi_wav(const char* nome, const std::vector<int16_t>& campioni, int canali, int frequenza)
{
	FILE* f = fopen(nome, "wb");
	if (!f) { printf("non riesco a scrivere %s\n", nome); return false; }
	uint32_t dati = (uint32_t)(campioni.size() * 2);
	auto u32 = [&](uint32_t v) { fwrite(&v, 4, 1, f); };
	auto u16 = [&](uint16_t v) { fwrite(&v, 2, 1, f); };
	fwrite("RIFF", 1, 4, f); u32(36 + dati); fwrite("WAVE", 1, 4, f);
	fwrite("fmt ", 1, 4, f); u32(16); u16(1); u16((uint16_t)canali); u32((uint32_t)frequenza);
	u32((uint32_t)(frequenza * canali * 2)); u16((uint16_t)(canali * 2)); u16(16);
	fwrite("data", 1, 4, f); u32(dati);
	fwrite(campioni.data(), 2, campioni.size(), f);
	fclose(f);
	return true;
}

// scrive campioni Q28 portando il picco a -1 dB (solo per l'ascolto sul PC); restituisce il picco (Q28)
inline int32_t scrivi_wav_normalizzato(const char* nome, const std::vector<int32_t>& x, int frequenza)
{
	int32_t picco = 1;
	for (int32_t v : x) if (abs(v) > picco) picco = abs(v);
	double g = 0.891 * 32767.0 / picco;
	std::vector<int16_t> out(x.size());
	for (size_t i = 0; i < x.size(); i++) out[i] = (int16_t)(x[i] * g + (x[i] >= 0 ? 0.5 : -0.5));
	return scrivi_wav(nome, out, 1, frequenza) ? picco : 0;
}

// da Q28 (1,0 = 2^28) a 16 bit: 1,0 -> 16384 (-6 dB dal massimo), con limitazione
inline int16_t q28_a_16(int32_t v)
{
	int32_t s = v >> 14;
	if (s > 32767) s = 32767;
	if (s < -32768) s = -32768;
	return (int16_t)s;
}
