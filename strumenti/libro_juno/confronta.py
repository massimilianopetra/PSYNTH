# confronta.py - confronta i suoni letti dal libro con un banco JSON nel formato "Juno-60 0-127"
# uso: python confronta.py LIBRO.json BANCO.json  -> tabella markdown (libro / banco, * = differenza > 1 tacca)
import json, sys
lib = {p['id']: p for p in json.load(open(sys.argv[1], encoding='utf-8'))['presets']}
js = {p['id']: p for p in json.load(open(sys.argv[2], encoding='utf-8'))['presets']}
campi = [('DCO','pulse'),('DCO','saw'),('DCO','sub'),('DCO','pwm'),('DCO','pwm_mode'),('DCO','noise'),('DCO','lfo_mod'),
         ('LFO','rate'),('LFO','delay'),('LFO','trig'),('HPF',None),('VCF','freq'),('VCF','res'),('VCF','env'),('VCF','polarity'),
         ('VCF','lfo'),('VCF','kybd'),('VCA','mode'),('VCA','level'),('ENV','attack'),('ENV','decay'),('ENV','sustain'),
         ('ENV','release'),('CHORUS',None)]
ids = sorted(i for i in lib if i in js)
print('| | ' + ' | '.join('%s %s' % (i, lib[i]['name']) for i in ids) + ' |')
print('|---' * (len(ids) + 1) + '|')
uguali = tot = 0
for a, b in campi:
    celle = []
    for i in ids:
        x = lib[i][a] if b is None else lib[i][a].get(b)
        y = js[i].get(a) if b is None else js[i].get(a, {}).get(b)
        if a == 'HPF': ok = x == y
        elif isinstance(x, bool) or not isinstance(x, (int, float)): ok = x == y
        else: ok = y is not None and abs(x - y) <= 13			# 1 tacca su 10 = 12,7
        uguali += ok; tot += 1
        f = lambda v: {True: 'on', False: 'off'}.get(v, v) if isinstance(v, bool) else v
        celle.append('%s / %s' % (f(x), f(y)) if ok else '**%s / %s**' % (f(x), f(y)))
    print('| %s | %s |' % (a if b is None else '%s %s' % (a, b), ' | '.join(celle)))
print('\ncoincidono %d su %d (numeri: entro 1 tacca = 13/127)' % (uguali, tot))
