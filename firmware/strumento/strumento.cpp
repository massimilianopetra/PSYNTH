// strumento.cpp - vedi strumento.h

#include "strumento.h"
#include "parametri.h"

void strumento_inizia(Strumento& s, const Suono& suono)
{
	s = Strumento();
	for (int i = 0; i < NUM_VOCI; i++) { s.eta[i] = 0; s.premuta[i] = false; s.tenuta[i] = false; s.unisono_n[i] = 1; s.unisono_k[i] = 0; s.parte[i] = 0; }
	for (uint32_t& z : s.chorus_zeri) z = 0;
	for (int p = 0; p < NUM_PARTI; p++) strumento_cambia_suono(s, p, suono);
}

void strumento_cambia_suono(Strumento& s, int parte, const Suono& suono)
{
	Parte& p = s.parti[parte & (NUM_PARTI - 1)];
	p.suono = suono;
	for (int i = 0; i < NUM_VOCI; i++) if (s.parte[i] == (parte & (NUM_PARTI - 1))) voce_imposta(s.voci[i], suono);
	lfo_imposta(p.lfo, suono.lfo_velocita, suono.lfo_ritardo, suono.lfo_forma);
}

int strumento_voci_attive(const Strumento& s)
{
	int n = 0;
	for (const auto& v : s.voci) n += voce_attiva(v);
	return n;
}

static bool tasto_giu(const Strumento& s, int i) { return s.premuta[i] || s.tenuta[i]; }

int32_t unisono_scarto(int k, int n, int desintonia)
{
	if (n <= 1) return 0;
	int32_t meta = profondita(desintonia, 128);				// 128 = mezzo semitono = 50 centesimi
	return meta * (2 * k - (n - 1)) / (n - 1);
}

// Sceglie una voce per una nota nuova della parte "pa", saltando quelle gia' prese (presa[i]):
// 1. una voce della stessa parte che sta gia' suonando la stessa nota (la si ripete, non si raddoppia);
// 2. una voce ferma: quella ferma da piu' tempo (le voci girano, come sugli analogici);
// 3. una voce in rilascio: quella rilasciata da piu' tempo;
// 4. una voce con il tasto giu': la piu' vecchia, di qualunque parte (nota rubata).
static int scegli_voce(Strumento& s, int pa, int nota, const bool* presa)
{
	for (int i = 0; i < NUM_VOCI; i++)
		if (!presa[i] && s.parte[i] == pa && voce_attiva(s.voci[i]) && s.voci[i].nota == nota) return i;
	int migliore = -1;
	for (int classe = 0; classe < 3 && migliore < 0; classe++)
		for (int i = 0; i < NUM_VOCI; i++) {
			if (presa[i]) continue;
			bool ok = classe == 0 ? !voce_attiva(s.voci[i])
					: classe == 1 ? !tasto_giu(s, i)
					: true;
			if (ok && (migliore < 0 || s.orologio - s.eta[i] > s.orologio - s.eta[migliore])) migliore = i;
		}
	if (tasto_giu(s, migliore)) s.note_rubate++;
	return migliore;
}

static void nota_on(Strumento& s, int pa, int nota, int velocita)
{
	Parte& p = s.parti[pa];
	bool tutte_su = true;
	for (int i = 0; i < NUM_VOCI; i++) if (s.parte[i] == pa && tasto_giu(s, i)) tutte_su = false;
	if (tutte_su && !p.suono.lfo_manuale) lfo_riparti(p.lfo);	// il ritardo dell'LFO riparte da una frase nuova
	int n = 1 << (p.suono.unisono & 3);
	int32_t da = p.suono.glide && p.ultima_nota >= 0 ? p.ultima_nota * 256 : -1;
	bool presa[NUM_VOCI] = {};
	for (int k = 0; k < n; k++) {
		int i = scegli_voce(s, pa, nota, presa);
		presa[i] = true;
		if (s.parte[i] != pa) {						// la voce passa a un'altra parte: prende il suo suono
			if (tasto_giu(s, i)) { s.premuta[i] = s.tenuta[i] = false; }
			s.parte[i] = (uint8_t)pa;
			voce_imposta(s.voci[i], p.suono);
		}
		voce_premi(s.voci[i], nota, velocita, da);
		s.unisono_n[i] = (uint8_t)n;
		s.unisono_k[i] = (uint8_t)k;
		s.premuta[i] = true;
		s.tenuta[i] = false;
		s.eta[i] = ++s.orologio;
	}
	p.ultima_nota = nota;
}

static void nota_off(Strumento& s, int pa, int nota)
{
	for (int i = 0; i < NUM_VOCI; i++)
		if (s.premuta[i] && s.parte[i] == pa && s.voci[i].nota == nota) {
			s.premuta[i] = false;
			if (s.parti[pa].pedale) s.tenuta[i] = true;
			else { voce_rilascia(s.voci[i]); s.eta[i] = ++s.orologio; }
		}
}

static void tutte_off(Strumento& s, int pa)
{
	for (int i = 0; i < NUM_VOCI; i++)
		if (s.parte[i] == pa && tasto_giu(s, i)) { s.premuta[i] = s.tenuta[i] = false; voce_rilascia(s.voci[i]); s.eta[i] = ++s.orologio; }
}

void strumento_midi(Strumento& s, uint8_t stato, uint8_t d1, uint8_t d2)
{
	d1 &= 0x7F; d2 &= 0x7F;
	const int pa = stato & (NUM_PARTI - 1);
	Parte& p = s.parti[pa];
	switch (stato & 0xF0) {
	case 0x90:
		if (d2) { nota_on(s, pa, d1, d2); break; }
		nota_off(s, pa, d1);						// velocita' 0 = nota rilasciata
		break;
	case 0x80:
		nota_off(s, pa, d1);
		break;
	case 0xE0:
		p.bend = (((int32_t)(d1 | d2 << 7) - 8192) * BEND_SEMITONI * 256) / 8192;
		break;
	case 0xB0:
		if (d1 == 1) {
			// LFO TRIG MAN: la rotella fa da pulsante LFO TRIG, il ritardo parte quando la si alza
			if (p.suono.lfo_manuale && p.modulazione == 0 && d2 > 0) lfo_riparti(p.lfo);
			p.modulazione = d2;
		}
		else if (d1 == 64) {						// pedale di sostegno
			p.pedale = d2 >= 64;
			if (!p.pedale)
				for (int i = 0; i < NUM_VOCI; i++)
					if (s.tenuta[i] && s.parte[i] == pa) { s.tenuta[i] = false; voce_rilascia(s.voci[i]); s.eta[i] = ++s.orologio; }
		}
		else if (d1 == 120 || d1 == 123) tutte_off(s, pa);	// tutto spento
		else if (d1 == CC_VOLUME) s.volume = d2;
		else if (d1 == CC_VOLUME_PARTE) p.volume = d2;
		else if (int i = parametro_per_cc(d1); i >= 0) {	// un parametro del suono (dal pannello o dal PC)
			Suono nuovo = p.suono;
			nuovo.*PARAMETRI[i].campo = parametro_da_cc(PARAMETRI[i], d2);
			strumento_cambia_suono(s, pa, nuovo);
		}
		break;
	default:
		break;
	}
}

void strumento_blocco(Strumento& s, int16_t* uscita)
{
	// una miscela per modo del chorus (0 = spento): ogni voce va in quella del suono della sua parte
	int32_t mix[NUM_MODI_CHORUS][VOCE_BLOCCO] = {};
	// le parti che hanno voci accese: solo per loro si prepara il suono del blocco (l'LFO gira per tutte)
	Suono suoni[NUM_PARTI];
	int32_t l[NUM_PARTI];
	bool usata[NUM_PARTI] = {};
	for (int i = 0; i < NUM_VOCI; i++) if (voce_attiva(s.voci[i])) usata[s.parte[i]] = true;
	for (int pa = 0; pa < NUM_PARTI; pa++) {
		Parte& p = s.parti[pa];
		// l'LFO gira sempre; il suo ritardo riparte alla prima nota dopo che tutti i tasti della parte erano su
		l[pa] = lfo_blocco(p.lfo, VOCE_BLOCCO);
		if (!usata[pa]) continue;
		// la modulazione aggiunge vibrato: si somma alla profondita' del suono (max 127)
		Suono& suono = suoni[pa];
		suono = p.suono;
		int vib = suono.vibrato + p.modulazione / 3;
		suono.vibrato = vib > 127 ? 127 : vib;
		if (suono.lfo_manuale && p.modulazione == 0) suono.vibrato = suono.lfo_filtro = 0;	// LFO TRIG MAN a riposo
	}
	for (int i = 0; i < NUM_VOCI; i++) {
		Voce& v = s.voci[i];
		if (!voce_attiva(v)) continue;
		const int pa = s.parte[i];
		const Parte& p = s.parti[pa];
		const Suono& suono = suoni[pa];
		v.scarto = p.bend;							// pitch bend della parte
		int n = s.unisono_n[i];						// unisono: desintonia (anche mentre suona) e volume
		v.scarto_unisono = unisono_scarto(s.unisono_k[i], n, suono.desintonia);
		int32_t g = UNISONO_GUADAGNO[n >= 8 ? 3 : n >= 4 ? 2 : n >= 2 ? 1 : 0];
		v.guadagno = p.volume == VOLUME_PARTE_UNO ? g : (int32_t)(((int64_t)g * volume_parte_guadagno(p.volume)) >> 15);
		int modo = suono.chorus >= 0 && suono.chorus < NUM_MODI_CHORUS ? suono.chorus : CHORUS_SPENTO;
		voce_blocco(v, suono, l[pa], mix[modo]);
	}
	// chorus: Q28 -> Q24, poi sinistro e destro; la miscela senza chorus va diritta ai due lati
	int32_t sx[VOCE_BLOCCO], dx[VOCE_BLOCCO];
	for (int i = 0; i < VOCE_BLOCCO; i++) sx[i] = dx[i] = mix[CHORUS_SPENTO][i] >> 4;
	for (int m = CHORUS_I; m < NUM_MODI_CHORUS; m++) {
		Chorus& c = s.chorus[m - 1];
		int32_t ingresso[VOCE_BLOCCO], csx[VOCE_BLOCCO], cdx[VOCE_BLOCCO];
		bool zero = true;
		for (int i = 0; i < VOCE_BLOCCO; i++) { ingresso[i] = mix[m][i] >> 4; if (ingresso[i]) zero = false; }
		uint32_t& z = s.chorus_zeri[m - 1];
		if (zero && z >= CHORUS_LUNGHEZZA) {
			// linea tutta a zero e niente in entrata: l'uscita e' zero e si muove solo l'LFO (la posizione di
			// scrittura non conta, la linea e' tutta uguale): stessi campioni che calcolandolo, a costo quasi
			// nullo (sul Pico girano solo i chorus usati)
			c.fase += CHORUS_VALORI[m].inc * (uint32_t)VOCE_BLOCCO;
			continue;
		}
		z = zero ? z + VOCE_BLOCCO : 0;
		chorus_blocco(c, m, ingresso, csx, cdx, VOCE_BLOCCO);
		for (int i = 0; i < VOCE_BLOCCO; i++) { sx[i] += csx[i]; dx[i] += cdx[i]; }
	}
	// uscita: Q24 -> 16 bit (1,0 con volume 127 = fondo scala). Con volume 100 una voce piena (picco ~0,57)
	// sta a circa -7 dB; tante voci insieme possono superare il massimo: si taglia e si conta (saturazioni)
	int32_t vol = (s.volume & 127) + ((s.volume & 127) == 127);
	auto a_16 = [&](int32_t q24) {
		int32_t x = (int32_t)(((int64_t)q24 * vol) >> 16);		// 1,0 * 128 -> 2^15
		if (x > 32767) { x = 32767; s.saturazioni++; }
		if (x < -32768) { x = -32768; s.saturazioni++; }
		return (int16_t)x;
	};
	for (int i = 0; i < VOCE_BLOCCO; i++) {
		uscita[2 * i] = a_16(sx[i]);
		uscita[2 * i + 1] = a_16(dx[i]);
	}
}
