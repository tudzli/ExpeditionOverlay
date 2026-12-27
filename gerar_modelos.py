# Gera modelos.h: cada runa desenhada sobre pergaminho, reduzida e normalizada. Uso: gerar_modelos.py <pasta tome> [glifo] [margem]
import sys,json,numpy as np,cv2
pasta=sys.argv[1]; G=float(sys.argv[2]) if len(sys.argv)>2 else 41; MARG=float(sys.argv[3]) if len(sys.argv)>3 else .13
L=24
ORDEM="Opulent Power Death Bond Soul Oath Time Rebirth Wisdom Fire Cold Lightning Moon Sky Earth Tidal Momentum Rage Ward Life Stone Arcane Toxic Adaptive Prismatic Protective Cyclonic Electrocuting Vision Tempest Celestial Volcanic Bloodletting".split()
assert len(ORDEM)==33
perg=np.array([170,198,212],float)
o=[f'// Gerado por gerar_modelos.py. Desenhos das runas: Grinding Gear Games.\nenum {{ N_RUNAS = 33, LADO = {L} }};\n#define MARGEM_MIOLO {MARG}f\n',
   'static const char *nome_runa[N_RUNAS] = {'+', '.join(f'"{n}"' for n in ORDEM)+'};\n','static const int8_t modelo[N_RUNAS][LADO * LADO * 3] = {\n']
for n in ORDEM:
    im=cv2.imread(f"{pasta}/{'Gasp' if n=='Volcanic' else n}.png",cv2.IMREAD_UNCHANGED).astype(float)
    a=im[...,3:]/255; pm=np.dstack([im[...,:3]*a,a])
    # tela de 50x50 (uma casa), 8x maior para posicionar o glifo com precisão
    S=8; M=cv2.warpAffine(pm,np.float32([[S*G/50,0,S*(50-G)/2],[0,S*G/50,S*(50-G)/2]]),(50*S,50*S),flags=cv2.INTER_LINEAR)
    casa=perg*(1-M[...,3:])+M[...,:3]
    m=int(round(MARG*50*S)); r=cv2.resize(casa[m:-m,m:-m],(L,L),interpolation=cv2.INTER_AREA)
    v=np.concatenate([(r[...,c]-r[...,c].mean()).ravel() for c in range(3)]); v=np.round(v*127/abs(v).max()).astype(int)
    o.append('{'+','.join(map(str,v))+'},\n')
o.append('};\n')
# barra acima do remnant: o mesmo desenho, aceso sobre fundo escuro
MB=.10; o.append(f'#define MARGEM_BARRA {MB}f\nstatic const int8_t modelo_barra[N_RUNAS][LADO * LADO * 3] = {{\n')
for n in ORDEM:
    im=cv2.imread(f"{pasta}/../remnant/{'Gasp' if n=='Volcanic' else n}.png",cv2.IMREAD_UNCHANGED).astype(float); a=im[...,3:]/255
    c=np.array([22,22,24],float)*(1-a)+im[...,:3]*a; c=cv2.resize(c,(480,480),interpolation=cv2.INTER_LINEAR)[48:-48,48:-48]; r=cv2.resize(c,(L,L),interpolation=cv2.INTER_AREA)
    v=np.concatenate([(r[...,k]-r[...,k].mean()).ravel() for k in range(3)]); v=np.round(v*127/abs(v).max()).astype(int); o.append('{'+','.join(map(str,v))+'},\n')
o.append('};\n'); open('modelos.h','w').write(''.join(o))
