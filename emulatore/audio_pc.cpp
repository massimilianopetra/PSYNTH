// audio_pc.cpp - vedi audio_pc.h
//
// WASAPI in modo condiviso, a eventi: Windows segnala un evento a ogni "periodo" del suo motore audio
// (di solito 10 ms); a ogni segnale si chiede quanti campioni sono ancora in coda (padding) e si riempie
// il resto del buffer. Quando resta senza dati il motore di Windows NON svuota la coda: ferma l'orologio
// del dispositivo e suona silenzio (provato con un calcolo rallentato apposta, --prova-audio-lenta: il
// padding non arriva mai a 0). Il BUCO si vede quindi dal ritardo dell'orologio audio rispetto al tempo
// vero: se tra due eventi (circa 10 ms) cresce di piu' di 5 ms, si e' sentito un buco e si conta. Il formato e' il nostro (48 kHz, 16 bit, stereo): se il motore di
// Windows lavora in un altro formato lo converte lui (AUTOCONVERTPCM).
//
// Riserva: waveOut con 8 buffer da 256 campioni; i buchi si contano dalla posizione di riproduzione.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <avrt.h>
#include <cstdio>
#include "audio_pc.h"

static const int FREQ = 48000;
static const int PASSO = 16;					// i campioni si chiedono a multipli del blocco della voce

#ifndef AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM
#define AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM 0x80000000
#endif
#ifndef AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY
#define AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY 0x08000000
#endif

template <class T> static void libera(T*& p) { if (p) { p->Release(); p = nullptr; } }

static bool wasapi(FunzioneRiempi riempi, StatoAudio& st, std::atomic<bool>& fine)
{
	IMMDeviceEnumerator* elenco = nullptr;
	IMMDevice* disp = nullptr;
	IAudioClient* client = nullptr;
	IAudioRenderClient* render = nullptr;
	IAudioClock* orologio = nullptr;
	HANDLE evento = nullptr;
	bool ok = false;
	char err[160] = "";

	WAVEFORMATEX f{};
	f.wFormatTag = WAVE_FORMAT_PCM; f.nChannels = 2; f.nSamplesPerSec = FREQ;
	f.wBitsPerSample = 16; f.nBlockAlign = 4; f.nAvgBytesPerSec = FREQ * 4;
	UINT32 dimensione = 0;
	UINT64 freq_orologio = 1;
	HRESULT hr;

#define PROVA(x, cosa) do { hr = (x); if (FAILED(hr)) { snprintf(err, sizeof err, "WASAPI: %s (errore %08lX)", cosa, (unsigned long)hr); goto fuori; } } while (0)
	PROVA(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void**)&elenco), "nessun elenco dei dispositivi");
	PROVA(elenco->GetDefaultAudioEndpoint(eRender, eConsole, &disp), "nessuna uscita audio predefinita");
	PROVA(disp->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, (void**)&client), "uscita non attivabile");
	PROVA(client->Initialize(AUDCLNT_SHAREMODE_SHARED,
							 AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
							 200000, 0, &f, nullptr), "formato 48 kHz 16 bit stereo rifiutato");	// 20 ms di buffer
	evento = CreateEvent(nullptr, FALSE, FALSE, nullptr);
	PROVA(client->SetEventHandle(evento), "evento");
	PROVA(client->GetBufferSize(&dimensione), "grandezza del buffer");
	PROVA(client->GetService(__uuidof(IAudioRenderClient), (void**)&render), "servizio di scrittura");
	PROVA(client->GetService(__uuidof(IAudioClock), (void**)&orologio), "orologio");
	orologio->GetFrequency(&freq_orologio);
	{
		REFERENCE_TIME periodo = 0, minimo = 0;
		client->GetDevicePeriod(&periodo, &minimo);
		st.periodo_campioni = (int)(periodo * FREQ / 10000000);
	}
	st.buffer_campioni = (int)dimensione;
	st.uscita = "WASAPI condiviso";

	{
		// riempimento: tutto il posto libero, a multipli di 16 campioni
		int avvio = 10;					// i primi eventi (~100 ms): l'orologio parte in ritardo, non e' un buco
		double ritardo_prima = 0;			// campioni che l'orologio audio e' indietro rispetto al tempo vero
		auto scrivi = [&](bool contare_buchi) -> bool {
			UINT64 pos = 0, qpc = 0;			// qpc = istante della lettura, in unita' di 100 ns
			if (contare_buchi && SUCCEEDED(orologio->GetPosition(&pos, &qpc))) {
				double suonati = (double)pos * FREQ / freq_orologio;
				double ritardo = (double)qpc * FREQ / 1e7 - suonati;
				if (avvio == 0 && ritardo - ritardo_prima > FREQ / 200) st.buchi++;	// 5 ms di silenzio in piu'
				ritardo_prima = ritardo;
				if (avvio > 0) avvio--;
			}
			UINT32 in_coda = 0;
			if (FAILED(client->GetCurrentPadding(&in_coda))) return false;
			UINT32 libero = dimensione - in_coda;
			libero -= libero % PASSO;
			if (libero == 0) return true;
			BYTE* dati = nullptr;
			if (FAILED(render->GetBuffer(libero, &dati))) return false;
			riempi((int16_t*)dati, (int)libero);
			render->ReleaseBuffer(libero, 0);
			st.campioni_dati += libero;
			if (SUCCEEDED(orologio->GetPosition(&pos, nullptr))) st.campioni_suonati = pos * FREQ / freq_orologio;
			return true;
		};
		if (!scrivi(false)) { snprintf(err, sizeof err, "WASAPI: primo riempimento"); goto fuori; }
		DWORD compito = 0;
		HANDLE av = AvSetMmThreadCharacteristicsA("Pro Audio", &compito);
		PROVA(client->Start(), "avvio");
		ok = true;
		while (!fine) {
			if (WaitForSingleObject(evento, 200) != WAIT_OBJECT_0) { st.buchi++; continue; }	// niente evento: guaio
			if (!scrivi(true)) { snprintf(err, sizeof err, "WASAPI: uscita persa (dispositivo cambiato?)"); break; }
		}
		client->Stop();
		if (av) AvRevertMmThreadCharacteristics(av);
	}
fuori:
#undef PROVA
	if (err[0]) st.errore = err;
	libera(orologio); libera(render); libera(client); libera(disp); libera(elenco);
	if (evento) CloseHandle(evento);
	return ok;
}

static void wave_out(FunzioneRiempi riempi, StatoAudio& st, std::atomic<bool>& fine)
{
	const int N = 8, C = 256;
	WAVEFORMATEX f{};
	f.wFormatTag = WAVE_FORMAT_PCM; f.nChannels = 2; f.nSamplesPerSec = FREQ;
	f.wBitsPerSample = 16; f.nBlockAlign = 4; f.nAvgBytesPerSec = FREQ * 4;
	HANDLE evento = CreateEvent(nullptr, FALSE, FALSE, nullptr);
	HWAVEOUT wo;
	if (waveOutOpen(&wo, WAVE_MAPPER, &f, (DWORD_PTR)evento, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) {
		st.errore += st.errore.empty() ? "" : " / ";
		st.errore += "nessuna uscita audio";
		return;
	}
	st.uscita = "waveOut (riserva)";
	st.buffer_campioni = N * C;
	st.periodo_campioni = C;
	static int16_t dati[N][C * 2];
	WAVEHDR h[N] = {};
	auto invia = [&](int i) {
		riempi(dati[i], C);
		st.campioni_dati += C;
		h[i].lpData = (LPSTR)dati[i]; h[i].dwBufferLength = sizeof dati[i]; h[i].dwFlags = 0;
		waveOutPrepareHeader(wo, &h[i], sizeof h[i]);
		waveOutWrite(wo, &h[i], sizeof h[i]);
	};
	for (int i = 0; i < N; i++) invia(i);
	while (!fine) {
		WaitForSingleObject(evento, 50);
		MMTIME mt{}; mt.wType = TIME_SAMPLES;
		if (waveOutGetPosition(wo, &mt, sizeof mt) == MMSYSERR_NOERROR && mt.wType == TIME_SAMPLES) {
			st.campioni_suonati = mt.u.sample;
			if (st.campioni_suonati >= st.campioni_dati) st.buchi++;	// ha suonato tutto quello che aveva
		}
		for (int i = 0; i < N; i++)
			if (h[i].dwFlags & WHDR_DONE) { waveOutUnprepareHeader(wo, &h[i], sizeof h[i]); invia(i); }
	}
	waveOutReset(wo);
	for (int i = 0; i < N; i++) waveOutUnprepareHeader(wo, &h[i], sizeof h[i]);
	waveOutClose(wo);
}

void thread_audio_pc(FunzioneRiempi riempi, StatoAudio& st, std::atomic<bool>& fine)
{
	CoInitializeEx(nullptr, COINIT_MULTITHREADED);
	SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
	if (!wasapi(riempi, st, fine) && !fine) wave_out(riempi, st, fine);
	CoUninitialize();
}
