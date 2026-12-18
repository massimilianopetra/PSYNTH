# leggi_libro.py - legge le posizioni dei comandi dai disegni del "Juno-60 Patch Book" (PDF dell'utente in
# resource/) e scrive un banco JSON nel formato di banchi_json.h (valori 0-127), per confrontarlo con il
# file JSON dell'utente e con i nostri suoni.
#
#   "/c/Program Files/KiCad/10.0/bin/python.exe" -I leggi_libro.py PDF CARTELLA_DI_LAVORO USCITA.json [pagine]
#
# Il PDF e' fatto di pagine scansionate (JPEG): le si estrae cosi' come sono (niente programmi esterni).
# In ogni pagina ci sono fino a 4 pannelli disegnati; per ognuno:
#  - cursori: due linee verticali a ~11 px (il binario); il cappuccio e' la striscia nera spessa che lo
#    attraversa; le tacche sottili danno la scala (tacca piu' in alto = 10, piu' in basso = 0);
#  - interruttori: il pallino nero sta in alto, in mezzo o in basso;
#  - tasti: LED pieno (acceso) o vuoto (spento) sopra il tasto.
# Le posizioni di interruttori e LED sono date rispetto ai cursori vicini (misurate sulla pagina 3).
# Per ogni pannello scrive anche i valori grezzi 0-10 con un decimale, per il controllo a occhio.
import json, os, re, sys
import wx

ORDINE = ['arp_rate', 'lfo_rate', 'lfo_delay', 'dco_lfo', 'dco_pwm', 'dco_sub', 'dco_noise', 'hpf',
          'vcf_freq', 'vcf_res', 'vcf_env', 'vcf_lfo', 'vcf_kybd', 'vca_level', 'env_a', 'env_d', 'env_s', 'env_r']

def estrai_pagine(pdf, cartella):
    d = open(pdf, 'rb').read()
    nomi = []
    for m in re.finditer(rb'<<([^<>]*?/Subtype /Image[^<>]*?)>>\s*stream\r?\n', d):
        if b'DCTDecode' not in m.group(1):
            continue
        lm = re.search(rb'/Length (\d+) 0 R', m.group(1))
        n = int(re.search(rb'\n' + lm.group(1) + rb' 0 obj\s*(\d+)', d).group(1)) if lm else \
            int(re.search(rb'/Length (\d+)', m.group(1)).group(1))
        nome = os.path.join(cartella, 'pag%02d.jpg' % (len(nomi) + 1))
        open(nome, 'wb').write(d[m.end():m.end() + n])
        nomi.append(nome)
    return nomi

class Pagina:
    def __init__(self, nome):
        im = wx.Image(nome)
        self.W, self.H = im.GetWidth(), im.GetHeight()
        self.g = im.ConvertToGreyscale().GetData()[::3]
    def scuro(self, x, y, soglia=128):
        return self.g[y * self.W + x] < soglia
    def pannelli(self):
        """(y0, y1): sotto la banda delle intestazioni, sopra la linea di fondo"""
        righe = [y for y in range(self.H) if sum(self.scuro(x, y, 110) for x in range(0, self.W, 4)) > 0.55 * (self.W // 4)]
        bande = []
        for y in righe:
            if bande and y - bande[-1][1] <= 2: bande[-1][1] = y
            else: bande.append([y, y])
        out = []
        for i, (a, b) in enumerate(bande):
            if b - a >= 25 and i + 1 < len(bande) and bande[i + 1][1] - bande[i + 1][0] < 25:
                out.append((b, bande[i + 1][0]))
        return out
    def corse(self, x, y0, y1):
        """tratti scuri verticali nella colonna x: [(inizio, fine)]"""
        r = []
        for y in range(y0, y1):
            if self.scuro(x, y):
                if r and y - r[-1][1] <= 1: r[-1][1] = y
                else: r.append([y, y])
        return r

def cursori(p, y0, y1):
    col = [sum(p.scuro(x, y) for y in range(y0 + 20, y1 - 10)) / (y1 - 30 - y0) for x in range(p.W)]
    gr = []
    for x in range(p.W):
        if 0.45 < col[x] < 0.8:
            if gr and x - gr[-1][-1] <= 1: gr[-1].append(x)
            else: gr.append([x])
    c = [(a[0] + a[-1]) / 2 for a in gr]
    centri, i = [], 0
    while i + 1 < len(c):
        if 8 <= c[i + 1] - c[i] <= 14: centri.append(int(round((c[i] + c[i + 1]) / 2))); i += 2
        else: i += 1
    return centri

def leggi_pannello(p, y0, y1):
    xs = cursori(p, y0, y1)
    if len(xs) != len(ORDINE):
        raise ValueError('trovati %d cursori invece di %d' % (len(xs), len(ORDINE)))
    tacche, cappucci = [], []
    for x in xs:
        r = p.corse(x + 16, y0 + 10, y1 - 5)
        tacche += [(a + b) / 2 for a, b in r if b - a <= 5]
        uniti = []
        for a, b in r:					# il cappuccio ha una riga bianca in mezzo: si riunisce
            if uniti and a - uniti[-1][1] <= 5: uniti[-1][1] = b
            else: uniti.append([a, b])
        grossi = [(b - a, (a + b) / 2) for a, b in uniti if b - a >= 10]
        cappucci.append(max(grossi)[1] if grossi else None)
    # tacche vere: alla stessa altezza in molti cursori (le scritte sopra i cursori no)
    buone = [t for t in tacche if sum(abs(u - t) <= 2 for u in tacche) >= 6]
    alto, basso = min(buone), max(buone)
    grezzo = {}
    for nome, yc in zip(ORDINE, cappucci):
        v = None if yc is None else max(0.0, min(10.0, (basso - yc) / (basso - alto) * 10))
        if v is not None and v < 0.3: v = 0.0				# rumore della scansione
        grezzo[nome] = None if v is None else round(v, 1)
    X = dict(zip(ORDINE, xs))
    def interruttore(x):
        # centro del pallino nero rispetto alla cima del pannello: righe con almeno 10 pixel scuri su 21
        # (la linea della staffa DCO che scende sul selettore PWM ne ha solo 3, il bordo della pillola 2)
        righe = [y for y in range(y0 + 50, y1 - 20) if sum(p.scuro(x + i, y) for i in range(-10, 11)) >= 10]
        blocchi = []								# righe consecutive -> blocchi
        for y in righe:
            if blocchi and y - blocchi[-1][1] <= 2: blocchi[-1][1] = y
            else: blocchi.append([y, y])
        blocchi = [b for b in blocchi if 8 <= b[1] - b[0] <= 24]		# grande come il pallino
        if len(blocchi) != 1: return None
        return (blocchi[0][0] + blocchi[0][1]) / 2 - y0
    def led(x, y):
        n = sum(p.scuro(x + i, y + j) for i in range(-4, 5) for j in range(-4, 5))
        return n / 81
    yl = y0 + 69
    grezzo['trig'] = interruttore(X['lfo_delay'] + 59)
    grezzo['pwm_mode'] = interruttore(X['dco_pwm'] + 64)
    grezzo['polarity'] = interruttore(X['vcf_res'] + 60)
    grezzo['vca_mode'] = interruttore(X['vca_level'] - 76)
    grezzo['led_pulse'] = led(X['dco_pwm'] + 147, yl)
    grezzo['led_saw'] = led(X['dco_pwm'] + 195, yl)
    grezzo['led_terzo'] = led(X['dco_pwm'] + 244, yl)
    grezzo['led_ch1'] = led(X['env_r'] + 156, yl)
    grezzo['led_ch2'] = led(X['env_r'] + 205, yl)
    return grezzo

def a127(v): return int(round(v / 10 * 127))

def come_json(idn, nome, g):
    def pos(f, nomi):
        # altezza del pallino dalla cima del pannello (pagina a 2591x3308): circa 95 / 114 / 134
        if f is None: return '?'
        if len(nomi) == 2: return nomi[0] if f < 124 else nomi[1]
        return nomi[0] if f < 105 else nomi[1] if f < 124 else nomi[2]
    acceso = lambda k: g[k] > 0.6
    coro = {(False, False): 'OFF', (True, False): 'I', (False, True): 'II', (True, True): 'I+II'}[(acceso('led_ch1'), acceso('led_ch2'))]
    return {
        'id': idn, 'name': nome,
        'DCO': {'range': "8'", 'lfo_mod': a127(g['dco_lfo']), 'pwm': a127(g['dco_pwm']),
                'pwm_mode': pos(g['pwm_mode'], ['LFO', 'MAN', 'ENV']), 'pulse': acceso('led_pulse'), 'saw': acceso('led_saw'),
                # terzo pulsante = interruttore del sub-oscillatore: spento -> il cursore SUB OSC non conta
                'sub': a127(g['dco_sub']) if acceso('led_terzo') else 0, 'noise': a127(g['dco_noise'])},
        'LFO': {'rate': a127(g['lfo_rate']), 'delay': a127(g['lfo_delay']), 'trig': pos(g['trig'], ['AUTO', 'MAN'])},
        'HPF': min(3, int(round(g['hpf']))),	# il libro disegna le 4 posizioni sulle prime tacche (max 3.6)
        'VCF': {'freq': a127(g['vcf_freq']), 'res': a127(g['vcf_res']), 'env': a127(g['vcf_env']),
                'polarity': pos(g['polarity'], ['+', '-']), 'lfo': a127(g['vcf_lfo']), 'kybd': a127(g['vcf_kybd'])},
        'VCA': {'mode': pos(g['vca_mode'], ['ENV', 'GATE']), 'level': a127(g['vca_level'])},
        'ENV': {'attack': a127(g['env_a']), 'decay': a127(g['env_d']), 'sustain': a127(g['env_s']), 'release': a127(g['env_r'])},
        'CHORUS': coro,
        'BOOK_RAW_0_10': {k: (round(v, 2) if isinstance(v, float) else v) for k, v in g.items()},
    }

if __name__ == '__main__':
    pdf, cartella, uscita = sys.argv[1:4]
    pagine = [int(x) for x in sys.argv[4].split(',')] if len(sys.argv) > 4 else None
    # nomi dei suoni nell'ordine del libro (letti a occhio dai titoli dei pannelli)
    nomi_libro = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'nomi_libro.json'), encoding='utf-8'))
    app = wx.App(False); wx.Log.EnableLogging(False)
    os.makedirs(cartella, exist_ok=True)
    file_pagine = estrai_pagine(pdf, cartella)
    presets, k = [], 0
    for n, f in enumerate(file_pagine, 1):
        if pagine and n not in pagine: continue
        p = Pagina(f)
        for i, (y0, y1) in enumerate(p.pannelli(), 1):
            chiave = '%d.%d' % (n, i)
            if chiave not in nomi_libro: continue
            idn, nome = nomi_libro[chiave]
            g = leggi_pannello(p, y0, y1)
            j = come_json(idn, nome, g)
            j['_pagina'] = n
            presets.append(j)
            print(idn, nome.ljust(14), ' '.join('%s=%s' % (k2[:6], v) for k2, v in g.items() if not k2.startswith('led') and not isinstance(v, float) or k2 in ORDINE),
                  'pulse/saw/3:', [round(g[x], 2) for x in ('led_pulse', 'led_saw', 'led_terzo')], 'ch:', [round(g['led_ch1'], 2), round(g['led_ch2'], 2)],
                  'sw:', [None if g[x] is None else round(g[x], 2) for x in ('trig', 'pwm_mode', 'polarity', 'vca_mode')])
    for q in presets: q.pop('_pagina')
    json.dump({'bank_name': 'Juno-60 Patch Book (letto dai disegni)', 'presets': presets}, open(uscita, 'w', encoding='utf-8'), indent=2)
    print(len(presets), 'pannelli scritti in', uscita)
