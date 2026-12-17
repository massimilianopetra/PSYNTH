# applica_livelli.py - scrive in firmware/strumento/suoni.h la colonna LIV (livello) misurata da misura_suoni.
#   misura_suoni > build/livelli.txt ; python -I applica_livelli.py build/livelli.txt
# Ogni riga di livelli.txt: "NN NOME... vecchio -> nuovo ..."; si cambia solo l'ottavo valore della riga del suono.
import re, sys
nuovi = {}
for r in open(sys.argv[1], encoding='utf-8'):
    m = re.match(r'(\d\d) (.{10}) +(\d+) -> +(\d+)', r)
    if m: nuovi[m.group(2).strip()] = int(m.group(4))
p = '../firmware/strumento/suoni.h'
s = open(p, encoding='utf-8').read()
def cambia(m):
    nome, spazi, valori = m.group(1), m.group(2), m.group(3).split(',')
    if nome in nuovi: valori[7] = ('%d' % nuovi[nome]).rjust(len(valori[7]))
    return 'riga("%s",%s{%s})' % (nome, spazi, ','.join(valori))
s, n = re.subn(r'riga\("([^"]+)",(\s*)\{([^}]*)\}\)', cambia, s)
open(p, 'w', encoding='utf-8').write(s)
print('righe:', n, 'livelli:', len(nuovi))
