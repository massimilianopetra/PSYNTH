# correggi_json.py - corregge un banco JSON "Juno-60 0-127" con i valori letti dal Patch Book
# uso: python correggi_json.py LIBRO.json BANCO.json USCITA.json
#  - i 56 suoni del libro (11-78) prendono numeri, nomi e valori del libro;
#  - il range del DCO non e' disegnato nel libro: si prende dal banco, cercando il suono per NOME
#    (nel banco i numeri dei banchi 5-7 non corrispondono al libro), altrimenti 8';
#  - i suoni del banco che il libro non ha (81-83) restano come sono.
import json, sys
libro = json.load(open(sys.argv[1], encoding='utf-8'))['presets']
banco = json.load(open(sys.argv[2], encoding='utf-8'))
norma = lambda n: n.lower().replace('violine', 'violin')
per_nome = {norma(p['name']): p for p in banco['presets']}
ids_libro = {p['id'] for p in libro}
uscita = []
for p in libro:
    q = {k: v for k, v in p.items() if k != 'BOOK_RAW_0_10'}
    q['DCO'] = dict(q['DCO'])
    vecchio = per_nome.get(norma(p['name']))
    q['DCO']['range'] = vecchio['DCO'].get('range', "8'") if vecchio else "8'"
    print('%s %-20s range %-4s %s' % (p['id'], p['name'], q['DCO']['range'],
          ('(dal banco: %s %s)' % (vecchio['id'], vecchio['name'])) if vecchio else '(non nel banco: 8\')'))
    uscita.append(q)
for p in banco['presets']:
    if p['id'] not in ids_libro:
        print('%s %-20s tenuto com\'era (non e\' nel libro)' % (p['id'], p['name']))
        uscita.append(p)
json.dump({'bank_name': banco.get('bank_name', '') + ' - corretto dal Juno-60 Patch Book', 'presets': uscita},
          open(sys.argv[3], 'w', encoding='utf-8'), indent=2, ensure_ascii=False)
print(len(uscita), 'suoni scritti in', sys.argv[3])
