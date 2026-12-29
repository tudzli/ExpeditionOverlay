# Gera receitas.h a partir de recipes.json (github.com/iulicafarafrica/PathOfExpedition2, licença MIT).
import json,sys,re,collections
N=re.findall(r'"(\w+)"',re.search(r'nome_runa\[[^\]]*\]\s*=\s*\{(.*?)\}',open('modelos.h').read()+open('hoje/nucleo.h').read(),re.S).group(1))
g=collections.OrderedDict()
for r in json.load(open(sys.argv[1])):
    k=tuple(x.replace(' Rune','') for x in r['runes'])
    if 'Bait' in k: continue
    n=r['reward']
    if n.startswith('Greater Exalted'): n='Greater Exalted Orb'
    g.setdefault(k,[]).append((n,r['qty'],r['valueDiv'] or -1))
o=['// Gerado por gerar_receitas.py. Combinações: github.com/iulicafarafrica/PathOfExpedition2 (MIT, (c) 2026 iulian.icb).\n// ref = preço de referência em divines, usado só quando não há preço do dia; -1 = sem preço.\n','typedef struct { const char *nome; uint8_t qtd, n; int8_t r[10]; float ref; } Receita;\nstatic const Receita receita[] = {\n']
for k,v in g.items():
    nomes=sorted({x[0] for x in v}); q=v[0][1]; ref=v[0][2]
    if len(nomes)>1: nomes=['Thaumaturgic Flux'] if 'Flux' in nomes[0] else [' / '.join(nomes)]; ref=-1
    o.append('    {"%s", %d, %d, {%s}, %gf},\n'%(nomes[0],q,len(k),', '.join(str(N.index(x)) for x in k),float(ref)) if True else '')
o.append('};\nenum { N_RECEITAS = sizeof receita / sizeof *receita };\n')
s=''.join(o); s=re.sub(r'(-?\d+)f\}',r'\1.f}',s); s=re.sub(r'(\d\.\d*|\d+e-\d+)\.f\}',r'\1f}',s); open('receitas.h','w').write(s); print(len(g))
