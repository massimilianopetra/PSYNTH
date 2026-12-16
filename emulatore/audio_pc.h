// audio_pc.h - uscita audio dell'emulatore: WASAPI (modo condiviso, a eventi), con waveOut come riserva.
// Fa la parte del DMA dell'I2S del Pico: chiama "riempi" ogni volta che c'e' posto e controlla i buchi.

#pragma once
#include <atomic>
#include <stdint.h>
#include <string>

struct StatoAudio {
	std::string uscita = "-";					// che uscita si sta usando
	int buffer_campioni = 0;					// grandezza del buffer di Windows (latenza)
	int periodo_campioni = 0;					// ogni quanto Windows chiede dati
	std::atomic<uint32_t> buchi{0};				// volte in cui Windows ha trovato il buffer VUOTO
	std::atomic<uint64_t> campioni_dati{0};		// campioni consegnati
	std::atomic<uint64_t> campioni_suonati{0};	// campioni suonati secondo l'orologio del dispositivo
	std::string errore;
};

// riempi(uscita, campioni): campioni stereo 16 bit (multiplo di 16), sinistro e destro alternati
typedef void (*FunzioneRiempi)(int16_t* uscita, int campioni);

// gira finche' "fine" non diventa vera; prova WASAPI, se non va usa waveOut
void thread_audio_pc(FunzioneRiempi riempi, StatoAudio& stato, std::atomic<bool>& fine);
