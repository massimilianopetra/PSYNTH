// strumento.cpp - vedi strumento.h

#include "strumento.h"
#include "parametri.h"

void strumento_inizia(Strumento& s, const Suono& suono)
{
	s = Strumento();
	for (int i = 0; i < NUM_VOCI; i++) { s.eta[i] = 0; s.premuta[i] = false; s.tenuta[i] = false; }
	strumento_cambia_suono(s, suono);
}

void strumento_cambia_suono(Strumento& s, const Suono& suono)
{
	s.suono = suono;
	for (auto& v : s.voci) voce_imposta(v, suono);
	lfo_imposta(s.lfo, suono.lfo_velocita, suono.lfo_ritardo);
}

int strumento_voci_attive(const Strumento& s)
{
	int n = 0;
	for (const auto& v : s.voci) n += voce_attiva(v);
	return n;
}

static bool tasto_giu(const Strumento& s, int i) { return s.premuta[i] || s.tenuta[i]; }

// Sceglie la voce per una nota nuova:
// 1. la voce che sta gia' suonando la stessa nota (la si ripete, non si raddoppia);
// 2. una voce ferma: quella ferma da piu' tempo (le voci girano, come sugli analogici);
// 3. una voce in rilascio: quella rilasciata da piu' tempo;
// 4. una voce con il tasto giu': la piu' vecchia (nota rubata).
static int scegli_voce(Strumento& s, int nota)
{
	for (int i = 0; i < NUM_VOCI; i++)
		if (voce_attiva(s.voci[i]) && s.voci[i].nota == nota) return i;
	int migliore = -1;
	for (int classe = 0; classe < 3 && migliore < 0; classe++)
		for (int i = 0; i < NUM_VOCI; i++) {
			bool ok = classe == 0 ? !voce_attiva(s.voci[i])
					: classe == 1 ? !tasto_giu(s, i)
					: true;
			if (ok && (migliore < 0 || s.orologio - s.eta[i] > s.orologio - s.eta[migliore])) migliore = i;
		}
	if (tasto_giu(s, migliore)) s.note_rubate++;
	return migliore;
}

static void nota_on(Strumento& s, int nota)
{
	bool tutte_su = true;
	for (int i = 0; i < NUM_VOCI; i++) if (tasto_giu(s, i)) tutte_su = false;
	if (tutte_su) lfo_riparti(s.lfo);				// il ritardo dell'LFO riparte da una frase nuova
	int i = scegli_voce(s, nota);
	voce_premi(s.voci[i], nota);
	s.premuta[i] = true;
	s.tenuta[i] = false;
	s.eta[i] = ++s.orologio;
}

static void nota_off(Strumento& s, int nota)
{
	for (int i = 0; i < NUM_VOCI; i++)
		if (s.premuta[i] && s.voci[i].nota == nota) {
			s.premuta[i] = false;
			if (s.pedale) s.tenuta[i] = true;
			else { voce_rilascia(s.voci[i]); s.eta[i] = ++s.orologio; }
		}
}

static void tutte_off(Strumento& s)
{
	for (int i = 0; i < NUM_VOCI; i++)
		if (tasto_giu(s, i)) { s.premuta[i] = s.tenuta[i] = false; voce_rilascia(s.voci[i]); s.eta[i] = ++s.orologio; }
}

void strumento_midi(Strumento& s, uint8_t stato, uint8_t d1, uint8_t d2)
{
	d1 &= 0x7F; d2 &= 0x7F;
	switch (stato & 0xF0) {
	case 0x90:
		if (d2) { nota_on(s, d1); break; }
		nota_off(s, d1);							// velocita' 0 = nota rilasciata
		break;
	case 0x80:
		nota_off(s, d1);
		break;
	case 0xE0:
		s.bend = (((int32_t)(d1 | d2 << 7) - 8192) * BEND_SEMITONI * 256) / 8192;
		break;
	case 0xB0:
		if (d1 == 1) s.modulazione = d2;
		else if (d1 == 64) {						// pedale di sostegno
			s.pedale = d2 >= 64;
			if (!s.pedale)
				for (int i = 0; i < NUM_VOCI; i++)
					if (s.tenuta[i]) { s.tenuta[i] = false; voce_rilascia(s.voci[i]); s.eta[i] = ++s.orologio; }
		}
		else if (d1 == 120 || d1 == 123) tutte_off(s);	// tutto spento
		else if (d1 == CC_VOLUME) s.volume = d2;
		else if (int i = parametro_per_cc(d1); i >= 0) {	// un parametro del suono (dal pannello o dal PC)
			Suono nuovo = s.suono;
			nuovo.*PARAMETRI[i].campo = parametro_da_cc(PARAMETRI[i], d2);
			strumento_cambia_suono(s, nuovo);
		}
		break;
	default:
		break;
	}
}

void strumento_blocco(Strumento& s, int16_t* uscita)
{
	int32_t mix[VOCE_BLOCCO] = {};
	int32_t l = lfo_blocco(s.lfo, VOCE_BLOCCO);
	// la modulazione aggiunge vibrato: si somma alla profondita' del suono (max 127)
	Suono suono = s.suono;
	int vib = suono.vibrato + s.modulazione / 3;
	suono.vibrato = vib > 127 ? 127 : vib;
	for (auto& v : s.voci) {
		v.scarto = s.bend;							// pitch bend, uguale per tutte le voci
		voce_blocco(v, suono, l, mix);
	}
	// miscela: Q28 -> 16 bit (1,0 con volume 127 = fondo scala). Con volume 100 una voce piena (picco ~0,57)
	// sta a circa -7 dB; tante voci
	// insieme possono superare il massimo: si taglia e si conta (saturazioni)
	int32_t vol = (s.volume & 127) + ((s.volume & 127) == 127);
	for (int i = 0; i < VOCE_BLOCCO; i++) {
		int32_t x = (int32_t)(((int64_t)mix[i] * vol) >> 20);		// 1,0 * 128 -> 2^15
		if (x > 32767) { x = 32767; s.saturazioni++; }
		if (x < -32768) { x = -32768; s.saturazioni++; }
		uscita[2 * i] = (int16_t)x;
		uscita[2 * i + 1] = (int16_t)x;						// mono per ora: lo stereo arrivera' col chorus
	}
}
