// coda.h - coda di messaggi da UN produttore a UN consumatore, senza blocchi (anello con indici atomici).
// Sul Pico: core 1 (USB-MIDI, encoder) -> core 0 (audio). Nell'emulatore: thread MIDI/finestra -> thread
// audio. Il consumatore la svuota all'inizio di ogni blocco audio. Se e' piena il messaggio si perde e si
// conta (meglio perdere una nota che fermare l'audio).

#pragma once
#include <stdint.h>
#include <atomic>

struct MessaggioMidi { uint8_t stato, d1, d2, libero; };

template <int N>					// N potenza di 2
struct Coda {
	MessaggioMidi m[N];
	std::atomic<uint32_t> testa{0};	// scrive il produttore
	std::atomic<uint32_t> coda{0};	// scrive il consumatore
	std::atomic<uint32_t> persi{0};

	bool metti(const MessaggioMidi& x)
	{
		uint32_t t = testa.load(std::memory_order_relaxed);
		if (t - coda.load(std::memory_order_acquire) >= (uint32_t)N) { persi.fetch_add(1, std::memory_order_relaxed); return false; }
		m[t & (N - 1)] = x;
		testa.store(t + 1, std::memory_order_release);
		return true;
	}

	bool prendi(MessaggioMidi& x)
	{
		uint32_t c = coda.load(std::memory_order_relaxed);
		if (c == testa.load(std::memory_order_acquire)) return false;
		x = m[c & (N - 1)];
		coda.store(c + 1, std::memory_order_release);
		return true;
	}
};
