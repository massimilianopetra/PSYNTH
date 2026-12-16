// monitor_midi.cpp - elenca gli ingressi MIDI di Windows e mostra i messaggi che arrivano.
// Serve a vedere cosa manda la tastiera (Akai MPK mini mk3): tasti, manopole, pad, joystick.
//
//   monitor_midi            elenca i dispositivi e apre il primo che contiene "MPK" (o il primo in assoluto)
//   monitor_midi N          apre il dispositivo numero N
//   (si esce con Ctrl+C)
//
// Compilare da emulatore/ (Git Bash):
//   PATH=/c/msys64/mingw64/bin:$PATH g++ -O2 -Wall -std=c++17 monitor_midi.cpp -o monitor_midi.exe -static -lwinmm

#include <windows.h>
#include <mmsystem.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

static DWORD inizio;

static const char* nome_nota(int n)
{
	static const char* nomi[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
	static char buf[8];
	snprintf(buf, sizeof buf, "%s%d", nomi[n % 12], n / 12 - 1);
	return buf;
}

static void CALLBACK ricevi(HMIDIIN, UINT msg, DWORD_PTR, DWORD_PTR p1, DWORD_PTR p2)
{
	if (msg != MIM_DATA) return;
	int st = p1 & 0xFF, d1 = (p1 >> 8) & 0x7F, d2 = (p1 >> 16) & 0x7F;
	int canale = (st & 0x0F) + 1;
	double t = ((DWORD)p2) / 1000.0;
	switch (st & 0xF0) {
	case 0x90: if (d2) { printf("%8.3f  can %2d  NOTA ON   %-4s (%3d) velocita' %3d\n", t, canale, nome_nota(d1), d1, d2); break; }
		/* velocita' 0 = nota off */ [[fallthrough]];
	case 0x80: printf("%8.3f  can %2d  NOTA OFF  %-4s (%3d)\n", t, canale, nome_nota(d1), d1); break;
	case 0xB0: printf("%8.3f  can %2d  CONTROLLO %3d = %3d\n", t, canale, d1, d2); break;
	case 0xE0: printf("%8.3f  can %2d  PITCH BEND %+6d\n", t, canale, (d1 | d2 << 7) - 8192); break;
	case 0xC0: printf("%8.3f  can %2d  PROGRAMMA %3d\n", t, canale, d1); break;
	case 0xD0: printf("%8.3f  can %2d  AFTERTOUCH %3d\n", t, canale, d1); break;
	case 0xA0: printf("%8.3f  can %2d  AFTERTOUCH nota %3d = %3d\n", t, canale, d1, d2); break;
	default:   if (st != 0xF8 && st != 0xFE) printf("%8.3f  messaggio di sistema %02X\n", t, st); break;
	}
	fflush(stdout);
}

int main(int argc, char** argv)
{
	UINT n = midiInGetNumDevs();
	printf("Ingressi MIDI: %u\n", n);
	int scelto = -1;
	for (UINT i = 0; i < n; i++) {
		MIDIINCAPSA c;
		if (midiInGetDevCapsA(i, &c, sizeof c) != MMSYSERR_NOERROR) continue;
		printf("  %u: %s\n", i, c.szPname);
		if (scelto < 0 && strstr(c.szPname, "MPK")) scelto = (int)i;
	}
	if (argc > 1) scelto = atoi(argv[1]);
	if (scelto < 0 && n > 0) scelto = 0;
	if (argc > 1 && strcmp(argv[1], "elenco") == 0) return 0;
	if (scelto < 0) { printf("Nessun ingresso MIDI: la tastiera e' collegata?\n"); return 1; }

	HMIDIIN h;
	if (midiInOpen(&h, (UINT)scelto, (DWORD_PTR)ricevi, 0, CALLBACK_FUNCTION) != MMSYSERR_NOERROR) {
		printf("Non riesco ad aprire l'ingresso %d (e' usato da un altro programma?)\n", scelto);
		return 1;
	}
	inizio = GetTickCount();
	midiInStart(h);
	printf("Aperto l'ingresso %d. Suona tasti, gira le manopole, premi i pad, muovi il joystick. Ctrl+C per uscire.\n\n", scelto);
	for (;;) Sleep(1000);
}
