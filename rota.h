// Rota dos explosivos. Trabalha em "u" = pixels do mapa em 1080p, no mesmo sistema do desenho de ícones (NoMapa).
// 1) aprende o contorno da ilha e das zonas mortas olhando o mapa; 2) acha o detonador; 3) escolhe a rota.
// Nada aqui depende do Windows: dá para testar com fotos.
#define LONGE 1e9f // "sem caminho". Não usar FLT_MAX: com -ffast-math a soma estoura e a comparação falha
#include "icone_det.h"
#include "icone_exp.h"
#include "afixos.h"
// RW = a tela mais larga (32:9, 3840 u) com ROX de folga de cada lado. MAX_CAND = os 9 de cada remnant, os pontos entre vizinhos e o detonador; a posição de um cabe num byte, e SEM fica de fora.
enum { RW = 4520, RH = 1700, ROX = 340, ROY = 310, MAX_REM = 16, MAX_CAND = 255, MAX_EXP = 99, SEM = 255 }; // MAX_EXP só dimensiona as tabelas: quem manda é o número do botão do jogo. SEM = não há caminho
#ifndef __AVX2__
typedef struct { uint8_t *votos, *vistos, *azul; int quadros; } Contorno;
enum { TAM_BITS = RW * RH };
#define PINTAR_TINTA(t, k) ((t)[k] = 1)
#else /* __AVX2__ */
typedef struct { uint8_t *votos, *vistos, *azul; int quadros; } Contorno; // azul e tinta: um bit por ponto
enum { TAM_BITS = RW * RH / 8 + 8 }; // com sobra para ler 8 pontos de uma vez
#define TEM_BIT(t, k) ((t)[(k) >> 3] >> ((k) & 7) & 1)
#define PINTAR_TINTA(t, k) ((t)[(k) >> 3] |= (uint8_t)(1 << ((k) & 7)))
#endif /* __AVX2__ */
typedef struct { float x, y; int n, ouro_n; int runa[MAX_CASAS], ouro[MAX_CASAS]; float valor; } Remanescente; // valor em divines, 0 = sem preço
typedef struct { float x, y; int rem; } Explosivo; // rem = quais remnants ele estoura (bits); 0 = só ligação
typedef struct { float x, y; int perna; } PontoRota;
typedef struct { int n, runa[MAX_CASAS], ouro[MAX_CASAS], linha; float valor; } Opcao; // uma linha do painel; linha = a posição dela lá, a partir de 1
typedef struct {
    Opcao op[MAX_REM][MAX_LINHAS]; int nop[MAX_REM], usa[MAX_REM], era[MAX_REM]; // linhas que ainda dá para escolher em cada um; usa = a que a rota pede, era = a que está gravada (-1 = altar ainda sem escolha)
    Remanescente r[MAX_REM]; int nr, max_exp, rush, ja; float det_x, det_y, alcance, raio, filtro; // det = de onde a rota parte; ja = remnants (bits) que os explosivos já postos pegam
    float peso[N_RUNAS], chaos[N_RUNAS], chaos_div; // quanto cada runa ativa aumenta o loot; chaos = o que rende por runa coberta
} Pedido;
typedef struct { int ne, nl, nrem, ordem[MAX_REM]; Explosivo e[MAX_EXP]; PontoRota l[512]; float garantido, juice; } Rota; // ordem 0 = fora da rota
#define K_CHAO .80f // o mapa é inclinado: um passo na vertical aparece menor

static float dist_chao(float x, float y, float X, float Y) { return hypotf(x - X, (y - Y) / K_CHAO); }

// ---------- contorno ----------
// A linha do contorno fica parada no mapa e o cenário atrás muda conforme você anda: conta em quantas fotos cada ponto era linha.
static int contorno_iniciar(Contorno *c) {
#ifndef __AVX2__
    if (!c->votos) { c->votos = calloc((size_t)RW * RH, 1); c->vistos = calloc((size_t)RW * RH, 1); c->azul = calloc((size_t)RW * RH, 1); }
    else { memset(c->votos, 0, (size_t)RW * RH); memset(c->vistos, 0, (size_t)RW * RH); memset(c->azul, 0, (size_t)RW * RH); }
#else /* __AVX2__ */
    if (!c->votos) { c->votos = calloc((size_t)RW * RH, 1); c->vistos = calloc((size_t)RW * RH, 1); c->azul = calloc(TAM_BITS, 1); }
    else { memset(c->votos, 0, (size_t)RW * RH); memset(c->vistos, 0, (size_t)RW * RH); memset(c->azul, 0, TAM_BITS); }
#endif /* __AVX2__ */
    c->quadros = 0;
    return c->votos && c->vistos && c->azul;
}
// fora = retângulos da tela (x0, y0, x1, y1) que não são o jogo; tinta = onde a própria rota está desenhada, ou NULL.
#ifdef __AVX2__
typedef int16_t v8h __attribute__((vector_size(16), aligned(2)));
#endif /* __AVX2__ */
static void contorno_aprender(Contorno *c, const Imagem *im, float H, float dx, float dy, const int (*fora)[4], int nf, const uint8_t *tinta) {
#ifndef __AVX2__
    enum { B = 7 };
#else /* __AVX2__ */
    enum { B = 7, NZ = 2 * B + 2, NA = 8 }; // a conta de um ponto só olha 15 linhas: guarda 16 da soma e 8 da cor (uns 170 KB em vez de 12 MB, e cabem no cache)
    static int16_t *a; static int32_t *z; static int tem, tem_w, *xi; static float tem_h; static uint32_t *lin;
    if (!im) { free(a); free(z); free(xi); free(lin); a = NULL; z = NULL; xi = NULL; lin = NULL; tem = 0; return; } // fora da ilha
#endif /* __AVX2__ */
    float s = H / 1080; int w = (int)(im->w / s), h = 1080;
#ifndef __AVX2__
    int16_t *a = malloc((size_t)w * h * 2); int32_t *z = calloc((size_t)(w + 1) * (h + 1), 4);
    if (a && z && c->quadros < 250) {
        for (int y = 0; y < h; y++) {
            const uint8_t *l = im->px + (size_t)(int)((y + .5f) * s) * im->passo; int32_t t = 0;
            for (int x = 0; x < w; x++) {
                const uint8_t *p = l + (int)((x + .5f) * s) * 4;
                int v = p[0] * 20 - p[1] * 11 - p[2] * 9; // roxo claro: azul acima da média de verde e vermelho
                a[(size_t)y * w + x] = (int16_t)v; t += v;
                z[(size_t)(y + 1) * (w + 1) + x + 1] = z[(size_t)y * (w + 1) + x + 1] + t;
#else /* __AVX2__ */
    if (!tem || tem_w != im->w || tem_h != H) { free(a); free(z); free(xi); free(lin); a = malloc((size_t)w * NA * 2); z = calloc((size_t)(w + 1) * NZ, 4); xi = malloc(w * 4); lin = malloc(w * 4 + 32); tem = a && z && xi && lin ? w : 0; tem_w = im->w; tem_h = H; if (tem) for (int x = 0; x < w; x++) xi[x] = (int)((x + .5f) * s); }
    if (!tem || c->quadros >= 250) return;
    int ox = (int)floorf(-dx / s + .5f) + ROX, oy = (int)floorf(-dy / s + .5f) + ROY;
    #define ZL(Y) (z + (size_t)((Y) & (NZ - 1)) * (w + 1))
    memset(z, 0, (size_t)(w + 1) * 4);
    for (int feita = 0; feita < h; feita++) {
        {
            const uint8_t *l = im->px + (size_t)(int)((feita + .5f) * s) * im->passo; int32_t t = 0;
            const uint32_t *f = (const uint32_t *)l; int16_t *d = a + (size_t)(feita & (NA - 1)) * w; const int32_t *cima = ZL(feita) + 1; int32_t *q = ZL(feita + 1) + 1; int x = 0;
            if (xi[w - 1] != w - 1) { for (int i = 0; i < w; i++) lin[i] = f[xi[i]]; f = lin; }
            for (; x + 8 <= w; x += 8) { // roxo claro: azul acima da média de verde e vermelho
                vi p = v_ler(f + x), v = V_B(p) * 20 - V_G(p) * 11 - V_R(p) * 9; *(v8h *)(d + x) = __builtin_convertvector(v, v8h);
                v += __builtin_shuffle(v, (vi){0}, (vi){8, 0, 1, 2, 8, 4, 5, 6}); v += __builtin_shuffle(v, (vi){0}, (vi){8, 8, 0, 1, 8, 8, 4, 5}); v += __builtin_shuffle(v, (vi){0}, (vi){8, 8, 8, 8, 3, 3, 3, 3});
                v += t; t = v[7]; v += v_ler(cima + x); memcpy(q + x, &v, 32);
#endif /* __AVX2__ */
            }
#ifdef __AVX2__
            for (; x < w; x++) { const uint8_t *p = (const uint8_t *)(f + x); int v = p[0] * 20 - p[1] * 11 - p[2] * 9; d[x] = (int16_t)v; t += v; q[x] = cima[x] + t; }
#endif /* __AVX2__ */
        }
#ifndef __AVX2__
        int ox = (int)floorf(-dx / s + .5f) + ROX, oy = (int)floorf(-dy / s + .5f) + ROY;
        for (int y = B; y < h - B; y++) {
            int Y = y + oy;
            if (Y < 0 || Y >= RH) continue;
            for (int x = B; x < w - B; x++) {
                int X = x + ox, pula = 0;
                if (X < 0 || X >= RW) continue;
                size_t k = (size_t)Y * RW + X;
                if (tinta && tinta[k]) continue;
#else /* __AVX2__ */
        int y = feita - B, Y = y + oy;
        if (y < B || Y < 0 || Y >= RH) continue;
        const int32_t *zb = ZL(y + B + 1), *zt = ZL(y - B); const int16_t *la = a + (size_t)(y & (NA - 1)) * w; const uint8_t *foto_l = im->px + (size_t)(int)((y + .5f) * s) * im->passo;
        for (int x = B; x < w - B; x++) {
            int X = x + ox, pula = 0; uint32_t claros = 1;
            if (X < 0 || X >= RW) continue;
            size_t k = (size_t)Y * RW + X;
            if (x + 8 <= w - B && X + 8 <= RW) { // sem tinta nem janela minha: oito de uma vez, e só os claros vão para a conta da cor
                int livre = 1; uint16_t b16 = 0; if (tinta) memcpy(&b16, tinta + (k >> 3), 2);
                for (int i = 0; i < nf; i++) livre &= x + 8 <= fora[i][0] || x >= fora[i][2] || y < fora[i][1] || y >= fora[i][3];
                if (livre && !(b16 >> (k & 7) & 255)) {
                    vi m = v_ler(zb + x + B + 1) - v_ler(zt + x + B + 1) - v_ler(zb + x - B) + v_ler(zt + x - B), A = __builtin_convertvector(*(const v8h *)(la + x), vi);
                    claros = v_bits(A * 225 - m > 180 * 225 - 226);
                    uint64_t v; memcpy(&v, c->vistos + k, 8); v += 0x0101010101010101ull; memcpy(c->vistos + k, &v, 8);
                    memcpy(&b16, c->azul + (k >> 3), 2); if (b16 >> (k & 7) & 255) { b16 &= (uint16_t)~(255u << (k & 7)); memcpy(c->azul + (k >> 3), &b16, 2); }
                    pula = 8;
                }
            }
            if (!pula) {
                if (tinta && TEM_BIT(tinta, k)) continue;
#endif /* __AVX2__ */
                for (int i = 0; i < nf; i++) if (x >= fora[i][0] && x < fora[i][2] && y >= fora[i][1] && y < fora[i][3]) { x = fora[i][2] - 1; pula = 1; break; }
                if (pula) continue;
#ifndef __AVX2__
                int32_t m = z[(size_t)(y + B + 1) * (w + 1) + x + B + 1] - z[(size_t)(y - B) * (w + 1) + x + B + 1] - z[(size_t)(y + B + 1) * (w + 1) + x - B] + z[(size_t)(y - B) * (w + 1) + x - B];
                c->vistos[k]++; c->azul[k] = 0;
                if (a[(size_t)y * w + x] - m / ((2 * B + 1) * (2 * B + 1)) <= 20 * 9) continue;
#else /* __AVX2__ */
                c->vistos[k]++; c->azul[k >> 3] &= (uint8_t)~(1 << (k & 7));
            }
            for (; claros; claros &= claros - 1) {
                int e = __builtin_ctz(claros), x_ = x + e; size_t q = k + e;
                int32_t m = zb[x_ + B + 1] - zt[x_ + B + 1] - zb[x_ - B] + zt[x_ - B];
                if (la[x_] - m / ((2 * B + 1) * (2 * B + 1)) <= 20 * 9) continue;
#endif /* __AVX2__ */
                // A linha é de um lilás claro bem certo; fogo, gelo e brilho do cenário têm contraste parecido, mas não essa cor.
#ifndef __AVX2__
                const uint8_t *p = im->px + (size_t)(int)((y + .5f) * s) * im->passo + (int)((x + .5f) * s) * 4; int luz = (p[1] + p[2]) / 2, lilas = p[0] - luz, vm = p[2] - p[1];
                c->votos[k] += lilas > 14 && lilas < 95 && vm > -18 && vm < 34 && luz > 80 && luz < 222;
                c->azul[k] = p[0] > 168 && p[0] < 200 && p[1] > 124 && p[1] < 153 && p[2] < 132; // azul = ali o mapa ainda não foi visto; some quando você passa, então vale a última foto
#else /* __AVX2__ */
                const uint8_t *p = foto_l + (int)((x_ + .5f) * s) * 4; int luz = (p[1] + p[2]) / 2, lilas = p[0] - luz, vm = p[2] - p[1];
                if (lilas > 14 && lilas < 95 && vm > -18 && vm < 34 && luz > 80 && luz < 222) c->votos[q]++; // só escreve onde há linha: o resto da memória nem é usado
                if (p[0] > 168 && p[0] < 200 && p[1] > 124 && p[1] < 153 && p[2] < 132) c->azul[q >> 3] |= (uint8_t)(1 << (q & 7)); // azul = ali o mapa ainda não foi visto; some quando você passa, então vale a última foto
#endif /* __AVX2__ */
            }
#ifdef __AVX2__
            if (pula) x += 7;
#endif /* __AVX2__ */
        }
#ifndef __AVX2__
        c->quadros++;
#endif /* ! __AVX2__ */
    }
#ifndef __AVX2__
    free(a); free(z);
#else /* __AVX2__ */
    #undef ZL
    c->quadros++;
#endif /* __AVX2__ */
}

// ---------- chão ----------
static void afinar(uint8_t *a, int w, int h) { // Zhang-Suen: deixa a linha com um pixel, para achar as pontas soltas
    int mudou = 1; int *lista = malloc((size_t)w * h * sizeof(int));
    if (!lista) return;
    while (mudou) {
        mudou = 0;
        for (int f = 0; f < 2; f++) {
            int n = 0;
            for (int y = 1; y < h - 1; y++)
                for (int x = 1; x < w - 1; x++) {
                    const uint8_t *q = a + (size_t)y * w + x;
                    if (!*q) continue;
                    int v[8] = {q[-w], q[-w + 1], q[1], q[w + 1], q[w], q[w - 1], q[-1], q[-w - 1]}, b = 0, t = 0;
                    for (int i = 0; i < 8; i++) { b += v[i]; t += !v[i] && v[(i + 1) & 7]; }
                    if (b < 2 || b > 6 || t != 1) continue;
                    if (f ? (v[0] && v[2] && v[6]) || (v[0] && v[4] && v[6]) : (v[0] && v[2] && v[4]) || (v[2] && v[4] && v[6])) continue;
                    lista[n++] = y * w + x;
                }
            for (int i = 0; i < n; i++) a[lista[i]] = 0;
            mudou |= n;
        }
    }
    free(lista);
}
static void riscar(uint8_t *a, int w, int x, int y, int X, int Y) {
    int n = abs(X - x) > abs(Y - y) ? abs(X - x) : abs(Y - y);
    for (int i = 0; i <= n; i++) {
        int px = x + (n ? (X - x) * i / n : 0), py = y + (n ? (Y - y) * i / n : 0);
        a[(size_t)py * w + px] = 1; a[(size_t)py * w + px + 1] = 1; // duas colunas: não vaza na diagonal
    }
}
typedef struct { int x0, y0, w, h; uint8_t *livre; } Chao; // recorte da grade; livre = dá para pôr explosivo e passar corda
static void chao_soltar(Chao *c) { free(c->livre); c->livre = NULL; }
static int chao_montar(const Contorno *c, const float (*semente)[2], int ns, Chao *o) {
    int x0 = RW, y0 = RH, x1 = 0, y1 = 0;
    memset(o, 0, sizeof *o);
    for (int y = 0; y < RH; y++) for (int x = 0; x < RW; x++) if (c->vistos[(size_t)y * RW + x]) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
    int w = x1 - x0 + 1, h = y1 - y0 + 1;
    if (w < 100 || h < 100) return 0;
    size_t t = (size_t)w * h; uint8_t *l = calloc(t, 1), *f = malloc(t); int *q = malloc(t * sizeof(int)); int ok = l && f && q;
    if (ok) {
#ifndef __AVX2__
        for (int y = 1; y < h - 1; y++) for (int x = 1; x < w - 2; x++) { size_t k = (size_t)(y + y0) * RW + x + x0; int n = c->vistos[k]; l[(size_t)y * w + x] = n && ((c->votos[k] * 3 >= n && (c->votos[k] > 1 || n < 4)) || c->azul[k]); }
#else /* __AVX2__ */
        for (int y = 1; y < h - 1; y++) for (int x = 1; x < w - 2; x++) { size_t k = (size_t)(y + y0) * RW + x + x0; int n = c->vistos[k]; l[(size_t)y * w + x] = n && ((c->votos[k] * 3 >= n && (c->votos[k] > 1 || n < 4)) || TEM_BIT(c->azul, k)); }
#endif /* __AVX2__ */
        // Pedaços pequenos são ícones, não contorno.
        memcpy(f, l, t);
        for (size_t i = 0; i < t; i++) if (f[i]) {
            int n = 0, a = w, b = 0, d = h, e = 0; q[n++] = (int)i; f[i] = 0;
            for (int j = 0; j < n; j++) {
                int x = q[j] % w, y = q[j] / w;
                if (x < a) a = x;
                if (x > b) b = x;
                if (y < d) d = y;
                if (y > e) e = y;
                for (int dy = -3; dy <= 3; dy++) for (int dx = -3; dx <= 3; dx++) { int X = x + dx, Y = y + dy, v = Y * w + X; if (X >= 0 && Y >= 0 && X < w && Y < h && f[v]) { f[v] = 0; q[n++] = v; } } // falhas de até 2 pixels não separam
            }
            if (b - a < 20 && e - d < 20) for (int j = 0; j < n; j++) l[q[j]] = 0;
        }
        // Um ícone por cima da linha abre um buraco: liga as pontas soltas que ficaram frente a frente.
        memcpy(f, l, t); afinar(f, w, h);
        int np = 0; for (int y = 1; y < h - 1; y++) for (int x = 1; x < w - 1; x++) if (f[(size_t)y * w + x]) {
            int b = 0; for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) b += f[(size_t)(y + dy) * w + x + dx];
            if (b == 2 && np < 4000) q[np++] = y * w + x;
        }
        for (int i = 0; i < np; i++) for (int j = 0; j < i; j++) { // linhas inteiras não têm ponta, então as passagens entre zonas não são tapadas
            float d = hypotf(q[i] % w - q[j] % w, q[i] / w - q[j] / w); int unica = d < 60; // falha grande: só se cada ponta for a mais perto da outra
            for (int k = 0; k < np && unica && d >= 19; k++) unica = k == i || k == j || (hypotf(q[i] % w - q[k] % w, q[i] / w - q[k] / w) > d && hypotf(q[j] % w - q[k] % w, q[j] / w - q[k] / w) > d);
            if (d > 2 && unica) riscar(l, w, q[i] % w, q[i] / w, q[j] % w, q[j] / w);
        }
        // Engrossa um pixel: uma falha mínima na linha deixaria o chão vazar para fora da ilha.
        memcpy(f, l, t);
        for (int y = 1; y < h - 1; y++) for (int x = 1; x < w - 1; x++) { size_t i = (size_t)y * w + x; l[i] = f[i] | f[i - 1] | f[i + 1] | f[i - w] | f[i + w]; }
        // Chão = tudo o que se alcança a partir do detonador e dos remnants sem cruzar linha nem sair do que já foi visto.
        memset(f, 0, t); int n = 0;
        for (int s = 0; s < ns; s++) for (int g = 0; g < 16; g++) {
            int x = (int)(semente[s][0] + 16 * cosf(g * .3927f)) + ROX - x0, y = (int)(semente[s][1] + 16 * sinf(g * .3927f)) + ROY - y0;
            if (x < 1 || y < 1 || x >= w - 1 || y >= h - 1) continue;
            int i = y * w + x;
            if (!l[i] && !f[i] && (s == 0 || !n)) { f[i] = 1; q[n++] = i; } // as outras sementes só valem se a primeira falhar
        }
        for (int j = 0; j < n; j++) {
            static const int dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1}; int x = q[j] % w, y = q[j] / w;
            for (int d = 0; d < 4; d++) {
                int X = x + dx[d], Y = y + dy[d], v = Y * w + X;
                if (X < 1 || Y < 1 || X >= w - 1 || Y >= h - 1 || f[v] || l[v] || !c->vistos[(size_t)(Y + y0) * RW + X + x0]) continue;
                f[v] = 1; q[n++] = v;
            }
        }
        ok = n > 2000;
        for (int j = -13; ok && j <= 13; j++) for (int i = -13; i <= 13; i++) { // o desenho do detonador não é parede: a corda sai do centro dele
            int x = (int)semente[0][0] + i + ROX - x0, y = (int)semente[0][1] + j + ROY - y0;
            if (i * i + j * j < 13 * 13 && x > 0 && y > 0 && x < w - 1 && y < h - 1) f[(size_t)y * w + x] = 1;
        }
    }
    free(l); free(q);
    if (!ok) { free(f); return 0; }
    *o = (Chao){x0 - ROX, y0 - ROY, w, h, f};
    return 1;
}
static int chao_livre(const Chao *c, float x, float y) { int X = (int)floorf(x) - c->x0, Y = (int)floorf(y) - c->y0; return X >= 0 && Y >= 0 && X < c->w && Y < c->h && c->livre[(size_t)Y * c->w + X]; }
static int chao_visao(const Chao *c, float x, float y, float X, float Y) {
    int n = (int)fmaxf(fabsf(X - x), fabsf(Y - y)) + 1;
    for (int i = 0; i <= n; i++) if (!chao_livre(c, x + (X - x) * i / n, y + (Y - y) * i / n)) return 0;
    return 1;
}

// ---------- afixos do mapa ----------
// A lista de afixos, quando aberta, fica encostada na direita. O texto é azul: "azul menos cinza" separa a letra do cenário.
static float af_azul(const Imagem *im, float s, int x, int y) {
    int X = (int)((x + .5f) * s), Y = (int)((y + .5f) * s);
    if (X < 0 || Y < 0 || X >= im->w || Y >= im->h) return 0;
    const uint8_t *q = im->px + (size_t)Y * im->passo + X * 4; int v = q[0] - (q[1] + q[2]) / 2; return v > 0 ? (float)v : 0;
}
static float af_nota(const Imagem *im, float s, const uint8_t *t, int L, int A, int x, int y, int px, int py) { // semelhança com o modelo, olhando 1 a cada px, py
    float a = 0, b = 0, ab = 0, aa = 0, bb = 0; int n = 0;
    for (int j = 0; j < A; j += py) for (int i = (j / py) % px; i < L; i += px) { float u = af_azul(im, s, x + i, y + j), v = t[j * L + i]; a += u; b += v; ab += u * v; aa += u * u; bb += v * v; n++; }
    aa -= a * a / n; bb -= b * b / n; return aa > 40 * n ? (ab - a * b / n) / sqrtf(aa * bb) : 0;
}
static int af_numero(const Imagem *im, float s, const AfLetra *f, int x, int y) { // os algarismos que terminam em x, da direita para a esquerda
    int total = 0, peso = 1;
    for (int n = 0; n < 3; n++) {
        float m = .6f; int d = -1, fim = 0;
        for (int k = 0; k < 10; k++) for (int e = -2; e <= 2; e++) for (int g = -1; g <= 1; g++) {
            int l = f->num[k].l; float r = af_nota(im, s, f->num[k].px, l, f->h, x + e - l, y + g, 1, 1);
            if (r > m) { m = r; d = k; fim = x + e - l; }
        }
        if (d < 0) break;
        total += d * peso; peso *= 10; x = fim + 1;
    }
    return peso > 1 ? total : -1;
}
// Procura a frase q com o começo entre x0 e x1; tem = linhas que vale olhar, ou NULL. Devolve o número antes dela, 0 = não está ali.
static int af_achar(const Imagem *im, float s, const AfLetra *f, int q, int x0, int x1, int y0, int y1, const uint8_t *tem) {
    int L = f->l[q], bx = 0, by = 0; float m = .6f;
    for (int y = y0; y < y1; y++) if (!tem || tem[y + 6] + tem[y + 8] + tem[y + 10] + tem[y + 12] > 2) for (int x = x0; x <= x1; x++) {
        if (af_nota(im, s, f->frase[q], L, f->h, x, y, 7, 3) < .4f) continue;
        float r = af_nota(im, s, f->frase[q], L, f->h, x, y, 1, 1); if (r > m) { m = r; bx = x; by = y; }
    }
    int v = bx ? af_numero(im, s, f, bx, by) : 0;
    return v > 0 && v <= 150 ? v : 0;
}
// Dentro do mapa: quantos % a mais de corda e de área a lista aberta mostra; 0 = a linha não está à vista.
static void ler_afixos(const Imagem *im, float H, int *corda, int *raio) {
    float s = H / 1080; int W = (int)(im->w / s), linhas = 0; uint8_t tem[1080] = {0}; *corda = *raio = 0;
    for (int y = 150; y < 920; y++) { int n = 0; for (int x = W - 15; x < W - 3; x++) n += af_azul(im, s, x, y) > 45; tem[y] = n > 1; linhas += tem[y]; }
    if (linhas < 20) return; // lista fechada: nada escrito na beirada
    for (int q = 0; q < 2; q++) *(q ? raio : corda) = af_achar(im, s, &af_mapa, q, W - 8 - af_mapa.l[q], W - af_mapa.l[q] + 1, 150, 900, tem);
}
// No atlas: a janela de abrir o mapa é a que tem o botão Traverse. Os afixos ficam centrados acima dele.
static float af_cinza(const Imagem *im, float s, const uint8_t *t, int L, int A, int x, int y, int px, int py) {
    float a = 0, b = 0, ab = 0, aa = 0, bb = 0; int n = 0;
    for (int j = 0; j < A; j += py) for (int i = (j / py) % px; i < L; i += px) {
        int X = (int)((x + i + .5f) * s), Y = (int)((y + j + .5f) * s);
        if (X < 0 || Y < 0 || X >= im->w || Y >= im->h) return 0;
        const uint8_t *q = im->px + (size_t)Y * im->passo + X * 4; float u = q[0] * .114f + q[1] * .587f + q[2] * .299f, v = t[j * L + i];
        a += u; b += v; ab += u * v; aa += u * u; bb += v * v; n++;
    }
    aa -= a * a / n; bb -= b * b / n; return aa > 100 * n ? (ab - a * b / n) / sqrtf(aa * bb) : 0;
}
static int atlas_aberto(const Imagem *im, float H) { // o título World, sempre no mesmo lugar
    float s = H / 1080; int c = (int)(im->w / s / 2 + .5f) - AF_WL / 2;
    for (int y = 16; y <= 20; y++) for (int x = c - 3; x <= c + 3; x++) if (af_cinza(im, s, af_world, AF_WL, AF_WH, x, y, 1, 1) > .7f) return 1;
    return 0;
}
static int ler_atlas(const Imagem *im, float H, int *corda, int *raio) { // devolve 1 se a janela de abrir o mapa está na tela
    float s = H / 1080, m = .7f; int W = (int)(im->w / s), cx = 0, cy = 0; *corda = *raio = 0;
    for (int y = 480; y < 1010; y++) for (int x = 100; x < W - 100 - AF_TL; x++) {
        const uint8_t *q = im->px + (size_t)(int)((y + 5.5f) * s) * im->passo + (int)((x + 5.5f) * s) * 4, *z = im->px + (size_t)(int)((y + 14.5f) * s) * im->passo + (int)((x + .5f) * s) * 4;
        if (q[1] < 100 || abs(q[0] - q[2]) > 50 || z[1] > 90) continue; // dentro da perna do T; canto escuro
        if (af_cinza(im, s, af_traverse, AF_TL, AF_TH, x, y, 5, 3) < .5f) continue;
        float r = af_cinza(im, s, af_traverse, AF_TL, AF_TH, x, y, 1, 1); if (r > m) { m = r; cx = x + AF_TL / 2; cy = y; }
    }
    if (!cx) return 0;
    for (int q = 0; q < 2; q++) { int x = cx - af_atlas.l[q] / 2 + 8; *(q ? raio : corda) = af_achar(im, s, &af_atlas, q, x - 16, x + 16, cy - 420, cy - 180, NULL); }
    return 1;
}

// ---------- detonador ----------
// Compara a caixa sem a alavanca: o X amarelo de um NPC pode cair por cima (aí esses pixels não contam). O nome do checkpoint costuma
// cobrir o alto da caixa, à direita, até quase o meio dela, ou o pé dela inteiro (quando o ícone fica logo acima do nome): por isso há notas
// sem cada um desses pedaços, que precisam ser mais altas para valer.
static int achar_detonador(const Imagem *im, float H, float y0, float y1, float *ox, float *oy) { // só entre as linhas y0 e y1
    float s = H / 1080, melhor = 0; int m = (int)(14 * s) + 2;
    #define DET(X, Y) (im->px + (size_t)(int)(y + (Y) * s + .5f) * im->passo + (int)(x + (X) * s + .5f) * 4)
    #define DLUZ(q) ((q)[0] + (q)[1] + (q)[2])
    struct { int o; uint8_t papel, canto, c[3]; } t[22 * 13]; // canto 5..9 = o mesmo grupo 0..4, no meio à esquerda (o nome pode cobrir)
    int nt = 0; // onde cada ponto do desenho cai na foto: igual em toda posição
    #define DESLOC(X, Y) ((int)floorf((Y) * s + .5f) * im->passo + (int)floorf((X) * s + .5f) * 4)
    for (int j = 0; j < 22; j++) for (int i = 0; i < 13; i++) if (icone_det[j][i][3] == 1 || icone_det[j][i][3] == 2) {
        t[nt].o = DESLOC(i - 6, j - 14); t[nt].papel = icone_det[j][i][3]; t[nt].canto = j >= 16 ? 4 : (j < 11 && i > 5) | (j < 14 && i > 6) << 1; if (i < 7 && j >= 6 && j < 16) t[nt].canto += 5; memcpy(t[nt++].c, icone_det[j][i], 3);
    }
#ifdef __AVX2__
    struct { int a, b, canto; __m256i c; } par[22 * 13]; int np_ = 0; uint8_t feito[22 * 13] = {0}; vi fixo[10][3]; memset(fixo, 0, sizeof fixo); // os pontos que sempre contam vão de dois em dois; as somas do desenho neles já ficam prontas
    for (int i = 0; i < nt; i++) if (t[i].papel != 2 && !feito[i]) {
        int j = i + 1; while (j < nt && (t[j].papel == 2 || feito[j] || t[j].canto != t[i].canto)) j++;
        par[np_].a = t[i].o; par[np_].b = j < nt ? t[j].o : -1; par[np_].canto = t[i].canto; par[np_++].c = _mm256_set1_epi32(t[i].c[0] | (j < nt ? t[j].c[0] << 16 : 0));
        fixo[t[i].canto][0] += t[i].c[0]; fixo[t[i].canto][1] += t[i].c[0] * t[i].c[0]; fixo[t[i].canto][2] += 1;
        if (j < nt) { fixo[t[i].canto][0] += t[j].c[0]; fixo[t[i].canto][1] += t[j].c[0] * t[j].c[0]; fixo[t[i].canto][2] += 1; feito[j] = 1; }
    }
    struct { int o, canto; uint8_t c; } solto[22 * 13]; int ns = 0; for (int i = 0; i < nt; i++) if (t[i].papel == 2) { solto[ns].o = t[i].o; solto[ns].canto = t[i].canto; solto[ns++].c = t[i].c[0]; }
#endif /* __AVX2__ */
    int oe = DESLOC(2, 2), of = DESLOC(-2, 3), og = DESLOC(-5, -3), oh = DESLOC(1, -2);
#ifndef __AVX2__
    for (int y = y0 > m ? (int)y0 : m; y < y1 && y < im->h - m; y++) for (int x = m; x < im->w - m; x++) {
#else /* __AVX2__ */
    for (int y = y0 > m ? (int)y0 : m; y < y1 && y < im->h - m; y++) for (int x = m, pronto = 0; x < im->w - m; x++) {
#endif /* __AVX2__ */
        if (x > im->w - .21f * H && y < .265f * H) break; // o minimapa do canto tem o mesmo ícone
        const uint8_t *p = im->px + (size_t)y * im->passo + x * 4, *e = p + oe;
#ifdef __AVX2__
        if (x + 8 <= im->w - m && (y >= .265f * H || x + 8 <= im->w - .21f * H)) {
            if (x < pronto) goto um;
            vi E = v_luz(v_ler(e)), vale = (E <= 260) & (v_luz(v_ler(p + of)) <= 260) & ((v_luz(v_ler(p + og)) >= E + 90) | (v_luz(v_ler(p + oh)) >= E + 90));
            if (!v_bits(vale)) { x += 7; continue; }
            vi S[10][6] = {{{0}}}; // só o azul: já derruba quase tudo
            for (int i = 0; i < 10; i++) { S[i][1] = fixo[i][0]; S[i][4] = fixo[i][1]; S[i][5] = fixo[i][2]; }
            for (int i = 0; i < np_; i++) {
                __m256i u = _mm256_and_si256((__m256i)v_ler(p + par[i].a), _mm256_set1_epi32(255)); vi *z = S[par[i].canto];
                if (par[i].b != -1) u = _mm256_or_si256(u, _mm256_slli_epi32(_mm256_and_si256((__m256i)v_ler(p + par[i].b), _mm256_set1_epi32(255)), 16));
                z[0] += (vi)_mm256_madd_epi16(u, _mm256_set1_epi16(1)); z[2] += (vi)_mm256_madd_epi16(u, par[i].c); z[3] += (vi)_mm256_madd_epi16(u, u);
            }
            for (int i = 0; i < ns; i++) { // o X amarelo pode cobrir estes: aí não contam
                vi q = v_ler(p + solto[i].o), u = V_B(q), v = {0}, um_ = {0}, *z = S[solto[i].canto]; v += solto[i].c; um_ += 1;
                vi fica = ~((V_R(q) - u > 45) & (V_G(q) - u > 25)); u &= fica; v &= fica; um_ &= fica;
                z[0] += u; z[1] += v; z[2] += v_mul(u, v); z[3] += v_mul(u, u); z[4] += v_mul(v, v); z[5] += um_;
            }
            vi N[5][6], vivo = {0}, E5[6] = {{0}}; for (int c = 0; c < 5; c++) for (int i = 0; i < 6; i++) { E5[i] += S[c + 5][i]; S[c][i] += S[c + 5][i]; }
            for (int i = 0; i < 6; i++) { N[3][i] = S[0][i] + S[1][i] + S[2][i] + S[3][i]; N[0][i] = N[3][i] + S[4][i]; N[1][i] = S[0][i] + S[2][i] + S[4][i]; N[2][i] = S[0][i] + S[1][i] + S[4][i]; N[4][i] = N[0][i] - E5[i]; }
            for (int i = 0; i < 5; i++) { vf n = v_f(N[i][5]), a = v_f(N[i][0]), b = v_f(N[i][1]); vivo |= v_f(N[i][2]) - a * b / n >= .59f * v_raiz((v_f(N[i][3]) - a * a / n) * (v_f(N[i][4]) - b * b / n)); }
            if (!v_bits(vale & vivo)) { x += 7; continue; }
            pronto = x + 8;
        }
        um:;
#endif /* __AVX2__ */
        if (DLUZ(e) > 260) continue; // lado direito da caixa: escuro
        const uint8_t *f = p + of, *g = p + og, *g2 = p + oh; // frente escura, canto da tampa (ou o meio dela) claro
        if (DLUZ(f) > 260 || (DLUZ(g) < DLUZ(e) + 90 && DLUZ(g2) < DLUZ(e) + 90)) continue;
        float ab[5] = {0}, aa[5] = {0}, bb[5] = {0}, nota = 0; // 0 = inteira, 1 e 2 = sem um dos cantos, 3 = sem o pé, 4 = sem o meio à esquerda
        for (int k = 0; k < 3; k++) {
            float S[10][6] = {{0}}, E[6] = {0}; // E = o que o nome cobre quando vem da esquerda
            for (int i = 0; i < nt; i++) {
                const uint8_t *q = p + t[i].o;
                if (t[i].papel == 2 && q[2] - q[0] > 45 && q[1] - q[0] > 25) continue;
                float u = q[k], v = t[i].c[k], *z = S[t[i].canto];
                z[0] += u; z[1] += v; z[2] += u * v; z[3] += u * u; z[4] += v * v; z[5]++;
            }
            for (int c = 0; c < 5; c++) for (int i = 0; i < 6; i++) { E[i] += S[c + 5][i]; S[c][i] += S[c + 5][i]; }
            float N[5][6]; for (int i = 0; i < 6; i++) { N[3][i] = S[0][i] + S[1][i] + S[2][i] + S[3][i]; N[0][i] = N[3][i] + S[4][i]; N[1][i] = S[0][i] + S[2][i] + S[4][i]; N[2][i] = S[0][i] + S[1][i] + S[4][i]; N[4][i] = N[0][i] - E[i]; }
            int vivo = 0;
            for (int i = 0; i < 5; i++) { float *z = N[i]; ab[i] += z[2] - z[0] * z[1] / z[5]; aa[i] += z[3] - z[0] * z[0] / z[5]; bb[i] += z[4] - z[1] * z[1] / z[5]; vivo |= ab[i] >= .6f * sqrtf(aa[i] * bb[i]); }
            if (!vivo) { memset(aa, 0, sizeof aa); break; } // já não é
        }
        for (int i = 0; i < 5; i++) if (aa[i] > 0) nota = fmaxf(nota, ab[i] / sqrtf(aa[i] * bb[i]) - (i > 2 ? .815f : i ? .80f : .765f));
        if (nota > melhor) { melhor = nota; *ox = (float)x; *oy = y - 4 * s; }
    }
    return melhor > 0;
}

// ---------- o jogador no mapa ----------
// O X laranja é o jogador. O mapa pode ter sido arrastado, então o meio da tela não serve. Diferença média de cor, por canal:
// até 10 quando é ele e 17 ou mais em todo o resto, nos prints em 1080. Fora de 1080 o desenho muda um pouco: mais folga.
// Se não achar assim, tenta o X escurecido por igual (já visto a 85%): acerta o brilho antes de comparar e exige diferença bem menor.
static int achar_eu_em(const Imagem *im, float H, const int *onde, float *ox, float *oy) { // onde = {x0, y0, x1, y1}, ou NULL: a tela toda
    static const struct { signed char x, y; uint8_t c[3]; } eu[] = { // azul, verde, vermelho
        {-3,-1,{32,142,192}}, {-2,-1,{30,130,234}}, {-1,-1,{27,85,176}}, {0,-1,{34,86,171}}, {1,-1,{47,143,227}}, {2,-1,{96,155,208}},
        {-2,0,{26,89,192}}, {-1,0,{25,90,193}}, {0,0,{37,93,192}}, {1,0,{64,106,188}},
        {-3,1,{38,126,168}}, {-2,1,{35,118,223}}, {-1,1,{29,77,198}}, {0,1,{21,91,181}}, {1,1,{26,119,218}},
        {-3,2,{48,181,230}}, {-2,2,{32,110,199}}, {1,2,{22,109,205}}, {2,2,{43,183,245}}};
    enum { N_EU = sizeof eu / sizeof *eu };
    float s = H / 1080; int m = (int)(4 * s) + 2, lim = (int)((fabsf(s - 1) < .02f ? 13 : 19) * 3 * N_EU), melhor = lim, x0 = m, y0 = m, x1 = im->w - m, y1 = (int)fminf(ceilf(H * .83f - m), (float)(im->h - m));
    if (onde) { if (onde[0] > x0) x0 = onde[0]; if (onde[1] > y0) y0 = onde[1]; if (onde[2] < x1) x1 = onde[2]; if (onde[3] < y1) y1 = onde[3]; }
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) { // embaixo fica a barra do jogo
        if (x > im->w - .21f * H && y < .265f * H) break; // o minimapa
        const uint8_t *q = im->px + (size_t)y * im->passo + x * 4; int d = 0;
#ifdef __AVX2__
        if (x + 8 <= x1) { vi p = v_ler(q), R = V_R(p); if (!v_bits((R >= 150) & (R - V_B(p) >= 80) & (R - V_G(p) >= 50))) { x += 7; continue; } }
#endif /* __AVX2__ */
        if (q[2] < 150 || q[2] - q[0] < 80 || q[2] - q[1] < 50) continue;
        for (int i = 0; i < N_EU && d < melhor; i++) { q = DET(eu[i].x, eu[i].y); for (int k = 0; k < 3; k++) d += abs(q[k] - eu[i].c[k]); }
        if (d < melhor) { melhor = d; *ox = x - .5f * s; *oy = y + .5f * s; }
    }
    if (melhor < lim) return 1;
    float menor = lim * .6f, cc = 0;
    for (int i = 0; i < N_EU; i++) for (int k = 0; k < 3; k++) cc += (float)eu[i].c[k] * eu[i].c[k];
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) {
        if (x > im->w - .21f * H && y < .265f * H) break;
        const uint8_t *q = im->px + (size_t)y * im->passo + x * 4; float qc = 0, d = 0;
#ifdef __AVX2__
        if (x + 8 <= x1) { vi p = v_ler(q), R = V_R(p); if (!v_bits((R >= 135) & (R - V_B(p) >= 70) & (R - V_G(p) >= 40))) { x += 7; continue; } }
#endif /* __AVX2__ */
        if (q[2] < 135 || q[2] - q[0] < 70 || q[2] - q[1] < 40) continue;
        for (int i = 0; i < N_EU; i++) { q = DET(eu[i].x, eu[i].y); for (int k = 0; k < 3; k++) qc += (float)q[k] * eu[i].c[k]; }
        float g = qc / cc; // o brilho que melhor explica o que está ali
        if (g < .75f || g > 1) continue;
        for (int i = 0; i < N_EU && d < menor; i++) { q = DET(eu[i].x, eu[i].y); for (int k = 0; k < 3; k++) d += fabsf(q[k] - g * eu[i].c[k]); }
        if (d < menor) { menor = d; *ox = x - .5f * s; *oy = y + .5f * s; }
    }
    return menor < lim * .6f;
}
static int achar_eu(const Imagem *im, float H, float *ox, float *oy) { return achar_eu_em(im, H, NULL, ox, oy); }

// ---------- medida da explosão ----------
// A câmera do jogo é fixa, então cada ponto da tela tem um lugar certo no chão. Ajustado em três círculos do jogo: erro de 0,08 u.
// A escala vem de três pares de explosivos postos no limite da corda: 94, 94,8 e 95,9 u. A corda é três vezes o raio.
#define RAIO_BASE 31.2f // raio do círculo verde sem modificador = 100%
#define CORDA_DET 93.8f // a corda medida do detonador ao círculo: 93,6 u com 100% e 118,2 u com o afixo de 26%
#define CORDA_BASE 94.5f // de um explosivo ao próximo = 100%
static void tela_chao(float x, float y, float W, float H, float *X, float *Y) { // em u, a partir do jogador, já sem a inclinação
    float s = 1080 / H, v = y * s - 495.85f, k = v / (8.8177f + .0038897f * v);
    *Y = k * 1.085f; *X = (x - W / 2) * s * (1 - .0038897f * k) / 11.055f;
}
// Acha o círculo verde de quem está escolhendo onde pôr o explosivo. fora = as minhas janelas (px). Devolve quantos doze avos da volta apareceram.
static int medir_circulo(const Imagem *im, float H, const int (*fora)[4], int nf, float *cx, float *cy, float *raio) {
    enum { MAXP = 6000 };
    float (*p)[2] = malloc(MAXP * sizeof *p), melhor[3] = {0}; int n = 0, visto = 0, topo = 0, arcos = 0; uint32_t z = 2463534242u;
    if (!p) return 0;
    for (int y = 0; y < im->h; y++) for (int x = 0; x < im->w; x++) {
        const uint8_t *q = im->px + (size_t)y * im->passo + x * 4; int k = 0;
#ifdef __AVX2__
        if (x + 8 <= im->w) { vi v = v_ler(q), G = V_G(v); if (!v_bits((G >= 171) & (G - V_B(v) >= 71) & (G - V_R(v) >= 71))) { x += 7; continue; } }
#endif /* __AVX2__ */
        if (q[1] < 171 || q[1] - q[0] < 71 || q[1] - q[2] < 71) continue;
        for (int i = 0; i < nf && !k; i++) k = x >= fora[i][0] && x < fora[i][2] && y >= fora[i][1] && y < fora[i][3];
        if (k) continue;
        z ^= z << 13; z ^= z >> 17; z ^= z << 5; // amostra igual de toda a tela
        int d = n < MAXP ? n++ : (int)(z % (uint32_t)++visto); if (n == MAXP && !visto) visto = MAXP;
        if (d < MAXP) tela_chao((float)x, (float)y, (float)im->w, H, &p[d][0], &p[d][1]);
    }
#ifdef __AVX2__
    static float ax_[1504 + 8], ay_[1504 + 8]; int na = 0, folga = 1 + n / 1500;
    for (int i = 0; i < n && na < 1504; i += folga) { ax_[na] = p[i][0]; ay_[na++] = p[i][1]; }
    for (int i = na; i < na + 8 && i < 1512; i++) ax_[i] = ay_[i] = 1e9f; // completa o último grupo de oito com pontos que não contam
#endif /* __AVX2__ */
    for (int t = 0; n >= 200 && t < 6000; t++) { // três pontos dão um círculo; fica o que passa por mais pontos
        const float *q[3]; for (int i = 0; i < 3; i++) { z ^= z << 13; z ^= z >> 17; z ^= z << 5; q[i] = p[z % (uint32_t)n]; }
        float ax = q[1][0] - q[0][0], ay = q[1][1] - q[0][1], bx = q[2][0] - q[0][0], by = q[2][1] - q[0][1], d = 2 * (ax * by - ay * bx);
        if (fabsf(d) < 40) continue;
        float a = ax * ax + ay * ay, b = bx * bx + by * by, ux = (by * a - ay * b) / d, uy = (ax * b - bx * a) / d, r = hypotf(ux, uy); int c = 0;
        if (r < RAIO_BASE * .45f || r > RAIO_BASE * 2.6f) continue;
        ux += q[0][0]; uy += q[0][1];
#ifdef __AVX2__
        { // conta com folga, de oito em oito; se nem assim passa do melhor, a conta exata não precisa
            float r0 = (r - .301f) * (r - .301f), r1 = (r + .301f) * (r + .301f); vi m = {0}; int k = 0, teto = 0;
            for (; k < na; k += 8) {
                vf X, Y; memcpy(&X, ax_ + k, 32); memcpy(&Y, ay_ + k, 32); X -= ux; Y -= uy; X = X * X + Y * Y; m -= (X > r0) & (X < r1);
                if ((k & 120) == 120) { teto = 0; for (int i = 0; i < 8; i++) teto += m[i]; if (k + 8 < na && teto + na - k - 8 <= topo) break; } // nem se todos os que faltam contassem
            }
            if (k < na) continue;
            teto = 0; for (int i = 0; i < 8; i++) teto += m[i];
            if (teto <= topo) continue;
        }
#endif /* __AVX2__ */
        for (int i = 0; i < n; i += 1 + n / 1500) c += fabsf(hypotf(p[i][0] - ux, p[i][1] - uy) - r) < .3f;
        if (c > topo) { topo = c; melhor[0] = ux; melhor[1] = uy; melhor[2] = r; }
    }
    if (topo) {
        int v[12] = {0}, c = 0; float soma = 0;
        for (int i = 0; i < n; i++) { float x = p[i][0] - melhor[0], y = p[i][1] - melhor[1], r = hypotf(x, y); if (fabsf(r - melhor[2]) < .4f) { v[(int)((atan2f(y, x) + 3.14159f) * 1.9098f) % 12]++; c++; soma += r; } }
        for (int i = 0; i < 12; i++) arcos += v[i] > 12;
        *cx = melhor[0]; *cy = melhor[1]; *raio = c ? soma / c : 0;
        if (c < 250) arcos = 0;
    }
    free(p);
    return arcos;
}

// ---------- explosivos que já estão no mapa ----------
static int achar_explosivos(const Imagem *im, float H, float (*o)[2], int max) {
    float s = H / 1080, nota[MAX_EXP]; int n = 0, m = (int)(17 * s) + 1; if (max > MAX_EXP) max = MAX_EXP;
#ifndef __AVX2__
    for (int y = m; y < im->h - m; y++) for (int x = m; x < im->w - m; x++) {
#else /* __AVX2__ */
    struct { uint8_t j, i, j2, i2; __m256i c; } par[13 * 13 + 1]; int np = 0, meio_ = 0, sb = 0, BB = 0, nt = 0; // os pontos do desenho, de dois em dois (só o azul)
    for (int j = 0; j < 26; j++) for (int i = 0; i < 13; i++) if (icone_exp[j][i][3]) {
        int c = icone_exp[j][i][0]; sb += c; BB += c * c; nt++;
        if (!meio_) { par[np].j = par[np].j2 = (uint8_t)j; par[np].i = par[np].i2 = (uint8_t)i; par[np].c = _mm256_set1_epi32(c); } else { par[np].j2 = (uint8_t)j; par[np].i2 = (uint8_t)i; par[np].c = _mm256_or_si256(par[np].c, _mm256_set1_epi32(c << 16)); np++; }
        meio_ = !meio_;
    }
    for (int y = m; y < im->h - m; y++) for (int x = m, pronto = 0; x < im->w - m; x++) {
#endif /* __AVX2__ */
        if (x > im->w - .21f * H && y < .265f * H) break; // minimapa
        const uint8_t *p = im->px + (size_t)(int)(y - 7 * s) * im->passo + x * 4, *q = im->px + (size_t)(int)(y + 5 * s) * im->passo + (int)(x + 2 * s) * 4;
#ifdef __AVX2__
        if (x + 8 <= im->w - m && (y >= .265f * H || x + 8 <= im->w - .21f * H) && x >= pronto) {
            vi P = v_ler(p), G = V_G(P), vale = (G >= 90) & (G >= V_B(P)) & (G + 25 >= V_R(P)) & (V_G(v_ler(q)) <= 95);
            if (!v_bits(vale)) { x += 7; continue; }
            vi A = {0}, AB = {0}, AA = {0}; const uint8_t *l[26]; int X[13];
            for (int j = 0; j < 26; j++) l[j] = im->px + (size_t)(int)(y + (j - 16) * s + .5f) * im->passo;
            for (int i = 0; i < 13; i++) X[i] = (int)(x + (i - 6) * s + .5f) * 4;
            for (int i = 0; i < np + meio_; i++) {
                __m256i u = _mm256_and_si256((__m256i)v_ler(l[par[i].j] + X[par[i].i]), _mm256_set1_epi32(255));
                if (i < np) u = _mm256_or_si256(u, _mm256_slli_epi32(_mm256_and_si256((__m256i)v_ler(l[par[i].j2] + X[par[i].i2]), _mm256_set1_epi32(255)), 16));
                A += (vi)_mm256_madd_epi16(u, _mm256_set1_epi16(1)); AB += (vi)_mm256_madd_epi16(u, par[i].c); AA += (vi)_mm256_madd_epi16(u, u);
            }
            vf a = v_f(A);
            if (!v_bits(vale & (v_f(AB) - a * ((float)sb / nt) >= .59f * v_raiz((v_f(AA) - a * a / (float)nt) * (BB - (float)sb * sb / nt))))) { x += 7; continue; }
            pronto = x + 8;
        }
#endif /* __AVX2__ */
        if (p[1] < 90 || p[1] < p[0] || p[1] + 25 < p[2] || q[1] > 95) continue; // torre esverdeada em cima, base escura embaixo
        float ab = 0, aa = 0, bb = 0;
        for (int k = 0; k < 3; k++) {
            if (k && ab < .6f * sqrtf(aa * bb)) break; // já não é
            float a = 0, b = 0, AB = 0, AA = 0, BB = 0, c = 0;
            for (int j = 0; j < 26; j++) for (int i = 0; i < 13; i++) if (icone_exp[j][i][3]) {
                float u = im->px[(size_t)(int)(y + (j - 16) * s + .5f) * im->passo + (int)(x + (i - 6) * s + .5f) * 4 + k], v = icone_exp[j][i][k];
                a += u; b += v; AB += u * v; AA += u * u; BB += v * v; c++;
            }
            ab += AB - a * b / c; aa += AA - a * a / c; bb += BB - b * b / c;
        }
        float r = aa > 0 && ab >= .6f * sqrtf(aa * bb) ? ab / sqrtf(aa * bb) : 0; int j = 0;
        if (r < .75f) continue;
        while (j < n && hypotf(o[j][0] - x, o[j][1] - (y - 3 * s)) > 9 * s) j++;
        if (j == n) { if (n == max) continue; n++; nota[j] = 0; }
        if (r > nota[j]) { nota[j] = r; o[j][0] = (float)x; o[j][1] = y - 3 * s; } // o meio do ícone, como no detonador
    }
    return n;
}
// A ordem em que foram postos. O ícone não diz a vez dele, mas a contagem diz quantos já havia quando ele apareceu: `ate` é a vez mais tardia
// que pode ser a dele. Soltar um ícone é sempre seguro, porque ele volta com um `ate` mais folgado; adiantar nunca é.
typedef struct { float x, y; int ate, visto; } Posto; // visto = estava na última foto do mapa
typedef struct { int total, restam, n, duvida; Posto e[MAX_EXP + 1]; } Memoria; // total = a contagem sem nenhum posto, -1 = não vi; restam = -1: ainda não li; duvida = leitura estranha esperando a segunda igual
static void memoria_zerar(Memoria *m) { m->total = m->restam = m->duvida = -1; m->n = 0; }
static int postos_ja(const Memoria *m) { return m->total < 0 || m->restam < 0 ? -1 : m->total - m->restam; } // -1 = não sei
static void soltar_postos(Memoria *m, int k) { // tira os que não estão na foto, menos os que com certeza vieram antes da vez k
    int n = 0; for (int i = 0; i < m->n; i++) if (m->e[i].visto || m->e[i].ate < k) m->e[n++] = m->e[i];
    m->n = n;
}
// Uma leitura da contagem. Devolve 1 se vale; 0 = estranha: precisa vir igual na próxima foto. Pôr mais um ou alguns é o normal e vale na hora.
static int memoria_contar(Memoria *m, int restam, int seta) {
    int chave = restam * 2 + !!seta, k = postos_ja(m), igual = m->restam == restam && (seta ? m->total != restam : m->total == restam);
    if (igual || (seta && k >= 0 && restam < m->restam && m->restam - restam <= 3)) { m->restam = restam; m->duvida = -1; return 1; }
    if (m->duvida != chave) { m->duvida = chave; return 0; }
    m->duvida = -1;
    if (!seta) { m->total = m->restam = restam; m->n = 0; return 1; } // nenhum posto
    if (m->total >= 0 && restam >= m->total) { m->total = -1; m->n = 0; } // há mais do que no começo: já não sei quantos foram
    int desfez = m->restam >= 0 && restam > m->restam; m->restam = restam;
    if (desfez && m->total >= 0) {
        for (int i = 0; i < m->n; i++) m->e[i].visto = 0; // a próxima foto traz de volta os que ficaram
        soltar_postos(m, m->total - restam);
    }
    return 1;
}
static void memoria_icones(Memoria *m, const float (*e)[2], int n) { // os ícones de uma foto com o mapa aberto, logo depois de uma contagem que valeu
    int k = postos_ja(m);
    for (int i = 0; i < m->n; i++) m->e[i].visto = 0;
    if (k < 1) return;
    for (int i = 0; i < n; i++) {
        int j = 0; while (j < m->n && hypotf(m->e[j].x - e[i][0], m->e[j].y - e[i][1]) > 6) j++;
        if (j == m->n) { if (m->n > MAX_EXP) continue; m->e[m->n++] = (Posto){e[i][0], e[i][1], k - 1, 1}; }
        m->e[j].x = e[i][0]; m->e[j].y = e[i][1]; m->e[j].visto = 1; // desfazer e pôr quase no mesmo lugar: vale o de agora
    }
    if (m->n > k) soltar_postos(m, 0); // desfez e pôs outro entre duas fotos: só vale o que está à vista
}
// Qual foi o último posto? Quem apareceu entre duas fotos fica junto num grupo; dentro dele a corda diz que ordens são possíveis.
// Devolve o ícone, -1 = falta ver algum, -2 = mais de um pode ser o último.
static int ultimo_posto(const Memoria *m, float dx, float dy, float corda) {
    int k = postos_ja(m), ord[MAX_EXP + 1], fim[MAX_EXP + 1], nf = 0, a = 0; float max = corda * 1.06f;
    if (k < 1 || m->n != k) return -1;
    for (int i = 0; i < k; i++) { int j = i; for (; j > 0 && m->e[ord[j - 1]].ate > m->e[i].ate; j--) ord[j] = ord[j - 1]; ord[j] = i; }
    for (int i = 0; i < k; i++) if (m->e[ord[i]].ate < i) return -1; // não fecha: alguma leitura saiu errada
    while (a < k) {
        int b = a + 1, novo[MAX_EXP + 1], nn = 0; while (b < k && m->e[ord[b - 1]].ate >= b) b++;
        int t = b - a; const int *g = ord + a;
        if (t == 1) novo[nn++] = g[0];
        else {
            uint32_t *q = t <= 20 ? calloc((size_t)1 << t, sizeof *q) : NULL; // q[quais já foram] = quem pode ter sido o último deles
            #define PERTO(X, Y, i) (dist_chao(X, Y, m->e[g[i]].x, m->e[g[i]].y) <= max)
            if (q) {
                uint32_t viz[20] = {0};
                for (int i = 0; i < t; i++) for (int j = 0; j < t; j++) if (i != j && PERTO(m->e[g[j]].x, m->e[g[j]].y, i)) viz[i] |= 1u << j;
                for (int i = 0; i < t; i++) { int da = !a && PERTO(dx, dy, i); for (int j = 0; j < nf && !da; j++) da = PERTO(m->e[fim[j]].x, m->e[fim[j]].y, i); if (da) q[1u << i] = 1u << i; }
                for (uint32_t s = 1; s < 1u << t; s++) if (q[s]) { int v = a; for (uint32_t z = s; z; z &= z - 1) v++; for (int i = 0; i < t; i++) if (!(s >> i & 1) && q[s] & viz[i] && v <= m->e[g[i]].ate) q[s | 1u << i] |= 1u << i; }
                for (int i = 0; i < t; i++) if (q[(1u << t) - 1] >> i & 1) novo[nn++] = g[i];
            }
            #undef PERTO
            free(q);
            if (!nn) for (int i = 0; i < t; i++) novo[nn++] = g[i]; // a corda não explica: pode ser qualquer um
        }
        memcpy(fim, novo, sizeof fim); nf = nn; a = b;
    }
    if (nf != 1) return -2;
    for (int i = 0; i < k; i++) if (!m->e[i].visto && m->e[i].ate >= k - 2) return -1; // os dois mais novos têm de estar à vista: um deles pode ter sido desfeito e trocado
    return fim[0];
}
// O número acima do botão, se o claro dele chega a `minimo`. -1 = não deu para ler; *postos = a seta de desfazer está acesa;
// *apagada = a seta está lá, mas cinza; *claro = o ponto mais claro do número.
static int ler_numero(const Imagem *im, float H, int minimo, int *postos, int *apagada, int *claro) {
    float s = H / 1080; int x0 = (int)(im->w - 652 * s), y0 = (int)(928 * s), w = (int)(40 * s), h = (int)(21 * s), topo = 0, total = 0, n = 0, azul = 0, nz = 0, luz = 0;
    if (x0 < 0 || y0 + h >= im->h || w > 200) return -1;
#define PX(x, y) (im->px + (size_t)(y0 + (y)) * im->passo + (x0 + (x)) * 4)
#define LUZ(x, y) (PX(x, y)[0] < PX(x, y)[1] ? PX(x, y)[0] < PX(x, y)[2] ? PX(x, y)[0] : PX(x, y)[2] : PX(x, y)[1] < PX(x, y)[2] ? PX(x, y)[1] : PX(x, y)[2])
    for (int j = (int)(925 * s); j < 950 * s; j++) for (int i = (int)(im->w - 606 * s); i < im->w - 578 * s; i++) { const uint8_t *q = im->px + (size_t)j * im->passo + i * 4; azul += q[0] - q[2]; luz += (q[0] + q[1] + q[2]) / 3; nz++; }
    *postos = azul > 20 * nz;
    *apagada = azul < 8 * nz && azul > -8 * nz && luz > 15 * nz && luz < 45 * nz;
    int escuro = 0; for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { int v = LUZ(x, y); if (v > topo) topo = v; escuro += v < 40; }
    *claro = topo;
    if (topo < minimo || escuro < w * h / 2) return -1; // a caixa é preta com número branco
    for (int x = 0; x < w; x++) {
        int a = x, cima = h, baixo = -1;
        for (; x < w; x++) { int tem = 0; for (int y = 0; y < h; y++) if (LUZ(x, y) > .45f * topo) { tem = 1; if (y < cima) cima = y; if (y > baixo) baixo = y; } if (!tem) break; }
        if (baixo - cima < 5 * s) continue;
        if (x - a > 9.5f * s) { // dois algarismos encostados ("20"): corta na coluna mais fraca e lê um de cada vez
            int corte = 0, fraca = 256;
            for (int c = a + (int)(4 * s); c <= x - (int)(4 * s); c++) { int v = 0; for (int y = 0; y < h; y++) if (LUZ(c, y) > v) v = LUZ(c, y); if (v < fraca) { fraca = v; corte = c; } }
            if (corte) { x = corte; cima = h; baixo = -1; for (int c = a; c < x; c++) for (int y = 0; y < h; y++) if (LUZ(c, y) > .45f * topo) { if (y < cima) cima = y; if (y > baixo) baixo = y; } }
        }
        if (!a || x == w) return -1; // cortado pela borda: não é a caixa que eu esperava
        float um = 9 * s, L = (x - a) / um, T = (cima - 5 * s) / um, B = (baixo + 1 - 14 * s) / um, g[12][8], mg = 0, melhor = -9; int d = -1;
        for (int j = 0; j < 12; j++) for (int i = 0; i < 8; i++) { // média da área, com subamostra
            float v = 0; for (int q = 0; q < 16; q++) v += LUZ(a + (int)((i + (q % 4 + .5f) / 4) * (x - a) / 8), cima + (int)((j + (q / 4 + .5f) / 4) * (baixo + 1 - cima) / 12));
            g[j][i] = v; mg += v / 96;
        }
        for (int k = 0; k < 10; k++) {
            const Digito *t = &digito[k]; float mt = 0, ab = 0, aa = 0, bb = 0;
            for (int i = 0; i < 96; i++) mt += t->px[i / 8][i % 8] / 96.f;
            for (int i = 0; i < 96; i++) { float u = g[i / 8][i % 8] - mg, v = t->px[i / 8][i % 8] - mt; ab += u * v; aa += u * u; bb += v * v; }
            float r = ab / sqrtf(aa * bb + 1) - .6f * (fabsf(L - t->larg) + fabsf(T - t->topo) + fabsf(B - t->base));
            if (r > melhor) { melhor = r; d = k; }
        }
        if (melhor < .3f || ++n > 3) return -1;
        total = total * 10 + d;
    }
#undef PX
#undef LUZ
    return n ? total : -1;
}
// Quantos explosivos restam: o número branco.
static int ler_contagem(const Imagem *im, float H, int *postos) { int apagada, claro; return ler_numero(im, H, 150, postos, &apagada, &claro); }
// O canto do detonador: 1 = "0" cinza com a seta acesa (tudo posto, falta apertar), 2 = "0" cinza com a seta cinza (detonou),
// 3 = ainda há explosivo para pôr, 0 = não dá para saber. Tela escurecida por um menu não passa: o cinza do "0" tem brilho certo.
static int ler_detonador(const Imagem *im, float H) {
    int seta = 0, apagada = 0, claro = 0, n = ler_numero(im, H, 105, &seta, &apagada, &claro);
    if (n > 0) return 3;
    if (n || claro >= 150) return 0;
    return seta ? 1 : apagada ? 2 : 0;
}

// ---------- solver ----------
// Regra do jogador: o filtro é por remnant. Recompensa igual ou acima dele obriga o remnant a entrar na rota, sejam quais forem as runas.
// Entre as rotas que levam os obrigatórios, vence a que leva todos os altares; fora isso decide o juice, em que cada recompensa menor entra pelo que vale (PONTOS_DIV por divine).
static float loot(const Pedido *p, int i, int antes) { // antes = remnants já estourados
    uint8_t at[N_RUNAS] = {0}; float s = 1;
    for (int j = 0; j < p->nr; j++) if (antes >> j & 1) for (int k = 0; k < p->r[j].n; k++) if (p->r[j].ouro[k] && p->r[j].runa[k] >= 0) at[p->r[j].runa[k]] = 1;
    for (int k = 0; k < p->r[i].n; k++) if (p->r[i].runa[k] >= 0) at[p->r[i].runa[k]] = 1;
    for (int r = 0; r < N_RUNAS; r++) if (at[r]) s += p->peso[r];
    float v = p->r[i].valor;
    return base_remanescente(p->r[i].n) * (s < .2f ? .2f : s) + (v > 0 && v < p->filtro ? PONTOS_DIV(p->chaos_div) * v : 0); // abaixo do filtro a recompensa só ajuda
}
// Segunda opinião, para desempatar rotas de juice parecido: toda runa vale igual (menos as de peso negativo) e cada altar conta pelas runas que tem.
#define QUASE .05f // até quanto de juice se troca por mais altares, runas e recompensas
static float volume(const Pedido *p, int i, int antes) {
    uint8_t at[N_RUNAS] = {0}; int q = 0;
    for (int j = 0; j < p->nr; j++) if (j == i || antes >> j & 1) for (int k = 0; k < p->r[j].n; k++) if (p->r[j].runa[k] >= 0 && (j == i || p->r[j].ouro[k])) at[p->r[j].runa[k]] = 1;
    for (int r = 0; r < N_RUNAS; r++) q += at[r] && p->peso[r] >= 0;
    return p->r[i].n * (1 + .25f * q) + (p->r[i].valor > 0 ? PONTOS_DIV(p->chaos_div) * p->r[i].valor : 0);
}
// Recompensa que conta para o filtro: trocar uma cara pela linha com nível 6 (até 25% menos) não tira o Vestígio dos obrigatórios.
static float premio(const Pedido *p, int i) {
    const Remanescente *r = &p->r[i]; float m = r->valor; int topo = 0;
    for (int q = 0; q < p->nop[i]; q++) m = fmaxf(m, p->op[i][q].valor);
    for (int k = 0; k < r->n; k++) topo |= r->runa[k] >= 0 && p->chaos[r->runa[k]] >= CHAOS_NIVEL[SEMPRE];
    return topo && r->valor >= ACEITA * m - 1e-4f ? m : r->valor;
}
static int obrigatorio(const Pedido *p, int i) { return p->filtro > 0 && premio(p, i) >= p->filtro; }
typedef struct { float x, y; } P2;
#define RASPAO 1.16f // a explosão é medida com 5% de folga para menos; para "não pegar", 10% para mais
enum { FINOS = 90, MAX_QUINA = 600, MAX_PT = MAX_REM * FINOS + MAX_CAND + 1, FOLGA_EXP = 3 };
// Pontos: em volta de cada remnant, um a cada 6 u, tudo o que o alcance da explosão permite. A corda dobra nas quinas das zonas mortas.
typedef struct {
    const Pedido *p; const Chao *c; int np, nq, ini[MAX_REM + 1]; P2 v[MAX_PT], q[MAX_QUINA]; int cobre[MAX_PT], raspa[MAX_PT]; // cobre = pega com certeza; raspa = talvez pegue
    float *G, *H; int16_t *pai; int *viz, *nviz; float *bloco[MAX_REM + 1][MAX_REM]; uint16_t (*lig[MAX_REM + 1][MAX_REM])[2]; // G = quina a quina; H = quina a ponto; bloco = custo ponto a ponto (explosivos e corda), feito quando precisa; lig = remnants que as ligações do trecho podem pegar, com a corda esticada ou dividida por igual
    int nc, cand[MAX_CAND], dono[MAX_CAND], pega[MAX_CAND]; uint8_t salto[MAX_CAND][MAX_CAND]; // busca grossa: poucos pontos por remnant
    float **val, **bloco_val; float (*ganho)[MAX_REM]; int ne; // val[mask] = as linhas dos pontos possíveis nele, cada uma com o juice + 1 por explosivos gastos, 0 = não chega. Só existem os masks alcançados: com 16 remnants a tabela inteira seria enorme. bloco_val = a memória de cada um, reaproveitada de uma busca para a outra
    float *alto; uint8_t *gasto; int fila[MAX_REM], nf, livre, sem_memoria; // alto = o maior de cada val[mask]; gasto[mask][ponto] = o mínimo de explosivos para chegar, SEM = não chega
    uint16_t rastro[MAX_REM + 1][MAX_REM][24]; int8_t nras[MAX_REM + 1][MAX_REM]; // o mínimo que as ligações de cada trecho estouram, lugar por lugar; nras: 0 = ainda não visto, -1 = variado demais para guardar
} Busca;
enum { CABECA = (MAX_CAND + 3) / 4 }; // antes das linhas, em que posição está a de cada ponto (SEM = não existe)
static float *linha(const Busca *b, int m, int c) { // os juices do ponto c no mask m, ou NULL
    float *v = b->val[m]; int k = v ? ((const uint8_t *)v)[c] : SEM;
    return k == SEM ? NULL : v + CABECA + (size_t)k * (b->ne + 1);
}
static int abrir_mask(Busca *b, int m) { // só cabem os pontos que não pegam nada fora de m; o de partida, só no primeiro
    uint8_t pos[CABECA * 4]; int n = 0; memset(pos, SEM, sizeof pos);
    for (int k = 0; k < b->nc; k++) if (k == b->nc - 1 ? m == b->p->ja : !(b->pega[k] & ~m)) pos[k] = (uint8_t)n++;
    size_t t = CABECA + (size_t)n * (b->ne + 1);
    if (b->bloco_val[m]) memset(b->bloco_val[m], 0, t * sizeof(float));
    else if (!(b->bloco_val[m] = calloc(t, sizeof(float)))) { b->sem_memoria = 1; return 0; }
    b->val[m] = b->bloco_val[m];
    memcpy(b->val[m], pos, sizeof pos);
    return 1;
}
static float reta(P2 a, P2 b) { return dist_chao(a.x, a.y, b.x, b.y); }
static int ve(const Busca *b, P2 a, P2 d) { return chao_visao(b->c, a.x, a.y, d.x, d.y); }
static int saltos(const Pedido *p, float d) { return d >= LONGE / 2 ? SEM : d < 1 ? 1 : (int)fminf(SEM - 1, ceilf((d + 1.5f) / p->alcance)); } // quantos explosivos para andar d
static float dist_pt(const Busca *b, int i, int j, int *quina) { // corda do ponto i ao j; *quina = a primeira onde dobra, -1 = reta
    float m = LONGE; if (quina) *quina = -1;
    if (ve(b, b->v[i], b->v[j])) return reta(b->v[i], b->v[j]);
    for (int k = 0; k < b->nviz[i]; k++) { int c = b->viz[i * MAX_QUINA + k]; float d = reta(b->v[i], b->q[c]) + b->H[(size_t)j * b->nq + c]; if (d < m) { m = d; if (quina) *quina = c; } }
    return m;
}
static int novo_ponto(Busca *b, float x, float y) {
    if (b->np >= MAX_PT || !chao_livre(b->c, x, y)) return -1;
    b->v[b->np] = (P2){x, y}; b->cobre[b->np] = b->raspa[b->np] = 0;
    for (int j = 0; j < b->p->nr; j++) { float d = dist_chao(x, y, b->p->r[j].x, b->p->r[j].y); if (d <= b->p->raio) b->cobre[b->np] |= 1 << j; if (d <= b->p->raio * RASPAO) b->raspa[b->np] |= 1 << j; }
    return b->np++;
}
static void candidato(Busca *b, int i, int dono) { if (i >= 0 && b->nc < MAX_CAND - 1) { b->cand[b->nc] = i; b->dono[b->nc] = dono; b->pega[b->nc++] = b->cobre[i]; } }

static int preparar_busca(Busca *b, const Pedido *p, const Chao *c) {
    memset(b, 0, sizeof *b); b->p = p; b->c = c; b->ne = (p->max_exp > MAX_EXP ? MAX_EXP : p->max_exp) + FOLGA_EXP;
    float R = p->raio, passo = fmaxf(6, R / 5);
    for (int i = 0; i < p->nr; i++) {
        b->ini[i] = b->np; float X = p->r[i].x, Y = p->r[i].y;
        for (int l = -6; l <= 6; l++) for (int k = -6; k <= 6; k++) {
            float dx = (k + (l & 1) * .5f) * passo, dy = l * passo * .866f;
            if (hypotf(dx, dy) <= R && b->np - b->ini[i] < FINOS - 17) novo_ponto(b, X + dx, Y + dy * K_CHAO);
        }
        for (int k = 0; k < 16; k++) { // e a beirada
            int n = novo_ponto(b, X + .99f * R * cosf(k * .3927f), Y + .99f * R * K_CHAO * sinf(k * .3927f)); if (!(k & 1)) candidato(b, n, i);
        }
        candidato(b, novo_ponto(b, X, Y), i);
    }
    b->ini[p->nr] = b->np;
    for (int i = 0; i < p->nr; i++) for (int j = 0; j < i; j++) { // entre dois remnants vizinhos: um explosivo só pega os dois
        float x = (p->r[i].x + p->r[j].x) / 2, y = (p->r[i].y + p->r[j].y) / 2;
        if (dist_chao(x, y, p->r[i].x, p->r[i].y) <= R) candidato(b, novo_ponto(b, x, y), i);
    }
    float dx = p->det_x, dy = p->det_y;
    // Quinas das zonas mortas: o caminho mais curto só dobra nelas. Só interessam perto dos remnants; se houver pontos demais, espaça.
    float ax = dx, ay = dy, bx = dx, by = dy;
    for (int i = 0; i < p->nr; i++) { ax = fminf(ax, p->r[i].x); bx = fmaxf(bx, p->r[i].x); ay = fminf(ay, p->r[i].y); by = fmaxf(by, p->r[i].y); }
    int xa = (int)ax - 150 - c->x0, xb = (int)bx + 150 - c->x0, ya = (int)ay - 150 - c->y0, yb = (int)by + 150 - c->y0, sobra = 1;
    xa = xa < 3 ? 3 : xa; ya = ya < 3 ? 3 : ya; xb = xb > c->w - 3 ? c->w - 3 : xb; yb = yb > c->h - 3 ? c->h - 3 : yb;
    for (float esp = 6; sobra && esp < 90; esp *= 1.4f) {
        b->nq = 0; sobra = 0;
        for (int y = ya; y < yb && !sobra; y++) for (int x = xa; x < xb; x++) {
            if (!c->livre[(size_t)y * c->w + x]) continue;
            int t = 0;
            for (int j = -2; j <= 2; j++) for (int i = -2; i <= 2; i++) t += !c->livre[(size_t)(y + j) * c->w + x + i];
            if (t < 1 || t > 6) continue;
            float X = x + c->x0 + .5f, Y = y + c->y0 + .5f; int perto = 0;
            for (int k = b->nq - 1; k >= 0 && !perto; k--) perto = fabsf(b->q[k].x - X) < esp && fabsf(b->q[k].y - Y) < esp;
            if (perto) continue;
            if (b->nq == MAX_QUINA) { sobra = 1; break; }
            b->q[b->nq++] = (P2){X, Y};
        }
    }
    // A corda sai do chão aberto mais perto do ponto de partida.
    int det = -1;
    for (int r = 0; r < 26 && det < 0; r++) for (int k = 0; k < 16 && det < 0; k++) det = novo_ponto(b, dx + r * cosf(k * .3927f), dy + r * sinf(k * .3927f));
    if (det < 0) return 0;
    b->cand[b->nc] = det; b->dono[b->nc] = -1; b->pega[b->nc++] = 0;
    int n = b->nq; size_t nn = (size_t)n * n + 1;
    b->G = malloc(nn * sizeof(float)); b->pai = malloc(nn * sizeof *b->pai); b->H = malloc(((size_t)b->np * n + 1) * sizeof(float));
    b->viz = malloc((size_t)b->np * MAX_QUINA * sizeof(int)); b->nviz = calloc(b->np, sizeof(int));
    b->val = calloc((size_t)1 << p->nr, sizeof *b->val); b->bloco_val = calloc((size_t)1 << p->nr, sizeof *b->val); b->gasto = malloc(((size_t)b->nc << p->nr) + 1); b->alto = malloc(((size_t)1 << p->nr) * sizeof(float)); b->ganho = malloc(((size_t)1 << p->nr) * sizeof *b->ganho);
    float *a = malloc(nn * sizeof(float)); uint8_t *f = malloc(n + 1);
    int ok = a && f && b->G && b->pai && b->H && b->viz && b->nviz && b->val && b->bloco_val && b->gasto && b->alto && b->ganho;
    b->sem_memoria = !ok;
    if (ok) {
        for (int i = 0; i < n; i++) for (int j = 0; j <= i; j++) { float e = reta(b->q[i], b->q[j]); a[(size_t)i * n + j] = a[(size_t)j * n + i] = e < 450 && ve(b, b->q[i], b->q[j]) ? e : LONGE; }
        for (int s = 0; s < n; s++) { // de cada quina a todas as outras
            float *d = b->G + (size_t)s * n; int16_t *q = b->pai + (size_t)s * n;
            for (int i = 0; i < n; i++) { d[i] = LONGE; f[i] = 0; q[i] = -1; }
            d[s] = 0;
            for (;;) {
                int u = -1; float m = LONGE; for (int i = 0; i < n; i++) if (!f[i] && d[i] < m) { m = d[i]; u = i; }
                if (u < 0) break;
                f[u] = 1; const float *l = a + (size_t)u * n;
                for (int i = 0; i < n; i++) if (m + l[i] < d[i]) { d[i] = m + l[i]; q[i] = (int16_t)u; }
            }
        }
        for (int i = 0; i < b->np; i++) {
            float *h = b->H + (size_t)i * n; for (int k = 0; k < n; k++) h[k] = LONGE;
            for (int k = 0; k < n; k++) {
                float e = reta(b->v[i], b->q[k]);
                if (e > 450 || !ve(b, b->v[i], b->q[k])) continue;
                b->viz[i * MAX_QUINA + b->nviz[i]++] = k; const float *g = b->G + (size_t)k * n;
                for (int m = 0; m < n; m++) if (e + g[m] < h[m]) h[m] = e + g[m];
            }
        }
        for (int i = 0; i < b->nc; i++) for (int j = 0; j <= i; j++) b->salto[i][j] = b->salto[j][i] = (uint8_t)saltos(p, dist_pt(b, b->cand[i], b->cand[j], NULL));
    }
    free(a); free(f);
    return ok;
}
static void soltar_busca(Busca *b) { free(b->G); free(b->pai); free(b->H); free(b->viz); free(b->nviz); if (b->bloco_val) for (int m = 0; m < 1 << b->p->nr; m++) free(b->bloco_val[m]);
    free(b->val); free(b->bloco_val); free(b->gasto); free(b->alto); free(b->ganho); for (int i = 0; i <= MAX_REM; i++) for (int j = 0; j < MAX_REM; j++) { free(b->bloco[i][j]); free(b->lig[i][j]); } }
static int proximo_da_fila(const Busca *b, int m) { for (int i = 0; i < b->nf; i++) if (!(m >> b->fila[i] & 1)) return b->fila[i]; return -1; }
static float soma_ganho(const Busca *b, int m, int novo) { float s = 0; for (int i = 0; i < b->p->nr; i++) if (novo >> i & 1) s += b->ganho[m][i]; return s; }

// Pontos que servem de próxima parada depois de m. Fora os que não têm como: nenhum lugar pega aquele grupo sem o risco de estourar outro antes da hora.
static int abertos(const Busca *b, int m, int *pode) {
    int falta = proximo_da_fila(b, m), n = 0, visto[MAX_CAND], serve[MAX_CAND], nv = 0;
    for (int k = 0; k < b->nc - 1; k++) {
        int novo = b->pega[k] & ~m, x = m | novo, v = 0, o = 0;
        if (!(novo >> b->dono[k] & 1) || (falta >= 0 && !(novo >> falta & 1) && (novo & ~b->livre))) continue;
        if (b->raspa[b->cand[k]] & ~x) {
            while (v < nv && visto[v] != novo) v++;
            if (v == nv) {
                visto[nv] = novo; serve[nv++] = 0; while (!(novo >> o & 1)) o++;
                for (int j = b->ini[o]; j < b->ini[o + 1] && !serve[v]; j++) serve[v] = (b->cobre[j] & ~m) == novo && !(b->raspa[j] & ~x);
            }
            if (!serve[v]) continue;
        }
        pode[n++] = k;
    }
    return n;
}
static int trecho(Busca *b, int de, int para);
// Dá para ir do ponto a até o grupo novo sem que as ligações estourem algo fora de x? Só confere na partida e quando há fila: ali um trecho impossível condena todas as ordens.
static int passa(Busca *b, int a, int novo, int x) {
    int o = 0, de = a == b->nc - 1 ? 1 << b->p->nr : b->pega[a]; while (!(novo >> o & 1)) o++;
    for (int i = 0; i <= b->p->nr; i++) if (de >> i & 1 && i != o) {
        uint16_t *r = b->rastro[i][o]; int8_t *n = &b->nras[i][o];
        if (!*n) {
            if (!trecho(b, i, o)) return 1;
            int t = (i == b->p->nr ? 1 : b->ini[i + 1] - b->ini[i]) * (b->ini[o + 1] - b->ini[o]); const float *d = b->bloco[i][o]; const uint16_t *g = b->lig[i][o][0];
            for (int k = 0; k < 2 * t && *n >= 0; k++) if (d[k / 2] < LONGE) {
                int tem = 0, m = 0; for (int j = 0; j < *n && !tem; j++) tem = !(r[j] & ~g[k]);
                if (tem) continue;
                for (int j = 0; j < *n; j++) if (g[k] & ~r[j]) r[m++] = r[j];
                if (m == 24) *n = -1; else { r[m++] = g[k]; *n = (int8_t)m; }
            }
            if (!*n) { r[0] = 0xffff; *n = 1; } // nenhum caminho
        }
        if (*n < 0) return 1;
        for (int j = 0; j < *n; j++) if (!(r[j] & ~x)) return 1;
    }
    return 0;
}
// Há explosivos para passar pela fila em ordem, ignorando tudo o que estoura no caminho? Se nem assim, liberar Vestígio não ajuda.
static int fila_alcanca(const Busca *b) {
    int d[MAX_CAND], n[MAX_CAND];
    for (int k = 0; k < b->nc; k++) d[k] = k == b->nc - 1 ? 0 : SEM;
    for (int i = 0; i < b->nf; i++) {
        int q = b->fila[i], achou = 0;
        if (b->livre >> q & 1) continue; // este pode estourar fora da vez
        for (int k = 0; k < b->nc; k++) {
            n[k] = SEM;
            if (k < b->nc - 1 && b->pega[k] >> q & 1) for (int a = 0; a < b->nc; a++) if (d[a] + b->salto[a][k] < n[k]) n[k] = d[a] + b->salto[a][k];
            achou |= n[k] <= b->ne;
        }
        if (!achou) return 0;
        memcpy(d, n, b->nc * sizeof *d);
    }
    return 1;
}
// A fila inteira cabe? Só conta o mínimo de explosivos, sem juice: é bem mais leve do que resolver.
// Devolve 0 ou os remnants pegos quando ela coube: a máscara de menor número, então sem nenhum que dê para tirar.
static int fila_cabe(Busca *b) {
    int M = 1 << b->p->nr, nc = b->nc, todos = 0; memset(b->gasto, SEM, (size_t)nc * M);
    for (int i = 0; i < b->nf; i++) todos |= 1 << b->fila[i];
    b->gasto[(size_t)b->p->ja * nc + nc - 1] = 0;
    for (int m = b->p->ja; m < M; m++) {
        const uint8_t *A = b->gasto + (size_t)m * nc; int pode[MAX_CAND], n = -1;
        for (int a = 0; a < nc; a++) if (A[a] <= b->ne) {
            if ((m & todos) == todos) return m;
            if (n < 0) n = abertos(b, m, pode);
            for (int i = 0; i < n; i++) { int k = pode[i], u = A[a] + b->salto[a][k]; uint8_t *B = &b->gasto[(size_t)(m | b->pega[k]) * nc + k]; if (u <= b->ne && u < *B && passa(b, a, b->pega[k] & ~m, m | b->pega[k])) *B = (uint8_t)u; }
        }
    }
    return 0;
}
__attribute__((optimize("O3"))) static void somar(const float *restrict A, float *restrict B, float g, int n) { // sem desvios, para o compilador vetorizar
    for (int u = 0; u < n; u++) { float v = A[u] > 0 ? A[u] + g : 0; B[u] = v > B[u] ? v : B[u]; }
}
// Programação dinâmica: melhor juice para cada (remnants já pegos, onde parou, explosivos gastos). Devolve 0 se faltou memória.
static int resolver(Busca *b) {
    int M = 1 << b->p->nr;
    memset(b->val, 0, M * sizeof *b->val); memset(b->alto, 0, M * sizeof(float));
    if (!abrir_mask(b, b->p->ja)) return 0;
    linha(b, b->p->ja, b->nc - 1)[0] = 1;
    for (int m = 0; m < M; m++) if (b->val[m]) {
        int pode[MAX_CAND], n = abertos(b, m, pode); float g[MAX_CAND];
        for (int i = 0; i < n; i++) g[i] = soma_ganho(b, m, b->pega[pode[i]] & ~m);
        for (int a = 0; a < b->nc; a++) {
            const float *A = linha(b, m, a); int u0 = 0;
            if (!A) continue;
            while (u0 <= b->ne && A[u0] <= 0) u0++;
            for (int u = u0; u <= b->ne; u++) b->alto[m] = fmaxf(b->alto[m], A[u]);
            for (int i = 0; i < n; i++) {
                int k = pode[i], h = b->salto[a][k], x = m | b->pega[k];
                if (u0 + h > b->ne || ((a == b->nc - 1 || proximo_da_fila(b, m) >= 0) && !passa(b, a, b->pega[k] & ~m, x))) continue;
                if (!b->val[x] && !abrir_mask(b, x)) return 0;
                somar(A + u0, linha(b, x, k) + u0 + h, g[i], b->ne + 1 - u0 - h);
            }
        }
    }
    return 1;
}
// Refaz o caminho de trás para a frente. seq = pontos na ordem; devolve quantos.
static int voltar(const Busca *b, int m, int c, int u, int *seq) {
    int n = 0, inv[MAX_REM];
    while (c != b->nc - 1 && n < MAX_REM) {
        inv[n++] = c; float v = linha(b, m, c)[u]; int achou = 0, poss = b->pega[c] & m & ~(1 << b->dono[c]);
        for (int s = poss;; s = (s - 1) & poss) { // o que ele pegou de novo = o dono e talvez vizinhos
            int novo = s | 1 << b->dono[c], m0 = m & ~novo;
            if ((b->pega[c] & ~m0) == novo) {
                int falta = proximo_da_fila(b, m0);
                if (b->val[m0] && (falta < 0 || novo >> falta & 1)) for (int a = 0; a < b->nc && !achou; a++) {
                    int h = b->salto[a][c]; const float *A = h > u ? NULL : linha(b, m0, a);
                    if (!A) continue;
                    float w = A[u - h];
                    if (w > 0 && fabsf(w + soma_ganho(b, m0, novo) - v) < 1e-3f) { achou = 1; m = m0; c = a; u -= h; }
                }
            }
            if (achou || !s) break;
        }
        if (!achou) return 0;
    }
    for (int i = 0; i < n; i++) seq[i] = inv[n - 1 - i];
    return n;
}
static int caminho(const Busca *b, int a, int c, P2 *cam, float *L) { // a corda do ponto a ao c, com as dobras; devolve quantos vértices
    int k = 0, q; *L = dist_pt(b, a, c, &q); cam[k++] = b->v[a];
    if (q >= 0) { // última quina antes do ponto, e daí para trás até a primeira
        int fim = -1, inv[64], m = 0; float melhor = LONGE;
        for (int x = 0; x < b->nviz[c]; x++) { int z = b->viz[c * MAX_QUINA + x]; float d = b->G[(size_t)q * b->nq + z] + reta(b->q[z], b->v[c]); if (d < melhor) { melhor = d; fim = z; } }
        for (int z = fim; z >= 0 && m < 64; z = b->pai[(size_t)q * b->nq + z]) inv[m++] = z;
        while (m) cam[k++] = b->q[inv[--m]];
    }
    cam[k++] = b->v[c];
    return k;
}
// Onde cai o explosivo e (de h) do trecho. Esticada: cada um no limite da corda, como no jogo ao apontar longe, e a sobra no último. igual = divide por igual.
static P2 lugar(const Pedido *p, const P2 *cam, int k, float L, int e, int h, int igual) {
    float onde = e >= h ? L : igual ? L * e / h : fminf(e * p->alcance, L);
    for (int j = 1; j < k; j++) { float d = reta(cam[j - 1], cam[j]); if (onde <= d || j == k - 1) { float t = d > 0 ? fminf(onde / d, 1) : 0; return (P2){cam[j - 1].x + (cam[j].x - cam[j - 1].x) * t, cam[j - 1].y + (cam[j].y - cam[j - 1].y) * t}; } onde -= d; }
    return cam[k - 1];
}
static int perto_de(const Pedido *p, P2 x, float r) { int m = 0; for (int z = 0; z < p->nr; z++) if (dist_chao(x.x, x.y, p->r[z].x, p->r[z].y) <= r) m |= 1 << z; return m; }
// Mesma ordem de remnants, mas cada explosivo no melhor ponto: o que gasta menos explosivos no total e, empatado, menos corda.
// Quase nunca é em cima do remnant: é na beirada do alcance, já a caminho do próximo.
#define EXP 1e5f // no custo, um explosivo pesa mais do que qualquer corda
static int trecho(Busca *b, int de, int para) { // de = remnant, ou nr para a partida
    const Pedido *p = b->p; int det = b->cand[b->nc - 1], i0 = de == p->nr ? det : b->ini[de], ni = de == p->nr ? 1 : b->ini[de + 1] - i0, j0 = b->ini[para], nj = b->ini[para + 1] - j0;
    if (b->bloco[de][para]) return 1;
    float *d = malloc(((size_t)ni * nj + 1) * sizeof *d); uint16_t (*g)[2] = calloc((size_t)ni * nj + 1, sizeof *g);
    if (!d || !g) { free(d); free(g); b->sem_memoria = 1; return 0; }
    for (int i = 0; i < ni; i++) for (int j = 0; j < nj; j++) {
        P2 cam[72]; float L; int k = caminho(b, i0 + i, j0 + j, cam, &L), h = saltos(p, L), n = i * nj + j;
        d[n] = L < LONGE / 2 ? EXP * h + L : LONGE;
        for (int e = 1; e < h && h < SEM; e++) for (int u = 0; u < 2; u++) g[n][u] |= (uint16_t)perto_de(p, lugar(p, cam, k, L, e, h, u), p->raio * RASPAO);
    }
    b->bloco[de][para] = d; b->lig[de][para] = g;
    return 1;
}
__attribute__((optimize("O3"))) static void menor_custo(float *restrict B, int *restrict veio, const float *restrict d, const uint16_t (*restrict g)[2], float A, int k, int fora, int n) { // sem desvios, como em somar
    for (int j = 0; j < n; j++) { float c = A + d[j]; int troca = (c < B[j]) & (!(g[j][0] & fora) | !(g[j][1] & fora)); B[j] = troca ? c : B[j]; veio[j] = troca ? k : veio[j]; }
}
static int refinar(Busca *b, const int *grupo, int n, int *pt, int limite) { // devolve quantos explosivos, SEM = não dá ou passa do limite
    float custo[2][FINOS]; int veio[MAX_REM][FINOS]; int vis = b->p->ja, ant = b->p->nr, na = 1;
    custo[0][0] = 0;
    for (int i = 0; i < n; i++) {
        int o = 0, fora = ~vis & ~grupo[i]; while (!(grupo[i] >> o & 1)) o++; // fora = o que ainda não pode estourar
        int nj = b->ini[o + 1] - b->ini[o]; float *A = custo[i & 1], *B = custo[~i & 1];
        if (!trecho(b, ant, o)) return SEM;
        const float *d = b->bloco[ant][o]; uint16_t (*g)[2] = b->lig[ant][o];
        float menor = LONGE;
        for (int j = 0; j < nj; j++) B[j] = LONGE;
        for (int k = 0; k < na; k++) if (A[k] < LONGE) menor_custo(B, veio[i], d + k * nj, (const uint16_t (*)[2])g + k * nj, A[k], k, fora, nj);
        for (int j = 0; j < nj; j++) { if ((b->cobre[b->ini[o] + j] & ~vis) != grupo[i] || (b->raspa[b->ini[o] + j] & fora)) B[j] = LONGE; menor = fminf(menor, B[j]); }
        if (menor >= (limite + 1) * EXP) return SEM; // já estourou: o resto só soma
        vis |= grupo[i]; ant = o; na = nj;
    }
    int m = 0; const float *A = custo[n & 1]; for (int j = 1; j < na; j++) if (A[j] < A[m]) m = j;
    if (na < 1 || A[m] >= LONGE) return SEM;
    int total = (int)(A[m] / EXP);
    for (int i = n - 1; i >= 0; i--) { int o = 0; while (!(grupo[i] >> o & 1)) o++; pt[i] = b->ini[o] + m; m = veio[i][m]; }
    return total;
}
static float tracar(const Busca *b, const int *pt, const int *grupo, int n, Rota *r) { // explosivos e linhas; devolve o comprimento, ou -1 se pode estourar algo fora de hora
    const Pedido *p = b->p; int a = b->cand[b->nc - 1], vis = p->ja; float total = 0;
    memset(r, 0, sizeof *r); r->l[r->nl++] = (PontoRota){b->v[a].x, b->v[a].y, 0};
    for (int i = 0; i < n; i++) {
        P2 cam[72]; float L; int k = caminho(b, a, pt[i], cam, &L), h = saltos(p, L), fora = ~vis & ~grupo[i], u = 0;
        if (h >= SEM || r->ne + h > MAX_EXP || (b->raspa[pt[i]] & fora)) return -1;
        for (; u < 2; u++) { int g = 0; for (int e = 1; e < h; e++) g |= perto_de(p, lugar(p, cam, k, L, e, h, u), p->raio * RASPAO); if (!(g & fora)) break; }
        if (u == 2) return -1;
        for (int e = 1; e <= h; e++) {
            P2 x = lugar(p, cam, k, L, e, h, u); int g = (e == h ? grupo[i] : perto_de(p, x, p->raio)) & ~vis; // uma ligação pode adiantar o alvo dela
            vis |= g; r->e[r->ne++] = (Explosivo){x.x, x.y, g};
        }
        for (int j = 1; j < k; j++) if (r->nl < 512) r->l[r->nl++] = (PontoRota){cam[j].x, cam[j].y, i};
        for (int j = 0; j < p->nr; j++) if (grupo[i] >> j & 1) r->ordem[j] = i + 1;
        total += L; a = pt[i];
    }
    r->nrem = n;
    return total;
}
typedef struct { float nota; int m, c, u; } Fim;
static int cmp_fim(const void *a, const void *b) { // da maior nota para a menor; empate tem ordem certa, para dar para retomar de onde parou
    const Fim *x = a, *y = b;
    return x->nota != y->nota ? (x->nota < y->nota ? 1 : -1) : x->m != y->m ? x->m - y->m : x->c != y->c ? x->c - y->c : x->u - y->u;
}

// Com as runas que estão em p->r agora. saida = a de maior juice; farta = a de maior volume entre as que ficam a menos de QUASE dela.
static int buscar_rota(Busca *b, const Pedido *p, Rota *saida, Rota *farta) {
    int ok = 0, limite = p->max_exp > MAX_EXP ? MAX_EXP : p->max_exp;
    memset(saida, 0, sizeof *saida); memset(farta, 0, sizeof *farta);
    b->nf = b->livre = 0;
    for (int m = 0; m < 1 << p->nr; m++) for (int i = 0; i < p->nr; i++) b->ganho[m][i] = m >> i & 1 ? 0 : loot(p, i, m);
    // Primeiro uma busca grossa com alguns explosivos a mais do que existem; depois cada boa ordem é refeita ponto a ponto, e vale a que couber.
    if (p->rush) { // as recompensas do filtro para cima, da mais cara para a mais barata; a que não couber fica de fora da fila
        int o[MAX_REM], n = 0;
        for (int i = 0; i < p->nr; i++) if (obrigatorio(p, i) && !(p->ja >> i & 1)) o[n++] = i;
        for (int i = 1; i < n; i++) for (int j = i; j > 0 && premio(p, o[j]) > premio(p, o[j - 1]); j--) { int t = o[j]; o[j] = o[j - 1]; o[j - 1] = t; }
        for (int i = 0; i < n; i++) {
            b->fila[b->nf++] = o[i];
            if (!fila_alcanca(b)) { b->nf--; continue; }
            if (fila_cabe(b)) continue;
            // Pode haver um Vestígio no meio do caminho, que estoura antes queira ou não: tenta com os de fora da fila liberados e
            // fica só com os que o caminho achado usou.
            int antes = b->livre, todos = 0; for (int k = 0; k < b->nf; k++) todos |= 1 << b->fila[k];
            b->livre = antes | (((1 << p->nr) - 1) & ~todos);
            int usou = fila_cabe(b);
            b->livre = antes | (usou & ~todos & ~p->ja);
            if (!usou) b->nf--;
        }
    }
    enum { LOTE = 1 << 19 }; // os finais são milhões quando há muitos explosivos: olha os melhores e só busca mais se nenhum servir
    int M = 1 << p->nr; float *gar = malloc(M * sizeof(float)), *alto = b->alto;
    Fim *f = malloc(LOTE * sizeof *f); Rota *r = malloc(sizeof *r); uint32_t *ja = calloc(1 << 16, 4);
    if (!gar || !f || !r || !ja) b->sem_memoria = 1;
    else for (; !ok; b->nf--) {
        int todos = 0, valem = (1 << p->nr) - 1; float gmax = 0, jmax = 0, piso = 0;
        if (!resolver(b)) break;
        memset(ja, 0, 4 << 16);
        for (int i = 0; i < b->nf; i++) todos |= 1 << b->fila[i];
        for (int m = 1; m < M; m++) {
            gar[m] = 0; for (int i = 0; i < p->nr; i++) if (m >> i & 1 && obrigatorio(p, i)) gar[m] += premio(p, i);
            if ((m & todos) != todos || m == p->ja) alto[m] = 0;
            if (alto[m] >= 1) { jmax = fmaxf(jmax, alto[m] - 1); gmax = fmaxf(gmax, gar[m]); }
        }
        #define NOTA(m, v) ((gmax > 0 ? 10000 * gar[m] / gmax : 0) + 2 * (((m) & valem) == valem) + (jmax > 0 ? ((v) - 1) / jmax : 0)) // primeiro os obrigatórios (os que somam mais), depois levar todos os altares, depois o juice
        for (int m = 1; m < M; m++) if (alto[m] >= 1) piso = fmaxf(piso, NOTA(m, alto[m]));
        piso -= QUASE + .01f; // quase sempre a rota sai daqui; abaixo disso, só se nada servir
        float topo = 0, curto = LONGE, cheio = -1, curtof = LONGE; int tentou = 0, mais = 1; Fim ate = {LONGE, 0, 0, 0};
        while (mais) {
        size_t nf = 0; Fim corte = {-1, 0, 0, 0}; float piso_foi = piso; mais = piso > 0;
        for (int m = 1; m < M; m++) if (alto[m] >= 1 && NOTA(m, alto[m]) >= piso) for (int k = 0; k < b->nc - 1; k++) {
            const float *l = linha(b, m, k);
            if (l) for (int u = 1; u <= b->ne; u++) if (l[u] >= 1) {
                Fim x = {NOTA(m, l[u]), m, k, u};
                if (x.nota < piso) continue;
                if (cmp_fim(&x, &ate) <= 0) continue; // já olhado
                if (mais && cmp_fim(&x, &corte) >= 0) continue;
                if (nf == LOTE) { qsort(f, nf, sizeof *f, cmp_fim); nf /= 2; corte = f[nf]; mais = 1; if (cmp_fim(&x, &corte) >= 0) continue; }
                f[nf++] = x;
            }
        }
        #undef NOTA
        if (!nf) { if (ok || piso_foi <= 0) break; piso = 0; continue; }
        qsort(f, nf, sizeof *f, cmp_fim); ate = f[nf - 1];
        for (size_t i = 0; i < nf; i++) { // saida: até 2% do topo, a que gasta menos explosivos, depois a mais curta
            int seq[MAX_REM], g[MAX_REM], pt[MAX_REM], n, vis = p->ja; uint32_t h = 2166136261u;
            if (ok && f[i].nota < topo - QUASE) { mais = 0; break; }
            if (tentou > 6000 && f[i].u > limite) continue; // chega de tentar encaixar: só o que já cabe sem ajuste
            if (!(n = voltar(b, f[i].m, f[i].c, f[i].u, seq))) continue;
            for (int k = 0; k < n; k++) { g[k] = b->pega[seq[k]] & ~vis; vis |= g[k]; h = (h ^ (uint32_t)g[k]) * 16777619u; }
            h |= 1; uint32_t x = h >> 15; int achou = 0; // cada ordem uma vez só
            for (int k = 0; k < 64 && !achou; k++) { uint32_t *z = &ja[(x + k) & 65535]; if (*z == h) achou = 1; else if (!*z) { *z = h; break; } }
            if (achou) continue;
            float vol = 0; for (int k = 0, v = p->ja; k < n; v |= g[k++]) for (int z = 0; z < p->nr; z++) if (g[k] >> z & 1) vol += volume(p, z, v);
            int perto = !ok || f[i].nota >= topo - .02f;
            if (!perto && vol < cheio - .5f) continue; // nem compensa encaixar
            tentou++;
            float L = refinar(b, g, n, pt, limite) <= limite ? tracar(b, pt, g, n, r) : -1;
            if (L < 0 && f[i].u <= limite) { for (int k = 0; k < n; k++) pt[k] = b->cand[seq[k]]; L = tracar(b, pt, g, n, r); }
            if (L < 0 || r->ne > limite) continue;
            if (!ok) { ok = 1; topo = f[i].nota; }
            L += 1000 * r->ne;
            if (perto && L < curto - 1) { curto = L; *saida = *r; }
            if (vol > cheio + .5f || (vol > cheio - .5f && L < curtof - 1)) { if (vol > cheio) cheio = vol; curtof = L; *farta = *r; }
        }
        piso = ok ? topo - QUASE - .001f : 0;
        if (nf < LOTE / 2 && piso_foi <= piso) break; // não sobrou nada que interesse
        }
        if (!b->nf) break;
    }
    free(ja); free(r); free(gar); free(f);
    return ok;
}
static void usar(Pedido *p, int i, int k) {
    const Opcao *o = &p->op[i][k]; Remanescente *r = &p->r[i];
    p->usa[i] = k; r->n = o->n; r->valor = o->valor; memcpy(r->runa, o->runa, sizeof r->runa); memcpy(r->ouro, o->ouro, sizeof r->ouro);
}
static void pontuar(const Pedido *p, const Rota *r, float *gar, float *soma) { // a rota com as linhas atuais: cada um herda só do que estourou antes
    int vis = p->ja; *gar = *soma = 0;
    for (int o = 1; o <= r->nrem; o++) {
        int g = 0;
        for (int i = 0; i < p->nr; i++) if (r->ordem[i] == o) { g |= 1 << i; *soma += loot(p, i, vis); if (obrigatorio(p, i)) *gar += premio(p, i); }
        vis |= g;
    }
}
static float volume_da(const Pedido *p, const Rota *r) {
    int vis = p->ja; float s = 0;
    for (int o = 1; o <= r->nrem; o++) { int g = 0; for (int i = 0; i < p->nr; i++) if (r->ordem[i] == o) { g |= 1 << i; s += volume(p, i, vis); } vis |= g; }
    return s;
}
static float promessa(const Pedido *p, int i, int antes) { // quanto a linha promete a quem ainda não tem lugar na rota: o loot dela e o que propaga
    float s = loot(p, i, antes); for (int k = 0; k < p->r[i].n; k++) if (p->r[i].ouro[k] && p->r[i].runa[k] >= 0) s += 20 * p->peso[p->r[i].runa[k]];
    return s + (obrigatorio(p, i) ? 1e4f * (1 + p->r[i].valor) : 0);
}
static float depois_na_rota(const Pedido *p, const Rota *r, int i) { // runas dos que estouram depois dele
    float s = 0;
    for (int j = 0; j < p->nr; j++) if (r->ordem[j] > r->ordem[i]) s += base_remanescente(p->r[j].n);
    return s;
}
static int linha_c(const Pedido *p, int i, int antes, float depois) { // a mesma conta do painel
    uint8_t at[N_RUNAS] = {0}; Cota q[MAX_LINHAS]; float nota[MAX_LINHAS];
    for (int j = 0; j < p->nr; j++) if (antes >> j & 1) for (int k = 0; k < p->r[j].n; k++) if (p->r[j].ouro[k] && p->r[j].runa[k] >= 0) at[p->r[j].runa[k]] = 1;
    for (int l = 0; l < p->nop[i]; l++) {
        const Opcao *o = &p->op[i][l];
        q[l].valor = o->valor * p->chaos_div;
        q[l].vant = vantagem(p->chaos, o->n, o->runa, o->ouro, at, base_remanescente(o->n), depois, &q[l].topo);
        q[l].desempate = 0; for (int k = 0; k < o->n; k++) if (o->runa[k] >= 0 && !at[o->runa[k]]) q[l].desempate += p->peso[o->runa[k]];
    }
    int m = escolher_cota(p->nop[i], q, p->filtro * p->chaos_div, p->era[i], nota);
    return m < 0 ? p->usa[i] : m;
}
static void melhores_linhas(Pedido *p, const Rota *r, float *g, float *s) { // a linha de cada remnant destravado, para esta ordem
    for (int mudou = 1, z = 0; mudou && z < 6; z++) {
        int vis = p->ja; mudou = 0;
        for (int o = 1; o <= r->nrem + 1; o++) { // nrem + 1 = os que ficaram fora da rota
            int grupo = 0;
            for (int i = 0; i < p->nr; i++) {
                if (r->ordem[i] != (o > r->nrem ? 0 : o)) continue;
                grupo |= 1 << i;
                if (p->nop[i] < 2 || p->ja >> i & 1) continue;
                int k = linha_c(p, i, vis, o <= r->nrem ? depois_na_rota(p, r, i) : p->r[i].n >= 7 ? 0 : RUNAS_DEPOIS);
                if (k != p->usa[i]) { usar(p, i, k); mudou = 1; }
            }
            vis |= grupo;
        }
    }
    pontuar(p, r, g, s);
}
// Escolhe também a linha de cada remnant destravado: rota, linhas para aquela ordem, rota de novo... até nada mudar. Cada começo pode
// parar numa solução diferente, então são três: o que está gravado, a recompensa mais cara e as melhores runas. No fim, entre as que
// levam todos os altares (se alguma leva) e chegam a menos de QUASE do maior juice, fica a de maior volume.
typedef struct { Rota r; int usa[MAX_REM], n; float g, s, v; } Achada;
static int calcular_rota(Pedido *p, const Chao *c, Rota *saida) { // -1 = faltou memória, 0 = não há rota
    enum { COMECOS = 3, VOLTAS = 5 };
    memset(saida, 0, sizeof *saida);
    if (p->nr < 1 || p->nr > MAX_REM) return 0;
    Busca *b = calloc(1, sizeof *b); Achada *a = malloc(COMECOS * VOLTAS * 3 * sizeof *a); int na = 0, livre = 0, feito[COMECOS * VOLTAS][MAX_REM], nf = 0, e = -1;
    if (b && a && preparar_busca(b, p, c) && b->nc > 1) {
        for (int i = 0; i < p->nr; i++) {
            livre |= p->nop[i] > 1 && !(p->ja >> i & 1);
            if (p->era[i] < 0 && p->ja >> i & 1) { // sem escolha e já dentro de um explosivo posto: a linha que mais promete
                int k = 0; float m = -1e9f; for (int q = 0; q < p->nop[i]; q++) { usar(p, i, q); float v = promessa(p, i, 0); if (v > m) { m = v; k = q; } }
                usar(p, i, k);
            }
        }
        for (int x = 0; x < (livre ? COMECOS : 1); x++) {
            for (int i = 0; i < p->nr; i++) if (p->nop[i] > 1 && !(p->ja >> i & 1)) {
                int k = p->era[i]; float m = -1e9f;
                if (x || k < 0) for (int q = 0; q < p->nop[i]; q++) { usar(p, i, q); float v = x == 1 ? p->r[i].valor : promessa(p, i, 0); if (v > m) { m = v; k = q; } }
                usar(p, i, k);
            }
            for (int v = 0; v < VOLTAS; v++) {
                int rep = 0; for (int q = 0; q < nf && !rep; q++) rep = !memcmp(feito[q], p->usa, p->nr * sizeof(int));
                if (rep) break;
                int *antes = feito[nf++]; memcpy(antes, p->usa, p->nr * sizeof(int));
                Achada *t = &a[na];
                if (!buscar_rota(b, p, &t[0].r, &t[1].r)) break;
                for (int q = 0; q < 2; q++) { // 0 = como estava; 1 = a farta; cada uma com as linhas que a ordem dela pede
                    for (int i = 0; i < p->nr; i++) if (p->nop[i]) usar(p, i, antes[i]);
                    melhores_linhas(p, &t[q].r, &t[q].g, &t[q].s);
                    t[q].v = volume_da(p, &t[q].r); t[q].n = 1; for (int i = 0; i < p->nr; i++) if (!t[q].r.ordem[i] && !(p->ja >> i & 1)) t[q].n = 0;
                    memcpy(t[q].usa, p->usa, sizeof t[q].usa); na++;
                }
            }
        }
        float G = -1, S = -1; int N = 0;
        for (int i = 0; i < na; i++) G = fmaxf(G, a[i].g);
        for (int i = 0; i < na; i++) if (a[i].g > G - 1e-4f && a[i].n > N) N = a[i].n;
        for (int i = 0; i < na; i++) if (a[i].g > G - 1e-4f && a[i].n == N) S = fmaxf(S, a[i].s);
        for (int i = 0; i < na; i++) if (a[i].g > G - 1e-4f && a[i].n == N && a[i].s >= S * (1 - QUASE) - .01f && (e < 0 || a[i].v > a[e].v + .5f || (a[i].v > a[e].v - .5f && a[i].s > a[e].s + .01f))) e = i;
        if (e >= 0) {
            *saida = a[e].r; S = a[e].s;
            for (int i = 0; i < p->nr; i++) if (p->nop[i]) usar(p, i, a[e].usa[i]);
            saida->garantido = G; saida->juice = S;
        }
    }
    int cheia = !a || !b || b->sem_memoria; // o que já foi achado antes de faltar memória continua valendo
    free(a); if (b) { soltar_busca(b); free(b); }
    return e >= 0 ? 1 : cheia ? -1 : 0;
}
