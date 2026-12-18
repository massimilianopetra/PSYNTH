// banchi_json.cpp - vedi banchi_json.h. Lettore JSON scritto da zero (solo quello che serve: oggetti, liste,
// testi, numeri, true/false/null).

#include "banchi_json.h"
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <utility>
#include <vector>

namespace {

struct Valore {
	enum Tipo { NULLO, BOOL, NUMERO, TESTO, LISTA, OGGETTO } tipo = NULLO;
	bool b = false;
	double n = 0;
	std::string s;
	std::vector<Valore> lista;
	std::vector<std::pair<std::string, Valore>> campi;
	const Valore* campo(const char* k) const
	{
		for (auto& c : campi) if (c.first == k) return &c.second;
		return nullptr;
	}
};

struct Lettore {
	const std::string& t;
	size_t i = 0;
	std::string errore;
	explicit Lettore(const std::string& testo) : t(testo) {}
	void spazi() { while (i < t.size() && isspace((unsigned char)t[i])) i++; }
	bool sbaglio(const char* cosa)
	{
		if (errore.empty()) {
			int riga = 1;
			for (size_t k = 0; k < i && k < t.size(); k++) riga += t[k] == '\n';
			errore = std::string(cosa) + " (line " + std::to_string(riga) + ")";
		}
		return false;
	}
	bool testo(std::string& s)
	{
		if (t[i] != '"') return sbaglio("string expected");
		for (i++; i < t.size() && t[i] != '"'; i++) {
			if (t[i] != '\\') { s += t[i]; continue; }
			if (++i >= t.size()) break;
			char c = t[i];
			if (c == 'n') s += '\n'; else if (c == 't') s += '\t';
			else if (c == 'u') { i += 4; s += '?'; }			// caratteri non ASCII: non servono nei nomi
			else s += c;
		}
		if (i >= t.size()) return sbaglio("unterminated string");
		i++;
		return true;
	}
	bool valore(Valore& v)
	{
		spazi();
		if (i >= t.size()) return sbaglio("unexpected end of file");
		char c = t[i];
		if (c == '{') {
			v.tipo = Valore::OGGETTO; i++; spazi();
			if (i < t.size() && t[i] == '}') { i++; return true; }
			for (;;) {
				spazi();
				std::string k;
				if (!testo(k)) return false;
				spazi();
				if (i >= t.size() || t[i] != ':') return sbaglio("':' expected");
				i++;
				v.campi.emplace_back(k, Valore());
				if (!valore(v.campi.back().second)) return false;
				spazi();
				if (i < t.size() && t[i] == ',') { i++; continue; }
				if (i < t.size() && t[i] == '}') { i++; return true; }
				return sbaglio("',' or '}' expected");
			}
		}
		if (c == '[') {
			v.tipo = Valore::LISTA; i++; spazi();
			if (i < t.size() && t[i] == ']') { i++; return true; }
			for (;;) {
				v.lista.emplace_back();
				if (!valore(v.lista.back())) return false;
				spazi();
				if (i < t.size() && t[i] == ',') { i++; continue; }
				if (i < t.size() && t[i] == ']') { i++; return true; }
				return sbaglio("',' or ']' expected");
			}
		}
		if (c == '"') { v.tipo = Valore::TESTO; return testo(v.s); }
		if (t.compare(i, 4, "true") == 0) { v.tipo = Valore::BOOL; v.b = true; i += 4; return true; }
		if (t.compare(i, 5, "false") == 0) { v.tipo = Valore::BOOL; i += 5; return true; }
		if (t.compare(i, 4, "null") == 0) { i += 4; return true; }
		char* fine;
		v.n = strtod(t.c_str() + i, &fine);
		if (fine == t.c_str() + i) return sbaglio("value expected");
		v.tipo = Valore::NUMERO;
		i = (size_t)(fine - t.c_str());
		return true;
	}
};

// un numero 0-max (arrotondato e fermato ai bordi); se manca o non e' un numero il campo non cambia
void numero(const Valore* o, const char* k, int& campo, int max)
{
	const Valore* v = o ? o->campo(k) : nullptr;
	if (!v || v->tipo != Valore::NUMERO) return;
	int x = (int)(v->n + (v->n >= 0 ? 0.5 : -0.5));
	campo = x < 0 ? 0 : x > max ? max : x;
}

// un testo scelto da un elenco; se manca o non e' nell'elenco il campo non cambia
void scelta(const Valore* o, const char* k, int& campo, std::initializer_list<const char*> nomi)
{
	const Valore* v = o ? o->campo(k) : nullptr;
	if (!v || v->tipo != Valore::TESTO) return;
	int i = 0;
	for (const char* n : nomi) { if (v->s == n) { campo = i; return; } i++; }
}

bool vero(const Valore* o, const char* k)
{
	const Valore* v = o ? o->campo(k) : nullptr;
	return v && v->tipo == Valore::BOOL && v->b;
}

const char* const ONDE[NUM_FORME_ONDA] = { "SAW", "SQUARE", "PULSE", "TRI", "SINE", "SAW+PULSE", "OFF" };
const char* const ONDE_LFO[4] = { "TRI", "SQUARE", "SAW", "RANDOM" };
const char* const CHORUS[4] = { "OFF", "I", "II", "I+II" };
const char* const OTTAVE[3] = { "16'", "8'", "4'" };
const char* const PWM[3] = { "MAN", "LFO", "ENV" };

void leggi_suono(const Valore& p, Suono& s)
{
	s = Suono();
	const Valore* dco = p.campo("DCO");
	scelta(dco, "range", s.ottava, { "16'", "8'", "4'" });
	numero(dco, "lfo_mod", s.vibrato, 127);
	numero(dco, "pwm", s.larghezza, 127);
	scelta(dco, "pwm_mode", s.pwm, { "MAN", "LFO", "ENV" });
	bool impulso = vero(dco, "pulse"), sega = vero(dco, "saw");
	s.forma = impulso && sega ? ONDA_SEGA_IMPULSO : impulso ? ONDA_IMPULSO : sega ? ONDA_SEGA : ONDA_NESSUNA;
	numero(dco, "sub", s.sub, 127);
	numero(dco, "noise", s.rumore, 127);
	const Valore* lfo = p.campo("LFO");
	numero(lfo, "rate", s.lfo_velocita, 127);
	numero(lfo, "delay", s.lfo_ritardo, 127);
	scelta(lfo, "trig", s.lfo_manuale, { "AUTO", "MAN" });
	numero(&p, "HPF", s.passa_alto, 3);
	const Valore* vcf = p.campo("VCF");
	numero(vcf, "freq", s.taglio, 127);
	numero(vcf, "res", s.risonanza, 127);
	numero(vcf, "env", s.inviluppo_filtro, 127);
	scelta(vcf, "polarity", s.inviluppo_inverso, { "+", "-" });
	numero(vcf, "lfo", s.lfo_filtro, 127);
	numero(vcf, "kybd", s.tastiera, 127);
	const Valore* vca = p.campo("VCA");
	scelta(vca, "mode", s.vca_porta, { "ENV", "GATE" });
	numero(vca, "level", s.livello, 127);
	const Valore* env = p.campo("ENV");
	numero(env, "attack", s.attacco, 127);
	numero(env, "decay", s.decadimento, 127);
	numero(env, "sustain", s.sostegno, 127);
	numero(env, "release", s.rilascio, 127);
	s.f_attacco = s.attacco; s.f_decadimento = s.decadimento; s.f_sostegno = s.sostegno; s.f_rilascio = s.rilascio;
	scelta(&p, "CHORUS", s.chorus, { "OFF", "I", "II", "I+II" });
	const Valore* x = p.campo("PSYNTH");				// i "plus" di PSYNTH-60
	if (!x) return;
	scelta(x, "wave", s.forma, { "SAW", "SQUARE", "PULSE", "TRI", "SINE", "SAW+PULSE", "OFF" });
	scelta(x, "lfo_wave", s.lfo_forma, { "TRI", "SQUARE", "SAW", "RANDOM" });
	const Valore* fe = x->campo("filter_env");
	numero(fe, "attack", s.f_attacco, 127);
	numero(fe, "decay", s.f_decadimento, 127);
	numero(fe, "sustain", s.f_sostegno, 127);
	numero(fe, "release", s.f_rilascio, 127);
	// ENV LINK: se manca (file scritti prima), acceso solo se i due inviluppi sono gia' uguali
	s.inviluppo_unico = s.f_attacco == s.attacco && s.f_decadimento == s.decadimento && s.f_sostegno == s.sostegno
					 && s.f_rilascio == s.rilascio;
	if (const Valore* l = x->campo("env_link"); l && l->tipo == Valore::BOOL) s.inviluppo_unico = l->b;
	numero(x, "velocity_filter", s.velocita_filtro, 127);
	numero(x, "velocity_amp", s.velocita_volume, 127);
	numero(x, "glide", s.glide, 127);
	int voci = -1;
	numero(x, "unison", voci, 8);
	if (voci >= 1) s.unisono = voci >= 8 ? 3 : voci >= 4 ? 2 : voci >= 2 ? 1 : 0;
	numero(x, "detune", s.desintonia, 127);
}

void scrivi_suono(std::string& o, int n, const Memoria& m)
{
	const Suono& s = m.s;
	char b[1600];
	char id[4]; numero_suono_testo(n, id);
	bool impulso = s.forma == ONDA_QUADRA || s.forma == ONDA_IMPULSO || s.forma == ONDA_SEGA_IMPULSO
				|| s.forma == ONDA_TRIANGOLO || s.forma == ONDA_SENO;
	bool sega = s.forma == ONDA_SEGA || s.forma == ONDA_SEGA_IMPULSO;
	const int voci[4] = { 1, 2, 4, 8 };
	snprintf(b, sizeof b,
		"    {\n"
		"      \"id\": \"%s\",\n      \"name\": \"%s\",\n"
		"      \"DCO\": { \"range\": \"%s\", \"lfo_mod\": %d, \"pwm\": %d, \"pwm_mode\": \"%s\", \"pulse\": %s, \"saw\": %s, \"sub\": %d, \"noise\": %d },\n"
		"      \"LFO\": { \"rate\": %d, \"delay\": %d, \"trig\": \"%s\" },\n"
		"      \"HPF\": %d,\n"
		"      \"VCF\": { \"freq\": %d, \"res\": %d, \"env\": %d, \"polarity\": \"%s\", \"lfo\": %d, \"kybd\": %d },\n"
		"      \"VCA\": { \"mode\": \"%s\", \"level\": %d },\n"
		"      \"ENV\": { \"attack\": %d, \"decay\": %d, \"sustain\": %d, \"release\": %d },\n"
		"      \"CHORUS\": \"%s\",\n"
		"      \"PSYNTH\": { \"wave\": \"%s\", \"lfo_wave\": \"%s\", \"env_link\": %s,\n"
		"        \"filter_env\": { \"attack\": %d, \"decay\": %d, \"sustain\": %d, \"release\": %d },\n"
		"        \"velocity_filter\": %d, \"velocity_amp\": %d, \"glide\": %d, \"unison\": %d, \"detune\": %d }\n"
		"    }",
		id, m.nome,
		OTTAVE[s.ottava % 3], s.vibrato, s.larghezza, PWM[s.pwm % 3], impulso ? "true" : "false", sega ? "true" : "false", s.sub, s.rumore,
		s.lfo_velocita, s.lfo_ritardo, s.lfo_manuale ? "MAN" : "AUTO", s.passa_alto,
		s.taglio, s.risonanza, s.inviluppo_filtro, s.inviluppo_inverso ? "-" : "+", s.lfo_filtro, s.tastiera,
		s.vca_porta ? "GATE" : "ENV", s.livello,
		s.attacco, s.decadimento, s.sostegno, s.rilascio, CHORUS[s.chorus & 3],
		ONDE[s.forma % NUM_FORME_ONDA], ONDE_LFO[s.lfo_forma & 3], s.inviluppo_unico ? "true" : "false",
		s.f_attacco, s.f_decadimento, s.f_sostegno, s.f_rilascio,
		s.velocita_filtro, s.velocita_volume, s.glide, voci[s.unisono & 3], s.desintonia);
	o += b;
}

}	// namespace

void banco_json_nome(const std::string& da, char* a)
{
	std::string t;
	int parentesi = 0;
	for (char c : da) {
		if (c == '(') parentesi++;
		else if (c == ')') { if (parentesi) parentesi--; }
		else if (!parentesi) t += (char)toupper((unsigned char)c);
	}
	while (!t.empty() && t.back() == ' ') t.pop_back();
	while (!t.empty() && t[0] == ' ') t.erase(0, 1);
	if (t.size() > LUNGO_NOME) {
		// un numero in fondo ("EFFECT SOUND 1") resta, si accorcia il resto: "EFFECT S 1"
		size_t k = t.size();
		while (k > 0 && isdigit((unsigned char)t[k - 1])) k--;
		std::string fine = k < t.size() && k > 0 && t[k - 1] == ' ' ? t.substr(k - 1) : std::string();
		if (!fine.empty() && fine.size() < 5) {
			t.resize(LUNGO_NOME - fine.size());
			while (!t.empty() && t.back() == ' ') t.pop_back();
			t += fine;
		} else t.resize(LUNGO_NOME);
	}
	while (!t.empty() && t.back() == ' ') t.pop_back();
	nome_pulito(t.empty() ? "NO NAME" : t.c_str(), a);
}

int banco_json_importa(const std::string& testo, Memorie& mm, std::string& errore)
{
	Lettore l(testo);
	Valore radice;
	if (!l.valore(radice)) { errore = l.errore; return -1; }
	const Valore* presets = radice.campo("presets");
	if (!presets || presets->tipo != Valore::LISTA) { errore = "no \"presets\" list"; return -1; }
	Memorie nuove = mm;							// tutto o niente: si copia solo se il file e' buono
	int scritte = 0;
	for (const Valore& p : presets->lista) {
		const Valore* id = p.campo("id");
		if (!id || id->tipo != Valore::TESTO || id->s.size() != 2 || id->s[0] < '1' || id->s[0] > '8' || id->s[1] < '1' || id->s[1] > '8') {
			errore = "preset without a valid \"id\" (11-88)";
			return -1;
		}
		int n = (id->s[0] - '1') * SUONI_PER_BANCO + (id->s[1] - '1');
		leggi_suono(p, nuove.m[n].s);
		const Valore* nome = p.campo("name");
		banco_json_nome(nome && nome->tipo == Valore::TESTO ? nome->s : std::string(), nuove.m[n].nome);
		scritte++;
	}
	mm = nuove;
	return scritte;
}

std::string banco_json_esporta(const Memorie& mm, const char* nome_banco)
{
	std::string o = "{\n  \"bank_name\": \"";
	o += nome_banco;
	o += "\",\n  \"format\": \"Juno-60 0-127 + PSYNTH extensions\",\n  \"presets\": [\n";
	for (int n = 0; n < NUM_SUONI; n++) {
		scrivi_suono(o, n, mm.m[n]);
		o += n + 1 < NUM_SUONI ? ",\n" : "\n";
	}
	o += "  ]\n}\n";
	return o;
}
