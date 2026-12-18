// suona_prove.cpp - suona con il NOSTRO motore (firmware/motore, senza cambiarlo) le stesse prove delle
// registrazioni del Juno-60 vero (resource/juno60_registrazioni, piano di prova TestPlan/Juno60_ToneTestPlan.xlsx),
// per misurarle con misura.py e confrontarle. Solo un attrezzo sul PC.
//
//   suona_prove GRUPPO CARTELLA -> scrive in CARTELLA un WAV per prova, con lo stesso nome della registrazione
//                                  (mono, 48 kHz, 16 bit). GRUPPO: dco (resource/.../DCO) o inviluppo
//                                  (resource/.../Envelope: attacco, decadimento, rilascio, PWM dall'inviluppo)
//
// Impostazioni di base del piano di prova ("il suono piu' semplice"), tradotte nei nostri parametri:
//   LFO 0, PWM manuale 0, solo l'impulso acceso, sub 0, rumore 0, HPF 0, LPF 10, RES 0, ENV 0, LFO->VCF 0,
//   tastiera 0, VCA GATE, LEVEL 0 (il centro), ADSR 5/5/5/5 (con GATE non conta), chorus spento.
// Cursori 0-10 -> 0-127 come i suoni di fabbrica (5 -> 64). VCA LEVEL -5...+5 -> 0...127 (0 -> 64).
// Note: "La basso" = A2 (MIDI 45), "La centrale" = A4 (69), "La alto" = A6 (93), misurati sulle registrazioni
// con l'ottava al centro (con l'ottava in basso / in alto le stesse note suonano un'ottava sotto / sopra).
// Ogni nota e' tenuta 2 s, poi 0,5 s di silenzio. Il guadagno e' fisso (niente normalizzazione): i livelli
// fra i file restano confrontabili come nelle registrazioni (che hanno il volume fermo per tutte le prove).

#include <cstdio>
#include <string>
#include <vector>
#include "voce.h"
#include "chorus.h"
#include "wav.h"

static int cursore(double v) { return (int)(v * 127.0 / 10.0 + 0.5); }	// 0-10 -> 0-127

static Suono base()
{
	Suono s;
	s.forma = ONDA_IMPULSO; s.larghezza = 0; s.pwm = PWM_FISSA;
	s.sub = 0; s.rumore = 0; s.ottava = 1; s.glide = 0;
	s.livello = 64;
	s.passa_alto = 0; s.taglio = 127; s.risonanza = 0; s.inviluppo_filtro = 0; s.inviluppo_inverso = 0;
	s.lfo_filtro = 0; s.tastiera = 0; s.velocita_filtro = 0;
	s.attacco = s.decadimento = s.sostegno = s.rilascio = cursore(5);
	s.f_attacco = s.f_decadimento = s.f_sostegno = s.f_rilascio = cursore(5);
	s.inviluppo_unico = 1; s.vca_porta = 1; s.velocita_volume = 0;
	s.lfo_velocita = 0; s.lfo_ritardo = 0; s.lfo_manuale = 0; s.vibrato = 0;
	s.unisono = 0; s.desintonia = 0; s.chorus = 0;
	return s;
}

// prima = silenzio prima della nota, secondi = tasto premuto, coda = dopo il rilascio (tutti in secondi)
static bool suona(const std::string& cartella, const char* nome, const Suono& s, int nota, double secondi = 2.0,
				  double coda = 0.5, double prima = 0.0)
{
	static Voce v;
	v = Voce();
	voce_imposta(v, s);
	Lfo lfo;												// come strumento_blocco: uno per blocco, riparte alla nota
	lfo_imposta(lfo, s.lfo_velocita, s.lfo_ritardo, s.lfo_forma);
	lfo_riparti(lfo);
	std::vector<int16_t> out((size_t)(prima * FREQ_CAMPIONAMENTO), 0);
	voce_premi(v, nota, 100);
	const long premuto = (long)(secondi * FREQ_CAMPIONAMENTO), totale = premuto + (long)(coda * FREQ_CAMPIONAMENTO);
	bool rilasciato = false;
	int32_t mix[VOCE_BLOCCO];
	for (long k = 0; k < totale; k += VOCE_BLOCCO) {
		if (!rilasciato && k >= premuto) { voce_rilascia(v); rilasciato = true; }	// al blocco piu' vicino
		for (int i = 0; i < VOCE_BLOCCO; i++) mix[i] = 0;
		voce_blocco(v, s, lfo_blocco(lfo, VOCE_BLOCCO), mix);
		for (int i = 0; i < VOCE_BLOCCO; i++) out.push_back(q28_a_16(mix[i]));
	}
	std::string percorso = cartella + "/" + nome + ".wav";
	return scrivi_wav(percorso.c_str(), out, 1, FREQ_CAMPIONAMENTO);
}

// ---------------------------------------------------------------- inviluppo
// Piano di prova, scheda "Envelope": impostazioni di base con il VCA in modo ENV, La centrale. ADSR di base
// 5/5/5/5; ogni prova cambia un cursore. Tempo del tasto premuto ricavato dalle registrazioni (il piano dice
// "4 s", "3 s", "15 s", "1 s o meno": il dito non e' preciso) per avere coppie di WAV simili da ascoltare; le
// misure di misura_inviluppo.py non dipendono da questo tempo. Coda dopo il rilascio secondo il cursore R.
static double coda_rilascio(double r) { return r < 1 ? 0.5 : r < 3 ? 1.0 : r < 6 ? 3.0 : r < 8 ? 8.0 : 25.0; }

static int prove_inviluppo(const std::string& c)
{
	const int LA = 69;
	int fatti = 0;
	auto env = [](double a, double d, double so, double r) {
		Suono s = base();
		s.vca_porta = 0;
		s.attacco = cursore(a); s.decadimento = cursore(d); s.sostegno = cursore(so); s.rilascio = cursore(r);
		s.f_attacco = s.attacco; s.f_decadimento = s.decadimento; s.f_sostegno = s.sostegno; s.f_rilascio = s.rilascio;
		return s;
	};
	auto prova = [&](const char* nome, const Suono& s, double tenuto, double r) {
		fatti += suona(c, nome, s, LA, tenuto, coda_rilascio(r), 0.2);
	};
	// attacco (D 5, S 5, R 5), tasto tenuto ~3,95 s
	const double pos[5] = { 0, 2.5, 5, 7.5, 10 };
	const char* pn[5] = { "0", "2.5", "5", "7.5", "10" };
	for (int i = 0; i < 5; i++) prova((std::string("Juno 60 Attk=") + pn[i]).c_str(), env(pos[i], 5, 5, 5), 3.95, 5);
	// decadimento con S 0 (tenuto 4 s, 15 s per 7,5 e 10) e con S 5 (4 s, 17,9 s per 10)
	for (int i = 0; i < 5; i++) prova((std::string("Juno 60 Sus0Dcy=") + pn[i]).c_str(), env(5, pos[i], 0, 5), i < 3 ? 4.0 : 15.0, 5);
	prova("Juno 60 Sus5Dcy=0", env(5, 0, 5, 5), 4.0, 5);
	prova("Juno 60 Sus5Dcy=5", env(5, 5, 5, 5), 4.0, 5);
	prova("Juno 60 Sus5Dcy=10", env(5, 10, 5, 5), 17.9, 5);
	// rilascio con S 10 (tenuto ~2,95 s) e con S 5 (~3,1 s); poi attacco 10 interrotto a 0,69 s
	prova("Juno 60 Sus10DRel=0", env(5, 5, 10, 0), 2.95, 0);
	prova("Juno 60 Sus10DRel=2.5", env(5, 5, 10, 2.5), 2.95, 2.5);
	prova("Juno 60 Sus10Rel=5", env(5, 5, 10, 5), 2.95, 5);
	prova("Juno 60 Sus10Rel=7.5", env(5, 5, 10, 7.5), 3.1, 7.5);
	prova("Juno 60 Sus10Rel=10", env(5, 5, 10, 10), 3.3, 10);
	prova("Juno 60 Sus5Rel=0", env(5, 5, 5, 0), 3.2, 0);
	prova("Juno 60 Sus5Rel=5", env(5, 5, 5, 5), 2.95, 5);
	prova("Juno 60 Sus5Rel=10", env(5, 5, 5, 10), 3.3, 10);
	prova("Juno 60 Sus5Re10Attk10", env(10, 5, 5, 10), 0.69, 10);
	// PWM dall'inviluppo (ADSR 5/5/5/5, PWM ENV): cursore PWM 0 / 5 / 10, poi PWM 10 con S 0 e S 10
	auto pwm = [&](double larghezza, double so) {
		Suono s = env(5, 5, so, 5);
		s.forma = ONDA_IMPULSO; s.pwm = PWM_INVILUPPO; s.larghezza = cursore(larghezza);
		return s;
	};
	prova("Juno 60 PWM=0", pwm(0, 5), 3.9, 5);
	prova("Juno 60 PWM=5", pwm(5, 5), 3.9, 5);
	prova("Juno 60 PWM=10", pwm(10, 5), 3.9, 5);
	prova("Juno 60 PWM10Sus=0", pwm(10, 0), 0.35, 5);
	prova("Juno 60 PWM10Sus=10", pwm(10, 10), 4.0, 5);
	printf("%d prove dell'inviluppo scritte in %s\n", fatti, c.c_str());
	return fatti == 27 ? 0 : 1;		// 5 attacco + 8 decadimento + 9 rilascio + 5 PWM
}

// ---------------------------------------------------------------- filtro
// Piano di prova, scheda "Filter": impostazioni di base. LPF e RES: solo il dente di sega, La piu' basso
// (A1, 55 Hz, misurato sulle registrazioni). KYBD: le registrazioni hanno il taglio vicino a 5 (con KYBD 0
// ~1,1 kHz), non a 2,5 come dice il piano: si suona a 5; note A2 / A4 / A6. HPF: impulso al 50% (base),
// A2 e A4. Riferimenti a filtro aperto per le stesse note (dente di sega, LPF 10) con i nomi del Juno.
static int prove_filtro(const std::string& c)
{
	int fatti = 0;
	auto sega = [](double lpf) { Suono s = base(); s.forma = ONDA_SEGA; s.taglio = cursore(lpf); return s; };
	const char* pn[5] = { "0", "2.5", "5", "7.5", "10" };
	const double pos[5] = { 0, 2.5, 5, 7.5, 10 };
	for (int i = 0; i < 5; i++) fatti += suona(c, (std::string("Juno 60 LPF=") + pn[i]).c_str(), sega(pos[i]), 33);
	// RES: allo stesso taglio del Juno registrato (LPF 2,5 = 63 Hz; il nostro FREQ segue la taratura Roland,
	// 142 Hz a 2,5): cursore 21 = 63 Hz
	for (int i = 1; i < 5; i++) {
		Suono s = sega(2.5); s.taglio = 21; s.risonanza = cursore(pos[i]);
		fatti += suona(c, (std::string("Juno 60 LPF2.5 Res=") + pn[i]).c_str(), s, 33);
	}
	const int nota[3] = { 45, 69, 93 };
	const char* nn[3] = { "LowA", "MidA", "HiA" };
	for (int i = 0; i < 5; i++)
		for (int n = 0; n < 3; n++) {
			if ((i != 0 && i != 4) && n != 1) continue;
			Suono s = sega(5); s.tastiera = cursore(pos[i]);
			fatti += suona(c, (std::string("Juno 60 KeyT=") + pn[i] + " " + nn[n]).c_str(), s, nota[n]);
		}
	const char* rif[3] = { "LoA", "MidA", "HiA" };
	for (int n = 0; n < 3; n++) fatti += suona(c, (std::string("Juno 60 Saw8veMid") + rif[n]).c_str(), sega(10), nota[n]);
	for (int h = 0; h < 4; h++)
		for (int n = 0; n < 2; n++) {
			Suono s = base(); s.passa_alto = h;
			fatti += suona(c, (std::string("Juno 60 HPF=") + (char)('0' + h) + " " + nn[n]).c_str(), s, nota[n]);
		}
	// inviluppo -> filtro (scheda "Envelope"): base, ADSR 5/5/5/5, La centrale tenuto 4 s; riferimento: base
	fatti += suona(c, "Juno 60 Base Setting 2s", base(), 69);
	auto ef = [](double lpf, double env, bool neg, double so) {
		Suono s = base(); s.taglio = cursore(lpf); s.inviluppo_filtro = cursore(env); s.inviluppo_inverso = neg;
		s.sostegno = s.f_sostegno = cursore(so);
		return s;
	};
	fatti += suona(c, "Juno 60 LPF2.5Env=5", ef(2.5, 5, false, 5), 69, 4.0);
	fatti += suona(c, "Juno 60 LPF2.5Env=10", ef(2.5, 10, false, 5), 69, 4.0);
	fatti += suona(c, "Juno 60 LPF2.5Env10Sus0", ef(2.5, 10, false, 0), 69, 4.0);
	fatti += suona(c, "Juno 60 LPF2.5Env10Sus10", ef(2.5, 10, false, 10), 69, 4.0);
	fatti += suona(c, "Juno 60 LPF5Env=5", ef(5, 5, false, 5), 69, 4.0);
	fatti += suona(c, "Juno 60 LPF5Env=10", ef(5, 10, false, 5), 69, 4.0);
	fatti += suona(c, "Juno 60 LPF5NegEnv=5", ef(5, 5, true, 5), 69, 4.0);
	fatti += suona(c, "Juno 60 LPF5NegEnv=10", ef(5, 10, true, 5), 69, 4.0);
	fatti += suona(c, "Juno 60 LPF10NegEnv=5", ef(10, 5, true, 5), 69, 4.0);
	fatti += suona(c, "Juno 60 LPF10NegEnv=10", ef(10, 10, true, 5), 69, 4.0);
	printf("%d prove del filtro scritte in %s\n", fatti, c.c_str());
	return fatti == 40 ? 0 : 1;		// 5 LPF + 4 RES + 9 KYBD + 3 riferimenti + 8 HPF + 1 + 10 inviluppo
}

// LFO (resource/.../LFO, piano di prova foglio 5): La centrale, LFO TRIG AUTO, ritardo 0, velocita' 2,1 (~1 Hz)
// salvo dove indicato. Dalle registrazioni (misura_lfo.py) si vede come erano messi i cursori non scritti:
//   Rate e Delay: vibrato (DCO LFO) a 10; Delay con la velocita' a 10 (22 Hz);
//   "PWM man Mod X": vibrato 10, PWM manuale X;  "PWM 5 LFO Mod X": PWM 5 mosso dall'LFO, vibrato X;
//   filtro: FREQ 5 (o 2,5), VCF LFO X (il poco vibrato delle registrazioni, ~0,2 semitoni, non conta). Il Juno
//   registrato ha FREQ 5 = 1290 Hz e 2,5 = 63 Hz, il nostro (tarato come le Service Notes) e' ~1,1 ottave piu'
//   aperto: per misurare l'escursione alle stesse condizioni si suona allo stesso taglio (cursori 4,36 e 1,66).
static int prove_lfo(const std::string& c)
{
	const int LA = 69;
	int fatti = 0;
	const double pos[5] = { 0, 2.5, 5, 7.5, 10 };
	const char* pn[5] = { "0", "2.5", "5", "7.5", "10" };
	auto lfo = [](double vel, double vib) { Suono s = base(); s.lfo_velocita = cursore(vel); s.vibrato = cursore(vib); return s; };
	for (int i = 0; i < 5; i++) fatti += suona(c, (std::string("Juno 60 LFO mod Rate ") + pn[i]).c_str(), lfo(pos[i], 10), LA);
	for (int i : { 0, 2, 4 }) fatti += suona(c, (std::string("Juno 60 LFO 2.1 DCOmod ") + pn[i]).c_str(), lfo(2.1, pos[i]), LA);
	for (int i = 1; i < 5; i++) {
		Suono s = lfo(10, 10); s.lfo_ritardo = cursore(pos[i]);
		fatti += suona(c, (std::string("Juno 60 LFO Delay ") + pn[i]).c_str(), s, LA, 5.0);
	}
	for (int i : { 0, 1, 3, 4 }) {
		Suono s = lfo(2.1, 10); s.larghezza = cursore(pos[i]); s.pwm = PWM_FISSA;
		fatti += suona(c, (std::string("Juno 60 LFO rate=2.1 PWM man Mod ") + pn[i]).c_str(), s, LA);
	}
	for (int i = 0; i < 5; i++) {
		Suono s = lfo(2.1, pos[i]); s.larghezza = cursore(5); s.pwm = PWM_LFO;
		fatti += suona(c, (std::string("Juno 60LFO rate=2.1 PWM 5 LFO Mod ") + pn[i]).c_str(), s, LA);
	}
	for (int i = 0; i < 5; i++) {
		Suono s = lfo(2.1, 0); s.taglio = cursore(4.36); s.lfo_filtro = cursore(pos[i]);
		fatti += suona(c, (std::string("Juno 60 Filter Freq=5 LFO Mod ") + pn[i]).c_str(), s, LA);
	}
	{ Suono s = lfo(2.1, 0); s.taglio = cursore(1.66); s.lfo_filtro = cursore(10); fatti += suona(c, "Juno 60 Filter Freq=2.5 LFO Mod 10", s, LA); }
	printf("%d prove dell'LFO scritte in %s\n", fatti, c.c_str());
	return fatti == 27 ? 0 : 1;		// 5 velocita' + 3 vibrato + 4 ritardo + 4 PWM manuale + 5 PWM LFO + 6 filtro
}

// chorus (resource/.../Chorus): La basso (A2) tenuto 4 s, dente di sega o impulso (quadra), chorus spento /
// I / II / I+II. Stereo come strumento_blocco: miscela Q28 -> Q24 -> chorus -> 16 bit (volume fisso).
static int prove_chorus(const std::string& c)
{
	int fatti = 0;
	const char* nomi[4] = { "0", "1", "2", "1+2" };
	for (int forma = 0; forma < 2; forma++)
		for (int m = 0; m < 4; m++) {
			Suono s = base(); if (forma == 0) s.forma = ONDA_SEGA;
			static Voce v; v = Voce(); voce_imposta(v, s); voce_premi(v, 45, 100);
			static Chorus ch; ch = Chorus();
			std::vector<int16_t> out;
			const long premuto = (long)(4.0 * FREQ_CAMPIONAMENTO), totale = premuto + FREQ_CAMPIONAMENTO / 2;
			int32_t mix[VOCE_BLOCCO], in[VOCE_BLOCCO], sx[VOCE_BLOCCO], dx[VOCE_BLOCCO];
			bool rilasciato = false;
			for (long k = 0; k < totale; k += VOCE_BLOCCO) {
				if (!rilasciato && k >= premuto) { voce_rilascia(v); rilasciato = true; }
				for (int i = 0; i < VOCE_BLOCCO; i++) mix[i] = 0;
				voce_blocco(v, s, 0, mix);
				for (int i = 0; i < VOCE_BLOCCO; i++) in[i] = mix[i] >> 4;
				chorus_blocco(ch, m, in, sx, dx, VOCE_BLOCCO);
				for (int i = 0; i < VOCE_BLOCCO; i++) { out.push_back(q28_a_16(sx[i] << 4)); out.push_back(q28_a_16(dx[i] << 4)); }
			}
			std::string percorso = c + "/Juno 60 " + (forma ? "Pulse" : "Saw") + "Chorus" + nomi[m] + ".wav";
			fatti += scrivi_wav(percorso.c_str(), out, 2, FREQ_CAMPIONAMENTO);
		}
	printf("%d prove del chorus scritte in %s\n", fatti, c.c_str());
	return fatti == 8 ? 0 : 1;
}

int main(int argc, char** argv)
{
	if (argc < 3) { printf("uso: suona_prove dco|inviluppo|filtro|lfo|chorus CARTELLA\n"); return 1; }
	std::string gruppo = argv[1], c = argv[2];
	if (gruppo == "inviluppo") return prove_inviluppo(c);
	if (gruppo == "filtro") return prove_filtro(c);
	if (gruppo == "lfo") return prove_lfo(c);
	if (gruppo == "chorus") return prove_chorus(c);
	if (gruppo != "dco") { printf("gruppo sconosciuto: %s\n", gruppo.c_str()); return 1; }
	const int LA_BASSO = 45, LA = 69, LA_ALTO = 93;
	const char* OTT[3] = { "Dwn", "Mid", "Up" };
	int fatti = 0;

	Suono s = base();
	fatti += suona(c, "Juno 60 Base Setting 2s", s, LA);

	// impulso (PWM 0 = quadra) e dente di sega: 3 ottave x 3 note
	for (int forma = 0; forma < 2; forma++) {
		for (int o = 0; o < 3; o++) {
			s = base();
			s.forma = forma ? ONDA_SEGA : ONDA_IMPULSO;
			s.ottava = o;
			const int note[3] = { LA_BASSO, LA_ALTO, LA };
			const char* dove[3] = { "Lo", "Hi", "Mid" };
			for (int n = 0; n < 3; n++) {
				char nome[64];
				snprintf(nome, sizeof nome, forma ? "Juno 60 Saw8ve%s%sA" : "Juno 60 8ve%s%sA", OTT[o], dove[n]);
				fatti += suona(c, nome, s, note[n]);
			}
		}
	}
	// cursore PWM (manuale)
	const double pos[5] = { 0, 2.5, 5, 7.5, 10 };
	const char* pos_nome[5] = { "0", "2.5", "5", "7.5", "10" };
	for (int i = 0; i < 5; i++) {
		s = base();
		s.larghezza = cursore(pos[i]);
		std::string nome = std::string("Juno 60 PWMMod") + pos_nome[i];
		fatti += suona(c, nome.c_str(), s, LA);
	}
	// sub e rumore da soli (impulso e sega spenti)
	for (int i = 0; i < 2; i++) {
		s = base(); s.forma = ONDA_NESSUNA; s.sub = cursore(i ? 10 : 5);
		fatti += suona(c, i ? "Juno 60 Sub=10" : "Juno 60 Sub=5", s, LA);
		s = base(); s.forma = ONDA_NESSUNA; s.rumore = cursore(i ? 10 : 5);
		fatti += suona(c, i ? "Juno 60 Noise=10" : "Juno 60 Noise=5", s, LA);
	}
	// miscela, nell'ordine del piano di prova
	s = base(); s.forma = ONDA_SEGA_IMPULSO;
	fatti += suona(c, "Juno 60 Pse+Saw", s, LA);
	s.sub = cursore(5);   fatti += suona(c, "Juno 60 P+S+Sub=5", s, LA);
	s.sub = cursore(10);  fatti += suona(c, "Juno 60 P+S+Sub=10", s, LA);
	s.rumore = cursore(10); fatti += suona(c, "Juno 60 P+S+Sb+N=10", s, LA);
	s.rumore = cursore(5);  fatti += suona(c, "Juno 60 P+S+Sb+N=5", s, LA);
	s.sub = 0;            fatti += suona(c, "Juno 60 P+S+Sb0+N=5", s, LA);
	// VCA LEVEL -5 / 0 / +5 (sulla miscela dell'ultima prova: impulso + sega + rumore 5)
	s.livello = 0;   fatti += suona(c, "Juno 60 VCA=-5", s, LA);
	s.livello = 64;  fatti += suona(c, "Juno 60 VCA=0", s, LA);
	s.livello = 127; fatti += suona(c, "Juno 60 VCA=+5", s, LA);

	printf("%d prove scritte in %s\n", fatti, c.c_str());
	return fatti == 37 ? 0 : 1;	// 1 di base + 18 ottave + 5 PWM + 4 sub e rumore + 6 miscela + 3 VCA
}
