// Leitor do painel "Runeshape Combinations" e decisão. Sem Windows aqui, para dar para testar em qualquer lugar.
#ifndef NUCLEO_H
#define NUCLEO_H
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#ifdef __AVX2__
#include "vetor.h"
#endif /* __AVX2__ */
#include "icone_liq.h"
#include "icone.h"
#include "modelos.h" // N_RUNAS, LADO, nome_runa[], modelo[][LADO*LADO*3]

enum { MAX_CASAS = 10, MAX_LINHAS = 14 };
enum { SEMPRE, OTIMA, BOA, NORMAL, INDESEJADA, BANIDA, N_CATEGORIAS }; // níveis 6, 5, 4, 3, 2 e 1

typedef struct { int n, y; int runa[MAX_CASAS]; int ouro[MAX_CASAS]; } Linha; // runa -1 = não reconhecida
typedef struct { int n; float lado; float x0; Linha l[MAX_LINHAS]; } Painel;       // lado 0 = tamanho ainda desconhecido
typedef struct { const uint8_t *px; int w, h, passo; } Imagem;                      // BGRX

// ---------- leitura ----------
static uint32_t *integral; static int int_w, int_h;

static int montar_integral(const Imagem *im) { // soma do canal mais escuro: separa bem marrom, azul e dourado do pergaminho
    if (int_w != im->w || int_h != im->h) {
        free(integral);
        integral = calloc((size_t)(im->w + 1) * (im->h + 1), 4);
        int_w = im->w; int_h = im->h;
    }
    if (!integral) { int_w = int_h = 0; return 0; } // sem memória: nada lido agora, tenta na próxima
    for (int y = 0; y < im->h; y++) {
        const uint8_t *p = im->px + (size_t)y * im->passo;
        uint32_t soma = 0, *a = integral + (size_t)y * (im->w + 1), *b = a + im->w + 1;
#ifndef __AVX2__
        for (int x = 0; x < im->w; x++, p += 4) {
#else /* __AVX2__ */
        int x = 0; __m256i t = _mm256_setzero_si256();
        for (; x + 8 <= im->w; x += 8, p += 32) { // oito colunas por vez
            __m256i v = _mm256_loadu_si256((const __m256i *)p); v = _mm256_and_si256(_mm256_min_epu8(_mm256_min_epu8(v, _mm256_srli_epi32(v, 8)), _mm256_srli_epi32(v, 16)), _mm256_set1_epi32(255));
            v = _mm256_add_epi32(v, _mm256_slli_si256(v, 4)); v = _mm256_add_epi32(v, _mm256_slli_si256(v, 8)); v = _mm256_add_epi32(v, _mm256_permute2x128_si256(_mm256_shuffle_epi32(v, 255), v, 0x08));
            v = _mm256_add_epi32(v, t); t = _mm256_permutevar8x32_epi32(v, _mm256_set1_epi32(7));
            _mm256_storeu_si256((__m256i *)(b + x + 1), _mm256_add_epi32(v, _mm256_loadu_si256((const __m256i *)(a + x + 1))));
        }
        soma = (uint32_t)_mm256_extract_epi32(t, 0);
        for (; x < im->w; x++, p += 4) {
#endif /* __AVX2__ */
            uint8_t v = p[0] < p[1] ? p[0] : p[1];
            soma += v < p[2] ? v : p[2];
            b[x + 1] = a[x + 1] + soma;
        }
    }
    return 1;
}

static inline float caixa_int(int x, int y, int x2, int y2) {
    int W = int_w + 1;
    return (float)(uint32_t)(integral[y2 * W + x2] - integral[y * W + x2] - integral[y2 * W + x] + integral[y * W + x]);
}

// Quanto a borda é mais escura que o pergaminho logo dentro dela, no segundo lado menos contrastado
// (o realce do mouse pode apagar um). Casa de runa: 40+. Fundo: perto de 0.
static float borda(float fx, float fy, float t) {
    int x = (int)(fx + .5f), y = (int)(fy + .5f), x2 = (int)(fx + t + .5f), y2 = (int)(fy + t + .5f);
    if (x < 0 || y < 0 || x2 > int_w || y2 > int_h) return -99;
    int a = (int)(t * .04f + .5f), b = (int)(t * .08f + .5f), c = (int)(t * .14f + .5f);
    if (a < 1) a = 1;
    if (b <= a) b = a + 1;
    if (c <= b) c = b + 1;
    float fora = 1.f / (a * (y2 - y)), dentro = 1.f / ((c - b) * (y2 - y - 2 * c)), d[4];
    d[0] = caixa_int(x + b, y + c, x + c, y2 - c) * dentro - caixa_int(x, y, x + a, y2) * fora;
    d[1] = caixa_int(x2 - c, y + c, x2 - b, y2 - c) * dentro - caixa_int(x2 - a, y, x2, y2) * fora;
    if (d[0] < 12 && d[1] < 12) return 0;
    fora = 1.f / (a * (x2 - x)); dentro = 1.f / ((c - b) * (x2 - x - 2 * c));
    d[2] = caixa_int(x + c, y + b, x2 - c, y + c) * dentro - caixa_int(x, y, x2, y + a) * fora;
    d[3] = caixa_int(x + c, y2 - c, x2 - c, y2 - b) * dentro - caixa_int(x, y2 - a, x2, y2) * fora;
    float menor = 1e9f, segundo = 1e9f;
    for (int i = 0; i < 4; i++) {
        if (d[i] < menor) { segundo = menor; menor = d[i]; }
        else if (d[i] < segundo) segundo = d[i];
    }
    return menor > segundo - 25 ? menor : segundo - 25;
}
#ifdef __AVX2__
// Oito lugares seguidos: 0 = em nenhum a borda chega a CORTE. Precisa de três lados com contraste.
static inline vi v_caixa(const uint32_t *p, int x, int y, int x2, int y2) { int W = int_w + 1; return v_ler(p + y2 * W + x2) - v_ler(p + y * W + x2) - v_ler(p + y2 * W + x) + v_ler(p + y * W + x); }
static int borda8(int x, int y, float t) {
    int l = (int)(x + t + .5f) - x, h = (int)(y + t + .5f) - y, a = (int)(t * .04f + .5f), b = (int)(t * .08f + .5f), c = (int)(t * .14f + .5f);
    if (a < 1) a = 1;
    if (b <= a) b = a + 1;
    if (c <= b) c = b + 1;
    if (y + h > int_h) return 0;
    const uint32_t *p = integral + (size_t)y * (int_w + 1) + x; float fora = 1.f / (a * h), dentro = 1.f / ((c - b) * (h - 2 * c)); vf lim = {0}; lim += 27.9f;
    vi n = (v_f(v_caixa(p, b, c, c, h - c)) * dentro - v_f(v_caixa(p, 0, 0, a, h)) * fora < lim) + (v_f(v_caixa(p, l - c, c, l - b, h - c)) * dentro - v_f(v_caixa(p, l - a, 0, l, h)) * fora < lim);
    if (v_bits(n < -1) == 255) return 0;
    fora = 1.f / (a * l); dentro = 1.f / ((c - b) * (l - 2 * c));
    n += (v_f(v_caixa(p, c, b, l - c, c)) * dentro - v_f(v_caixa(p, 0, 0, l, a)) * fora < lim) + (v_f(v_caixa(p, c, h - c, l - c, h - b)) * dentro - v_f(v_caixa(p, 0, h - a, l, h)) * fora < lim);
    return v_bits(n < -1) != 255;
}
#endif /* __AVX2__ */
#define PASSO 1.2f    // distância entre casas, em lados
#define CORTE 28.f

static float nota_fileira(float x, float y, float t) { // soma das casas seguidas a partir de x
    float s = 0;
    for (int k = 0; k < MAX_CASAS; k++) {
        float d = borda(x + k * PASSO * t, y, t);
        if (d < CORTE) break;
        s += d;
    }
    return s;
}

// Moldura dourada por fora, dos dois lados da casa. Duas medidas, basta uma:
// no lugar exato, qualquer cor com pouco azul (pega também o dourado avermelhado);
// com um ou dois pixels de folga, só dourado puro, senão a borda marrom das casas comuns enganaria.
static int eh_ouro(const Imagem *im, float fx, float fy, float t) {
    int larg = (int)(t * .08f + .5f), pior[2] = {100, 100}, soma[2] = {0, 0};
    for (int lado = 0; lado < 2; lado++) {
        int total = 0, sim[2] = {0, 0};
        for (int y = (int)(fy + t * .1f); y < fy + t * .9f; y++)
            for (int i = 1 - larg; i <= larg; i++) {
                int x = lado ? (int)(fx + t + .5f) + i : (int)(fx + .5f) - 1 - i;
                if (x < 0 || y < 0 || x >= im->w || y >= im->h) continue;
                const uint8_t *p = im->px + (size_t)y * im->passo + x * 4;
                int dentro = i >= 0 && i < larg, azul = p[2] - p[0];
                total += dentro;
                if (p[2] <= 70) continue;
                sim[0] += dentro && azul * 2 > p[2] + 1;
                sim[1] += azul * 100 > p[2] * 42 && p[1] * 100 > p[2] * 76;
            }
        for (int m = 0; m < 2; m++) {
            int c = total ? sim[m] * 100 / total : 0;
            if (c < pior[m]) pior[m] = c;
            soma[m] += c;
        }
    }
    return (pior[0] > 18 && soma[0] > 60) || (pior[1] > 18 && soma[1] > 60);
}

#ifndef __AVX2__
static void amostrar(const Imagem *im, float fx, float fy, float t, float margem, float *v) { // miolo da casa em LADO x LADO, normalizado
    float ini = t * margem, passo = (t - 2 * ini) / LADO;
    int m = passo > 1.4f ? 2 : 1; // telas grandes: média de 2x2
    for (int c = 0; c < 3; c++) {
        float soma = 0;
        for (int j = 0; j < LADO; j++)
            for (int i = 0; i < LADO; i++) {
                float s = 0;
                for (int q = 0; q < m * m; q++) {
                    float X = fx + ini + (i + (q % m + .5f) / m) * passo - .5f, Y = fy + ini + (j + (q / m + .5f) / m) * passo - .5f;
                    int x = (int)X, y = (int)Y;
                    if (x < 0) x = 0;
                    if (y < 0) y = 0;
                    if (x > im->w - 2) x = im->w - 2;
                    if (y > im->h - 2) y = im->h - 2;
                    float a = X - x, b = Y - y;
                    const uint8_t *p = im->px + (size_t)y * im->passo + x * 4 + c, *r = p + im->passo;
                    s += (p[0] * (1 - a) + p[4] * a) * (1 - b) + (r[0] * (1 - a) + r[4] * a) * b;
                }
                soma += v[(c * LADO + j) * LADO + i] = s / (m * m);
#else /* __AVX2__ */
// Miolo da casa em LADO x LADO, normalizado. Cada linha da foto é misturada com a de baixo uma vez só; telas grandes: média de 2x2.
static void amostrar(const Imagem *im, float fx, float fy, float t, float margem, float *v) {
    enum { N = LADO * LADO, VAO = 512 };
    float ini = t * margem, passo = (t - 2 * ini) / LADO; int m = passo > 1.4f ? 2 : 1, M = LADO * m;
    int ix[2 * LADO], x0, n; float fa[2 * LADO], linha[4 * VAO + 8], par[2][3][2 * LADO]; __m256 tot[3], soma = _mm256_setzero_ps();
    for (int i = 0; i < M; i++) { float X = fx + ini + (i / m + (i % m + .5f) / m) * passo - .5f; int x = (int)X; if (x < 0) x = 0; if (x > im->w - 2) x = im->w - 2; ix[i] = x; fa[i] = X - x; }
    x0 = ix[0]; n = ix[M - 1] + 2 - x0;
    if (n > VAO) { memset(v, 0, 3 * N * sizeof *v); return; }
    tot[0] = tot[1] = tot[2] = _mm256_setzero_ps();
    for (int j = 0; j < M; j++) {
        float Y = fy + ini + (j / m + (j % m + .5f) / m) * passo - .5f; int y = (int)Y, k = 0; if (y < 0) y = 0; if (y > im->h - 2) y = im->h - 2;
        const uint8_t *l = im->px + (size_t)y * im->passo + x0 * 4, *e = l + im->passo; __m256 b1 = _mm256_set1_ps(Y - y), b0 = _mm256_set1_ps(1 - (Y - y));
        #define F8(p) _mm256_cvtepi32_ps(_mm256_cvtepu8_epi32(_mm_loadl_epi64((const __m128i *)(p))))
        for (; k + 2 <= n; k += 2) _mm256_storeu_ps(linha + k * 4, _mm256_fmadd_ps(F8(l + k * 4), b0, _mm256_mul_ps(F8(e + k * 4), b1)));
        #undef F8
        for (; k < n; k++) for (int c = 0; c < 4; c++) linha[k * 4 + c] = l[k * 4 + c] * (1 - (Y - y)) + e[k * 4 + c] * (Y - y);
        for (int i = 0; i < M; i += 8) {
            __m256 q[4];
            for (k = 0; k < 4; k++) {
                __m256 a = _mm256_loadu_ps(linha + (ix[i + k] - x0) * 4), b = _mm256_loadu_ps(linha + (ix[i + k + 4] - x0) * 4), f = _mm256_insertf128_ps(_mm256_castps128_ps256(_mm_set1_ps(fa[i + k])), _mm_set1_ps(fa[i + k + 4]), 1);
                q[k] = _mm256_fmadd_ps(_mm256_permute2f128_ps(a, b, 0x31), f, _mm256_mul_ps(_mm256_permute2f128_ps(a, b, 0x20), _mm256_sub_ps(_mm256_set1_ps(1), f)));
#endif /* __AVX2__ */
            }
#ifndef __AVX2__
        for (int k = 0; k < LADO * LADO; k++) v[c * LADO * LADO + k] -= soma / (LADO * LADO);
#else /* __AVX2__ */
            __m256 a = _mm256_unpacklo_ps(q[0], q[1]), b = _mm256_unpacklo_ps(q[2], q[3]), c = _mm256_unpackhi_ps(q[0], q[1]), d = _mm256_unpackhi_ps(q[2], q[3]);
            q[0] = _mm256_shuffle_ps(a, b, 0x44); q[1] = _mm256_shuffle_ps(a, b, 0xEE); q[2] = _mm256_shuffle_ps(c, d, 0x44);
            for (k = 0; k < 3; k++) { tot[k] = _mm256_add_ps(tot[k], q[k]); _mm256_storeu_ps(m == 1 ? v + k * N + j * LADO + i : par[j & 1][k] + i, q[k]); }
        }
        if (m == 2 && j & 1) for (k = 0; k < 3; k++) for (int i = 0; i < LADO; i++) v[k * N + j / 2 * LADO + i] = (par[0][k][2 * i] + par[0][k][2 * i + 1] + par[1][k][2 * i] + par[1][k][2 * i + 1]) * .25f;
#endif /* __AVX2__ */
    }
#ifndef __AVX2__
    float n = 0;
    for (int k = 0; k < LADO * LADO * 3; k++) n += v[k] * v[k];
    n = n > 0 ? 1 / sqrtf(n) : 0;
    for (int k = 0; k < LADO * LADO * 3; k++) v[k] *= n;
#else /* __AVX2__ */
    for (int c = 0; c < 3; c++) {
        float s = 0; for (int k = 0; k < 8; k++) s += ((vf)tot[c])[k];
        __m256 media = _mm256_set1_ps(s / (N * m * m));
        for (int k = 0; k < N; k += 8) { __m256 a = _mm256_sub_ps(_mm256_loadu_ps(v + c * N + k), media); _mm256_storeu_ps(v + c * N + k, a); soma = _mm256_fmadd_ps(a, a, soma); }
    }
    float s = 0; for (int k = 0; k < 8; k++) s += ((vf)soma)[k];
    __m256 f = _mm256_set1_ps(s > 0 ? 1 / sqrtf(s) : 0);
    for (int k = 0; k < 3 * N; k += 8) _mm256_storeu_ps(v + k, _mm256_mul_ps(_mm256_loadu_ps(v + k), f));
#endif /* __AVX2__ */
}

#ifndef __AVX2__
typedef float Modelos[N_RUNAS][LADO * LADO * 3];
#else /* __AVX2__ */
// Cada runa em três tamanhos de conta: a luz de 2 em 2 pontos (144 números), a luz inteira (576) e as cores (1728). O que falta em cada
// conta não passa do produto dos tamanhos do resto (Cauchy-Schwarz): se nem com ele a runa chega ao piso, a conta maior é dispensada.
enum { NLUZ = LADO * LADO, NMEIA = NLUZ / 4 };
typedef struct { const int8_t (*cor)[LADO * LADO * 3]; float escala[N_RUNAS], resto_luz[N_RUNAS], resto_meia[N_RUNAS], luz[N_RUNAS][NLUZ], meia[N_RUNAS][NMEIA]; } Modelos;
#endif /* __AVX2__ */
static Modelos modelo_f, barra_f;
#ifndef __AVX2__
static void normalizar(const int8_t (*de)[LADO * LADO * 3], Modelos para) {
#else /* __AVX2__ */
static float produto(const float *a, const float *b, int n) { // n múltiplo de 16
    vf s = {0}, z = {0};
    for (int k = 0; k < n; k += 16) { vf c, d, e, f; memcpy(&c, a + k, 32); memcpy(&d, b + k, 32); memcpy(&e, a + k + 8, 32); memcpy(&f, b + k + 8, 32); s += c * d; z += e * f; }
    s += z; float r = 0; for (int k = 0; k < 8; k++) r += s[k];
    return r;
}
static void reduzir(const float *v, float *luz, float *meia, float *resto_luz, float *resto_meia) { // v com tamanho 1
    for (int k = 0; k < NLUZ; k += 8) { vf a, b, c; memcpy(&a, v + k, 32); memcpy(&b, v + NLUZ + k, 32); memcpy(&c, v + 2 * NLUZ + k, 32); a = (a + b + c) * .57735027f; memcpy(luz + k, &a, 32); }
    for (int j = 0; j < LADO / 2; j++) for (int i = 0; i < LADO / 2; i++) { const float *p = luz + 2 * j * LADO + 2 * i; meia[j * (LADO / 2) + i] = (p[0] + p[1] + p[LADO] + p[LADO + 1]) * .5f; }
    float a = 1 - produto(luz, luz, NLUZ), b = 1 - produto(meia, meia, NMEIA); *resto_luz = a > 0 ? sqrtf(a) : 0; *resto_meia = b > 0 ? sqrtf(b) : 0;
}
static void normalizar(const int8_t (*de)[LADO * LADO * 3], Modelos *m) {
    m->cor = de;
#endif /* __AVX2__ */
    for (int r = 0; r < N_RUNAS; r++) {
#ifndef __AVX2__
        float n = 0;
        for (int k = 0; k < LADO * LADO * 3; k++) { float f = de[r][k]; para[r][k] = f; n += f * f; }
        for (int k = 0; k < LADO * LADO * 3; k++) para[r][k] /= sqrtf(n);
#else /* __AVX2__ */
        float n = 0, v[LADO * LADO * 3];
        for (int k = 0; k < LADO * LADO * 3; k++) n += (float)(de[r][k] * de[r][k]);
        m->escala[r] = n = 1 / sqrtf(n);
        for (int k = 0; k < LADO * LADO * 3; k++) v[k] = de[r][k] * n;
        reduzir(v, m->luz[r], m->meia[r], &m->resto_luz[r], &m->resto_meia[r]);
#endif /* __AVX2__ */
    }
}
#ifndef __AVX2__
static void preparar_modelos(void) { normalizar(modelo, modelo_f); normalizar(modelo_barra, barra_f); }
#else /* __AVX2__ */
static void preparar_modelos(void) { normalizar(modelo, &modelo_f); normalizar(modelo_barra, &barra_f); }
static float produto_cor(const float *v, const int8_t *m) {
    __m256 z[4]; for (int q = 0; q < 4; q++) z[q] = _mm256_setzero_ps();
    for (int k = 0; k < LADO * LADO * 3; k += 32) for (int q = 0; q < 4; q++) z[q] = _mm256_fmadd_ps(_mm256_loadu_ps(v + k + q * 8), _mm256_cvtepi32_ps(_mm256_cvtepi8_epi32(_mm_loadl_epi64((const __m128i *)(m + k + q * 8)))), z[q]);
    vf t = (vf)z[0] + (vf)z[1] + (vf)z[2] + (vf)z[3]; float s = 0; for (int k = 0; k < 8; k++) s += t[k];
    return s;
}
#endif /* __AVX2__ */

#ifndef __AVX2__
static float ultima_nota, ultima_folga;
#else /* __AVX2__ */
static float ultima_nota;
#endif /* __AVX2__ */
// Compara com todas as runas em volta de (x, y): raio passos de `passo` pixels. Devolve a runa e ajusta x, y.
#ifndef __AVX2__
static int comparar(const Imagem *im, float *x, float *y, float t, float margem, const Modelos m, int raio, float passo) {
    float nota[N_RUNAS], v[LADO * LADO * 3], topo = -1, bx = *x, by = *y;
    for (int r = 0; r < N_RUNAS; r++) nota[r] = -1;
#else /* __AVX2__ */
// piso > 0: só interessa saber se a melhor nota chega nele, e onde; abaixo dele a nota sai menor que a verdadeira. piso 0: a runa ou -1.
static int comparar(const Imagem *im, float *x, float *y, float t, float margem, const Modelos *m, int raio, float passo, float piso) {
    float v[LADO * LADO * 3], luz[NLUZ], meia[NMEIA], topo = -1, segunda = -1, bx = *x, by = *y, rl, rm; int a = 0;
#endif /* __AVX2__ */
    for (int dy = -raio; dy <= raio; dy++)
        for (int dx = -raio; dx <= raio; dx++) {
#ifndef __AVX2__
            amostrar(im, *x + dx * passo, *y + dy * passo, t, margem, v);
            for (int r = 0; r < N_RUNAS; r++) {
                float s = 0;
                for (int k = 0; k < LADO * LADO * 3; k++) s += v[k] * m[r][k];
                if (s > nota[r]) nota[r] = s;
                if (s > topo) { topo = s; bx = *x + dx * passo; by = *y + dy * passo; }
#else /* __AVX2__ */
            float teto[N_RUNAS]; int maior = 0;
            amostrar(im, *x + dx * passo, *y + dy * passo, t, margem, v); reduzir(v, luz, meia, &rl, &rm);
            for (int r = 0; r < N_RUNAS; r++) { teto[r] = produto(meia, m->meia[r], NMEIA) + rm * m->resto_meia[r] + 1e-4f; if (teto[r] > teto[maior]) maior = r; }
            for (int i = -1; i < N_RUNAS; i++) { // a mais provável primeiro: ela levanta o corte das outras
                int r = i < 0 ? maior : i; if (i == maior) continue;
                float corte = piso > 0 ? fmaxf(piso, topo) : fmaxf(.45f, fmaxf(segunda, topo - .15f)); // aceitar pede nota .60 e folga .15: menos que isto não muda nada
                if (teto[r] < corte || produto(luz, m->luz[r], NLUZ) + rl * m->resto_luz[r] + 1e-4f < corte) continue;
                float s = produto_cor(v, m->cor[r]) * m->escala[r];
                if (r == a) { if (s > topo) { topo = s; bx = *x + dx * passo; by = *y + dy * passo; } }
                else if (s > topo) { segunda = topo; topo = s; a = r; bx = *x + dx * passo; by = *y + dy * passo; }
                else if (s > segunda) segunda = s;
                if (!raio && piso > 0 && s >= piso) { ultima_nota = s; return a; }
#endif /* __AVX2__ */
            }
        }
#ifndef __AVX2__
    *x = bx; *y = by;
    int a = 0;
    float segunda = -1;
    for (int r = 1; r < N_RUNAS; r++) if (nota[r] > nota[a]) a = r;
    for (int r = 0; r < N_RUNAS; r++) if (r != a && nota[r] > segunda) segunda = nota[r];
    ultima_nota = nota[a]; ultima_folga = nota[a] - segunda;
    return nota[a] >= .60f && ultima_folga >= .15f ? a : -1;
#else /* __AVX2__ */
    *x = bx; *y = by; ultima_nota = topo;
    return topo >= .60f && topo - segunda >= .15f ? a : -1;
#endif /* __AVX2__ */
}
#ifndef __AVX2__
static int reconhecer(const Imagem *im, float x, float y, float t) { return comparar(im, &x, &y, t, MARGEM_MIOLO, modelo_f, 1, t * .03f); }
#else /* __AVX2__ */
static int reconhecer(const Imagem *im, float x, float y, float t) { return comparar(im, &x, &y, t, MARGEM_MIOLO, &modelo_f, 1, t * .03f, 0); }
#endif /* __AVX2__ */

// Melhor encaixe da casa a poucos pixels do lugar esperado.
static float encaixar(float *x, float *y, float t) {
    float melhor = -99, bx = *x, by = *y, r = t > 60 ? 3 : 2;
    for (float dy = -r; dy <= r; dy++)
        for (float dx = -r; dx <= r; dx++) {
            float d = borda(*x + dx, *y + dy, t) - .5f * (fabsf(dx) + fabsf(dy));
            if (d > melhor) { melhor = d; bx = *x + dx; by = *y + dy; }
        }
    *x = bx; *y = by;
    return melhor;
}

// A casa e o espaço entre casas arredondam diferente: se não encaixou no tamanho médio, tenta os vizinhos.
static float encaixar_firme(float *x, float *y, float t) {
    float bx = *x, by = *y, d = encaixar(&bx, &by, t);
    for (int k = -2; k <= 2 && d < CORTE; k++) {
        float X = *x, Y = *y, e = k ? encaixar(&X, &Y, t + k * .4f) : -99;
        if (e > d) { d = e; bx = X; by = Y; }
    }
    *x = bx; *y = by;
    return d;
}

static int reconhecidas(const Imagem *im, float x, float y, float t) {
    int n = 0;
    for (int k = 0; k < MAX_CASAS && borda(x + k * PASSO * t, y, t) >= CORTE; k++) n += reconhecer(im, x + k * PASSO * t, y, t) >= 0;
    return n;
}

// Procura o painel sem saber onde está nem o tamanho, uma escala por chamada quando `escala` >= 0 (barato),
// ou todas de uma vez quando é -1.
enum { ESCALAS = 19, CANDIDATOS = 6 };
static int procurar(const Imagem *im, int altura_jogo, int escala, Painel *p) {
    struct { float s, x, y, t; } c[CANDIDATOS];
    int achou = 0;
    for (int e = escala < 0 ? 0 : escala; e < (escala < 0 ? ESCALAS : escala + 1) && achou < 4; e++) {
        float t = altura_jogo * 50.f / 1440 * (.76f + e * .025f);
        memset(c, 0, sizeof c);
        for (int y = 0; y < int_h - t; y++)
            for (int x = 0; x < int_w * .4f; x++) {
#ifdef __AVX2__
                if (!(x & 7) && x + 8 + (int)((1 + PASSO) * t) + 2 < int_w && !borda8(x, y, t)) { x += 7; continue; }
#endif /* __AVX2__ */
                if (borda(x, y, t) < CORTE || borda(x + PASSO * t, y, t) < CORTE) continue;
                float s = nota_fileira(x, y, t);
                int j = 0, pior = 0; // guarda os melhores, um por lugar
                for (; j < CANDIDATOS; j++) {
                    if (c[j].s && fabsf(c[j].x - x) < t / 2 && fabsf(c[j].y - y) < t / 2) break;
                    if (c[j].s < c[pior].s) pior = j;
                }
                if (j == CANDIDATOS) j = pior;
                if (s > c[j].s) { c[j].s = s; c[j].x = x; c[j].y = y; c[j].t = t; }
            }
        for (int j = 0; j < CANDIDATOS; j++) {
            if (!c[j].s) continue;
            for (int volta = 0; volta < 2; volta++) { // ajuste fino do tamanho e do lugar
                float cx = c[j].x, cy = c[j].y, ct = c[j].t, raio = volta ? .006f : .025f;
                for (int i = -6; i <= 6; i++)
                    for (int dy = -2; dy <= 2; dy++)
                        for (int dx = -2; dx <= 2; dx++) {
                            float u = ct * (1 + i * raio / 6), s = nota_fileira(cx + dx * .5f, cy + dy * .5f, u);
                            if (s > c[j].s) { c[j].s = s; c[j].x = cx + dx * .5f; c[j].y = cy + dy * .5f; c[j].t = u; }
                        }
            }
            float u = c[j].t, x = c[j].x;
            while (borda(x - PASSO * u, c[j].y, u) >= CORTE) x -= PASSO * u;
            int n = reconhecidas(im, x, c[j].y, u);
            if (n < 2 || n <= achou) continue;
            achou = n;
            p->lado = u; p->x0 = x;
        }
    }
    return achou;
}

// Há linha nesta altura? A segunda melhor das três primeiras casas (o mouse ou um aviso pode tapar uma).
static float par(float x, float y, float t) {
    float a = -99, b = -99;
    for (int k = 0; k < 3; k++) {
        float m = -99;
        for (int dx = -1; dx <= 1; dx++) {
            float d = borda(x + k * PASSO * t + dx, y, t);
            if (d > m) m = d;
        }
        if (m > a) { b = a; a = m; }
        else if (m > b) b = m;
    }
    return b;
}

// O tamanho da casa não é inteiro: conforme o arredondamento ela cai meio pixel fora e a nota despenca. No quase, tenta de novo.
static float par_firme(float x, float y, float t) {
    float d = par(x, y, t);
    if (d < CORTE && d > 6) for (int k = -1; k <= 1; k += 2) { float e = par(x, y, t + k * .4f); if (e > d) d = e; }
    return d;
}

// Lê o painel. Devolve o número de linhas; 0 = painel fechado. p->lado e p->x0 ficam guardados entre leituras.
static int ler(const Imagem *im, int altura_jogo, int escala, Painel *p) {
    p->n = 0;
    if (!montar_integral(im)) return 0;
    float casa = altura_jogo * 50.f / 1440; if (p->lado && !(p->lado > casa * .6f && p->lado < casa * 1.5f)) p->lado = 0; // guardado estragado: procura de novo
    if (!p->lado && !procurar(im, altura_jogo, escala, p)) return 0;
    float t = p->lado, passo = PASSO * t, lado = 0, x0 = 0;
    int maior = 2;
    for (int y = 1; y < im->h - t && p->n < MAX_LINHAS; y++) {
        float d = par_firme(p->x0, y, t);
        if (d < CORTE) continue;
        int my = y;
        for (int y2 = y + 1; y2 < y + t * .3f; y2++) {
            float e = par_firme(p->x0, y2, t);
            if (e > d) { d = e; my = y2; }
        }
        Linha *l = &p->l[p->n];
        memset(l, 0, sizeof *l);
        l->y = my;
        int certas = 0;
        float px = p->x0, primeiro = 0;
        for (int k = 0; k < MAX_CASAS; k++, px += passo) {
            float x = px, cy = my;
            l->runa[k] = -1;
            float b = encaixar_firme(&x, &cy, t);
            if (b < 5) { x = px; cy = my; }
            int r = reconhecer(im, x, cy, t);
            if (r < 0 && b < CORTE) continue; // nem desenho de runa nem borda de casa: vazio
            px = x; // segue a posição real, para o erro não crescer ao longo da linha
            if (!k) primeiro = x;
            l->n = k + 1;
            l->runa[k] = r;
            l->ouro[k] = eh_ouro(im, x, cy, t);
            certas += r >= 0;
            if (r >= 0 && k > maior && l->runa[0] >= 0) { maior = k; lado = (x - primeiro) / (k * PASSO); x0 = primeiro; }
        }
        if (certas < 2) { y = my + (int)(t * .12f); continue; } // borda falsa: não pode engolir a linha logo abaixo
        p->n++;
        y = my + (int)(t * 1.1f);
    }
    for (int i = 0; i < p->n && i < 3; i++) { // começou na segunda coluna? Volta uma e lê de novo.
        float x = p->x0 - passo, y = p->l[i].y;
        if (x < 0 || encaixar(&x, &y, t) < 5 || reconhecer(im, x, y, t) < 0) continue;
        p->x0 = x;
        return ler(im, altura_jogo, escala, p);
    }
    if (lado > t * .96f && lado < t * 1.04f) { p->lado = lado; p->x0 = x0; } // aprende o tamanho exato com a linha mais longa
    return p->n;
}

// As casas douradas são as mesmas em todas as linhas de um remnant; o realce do mouse pode esconder uma.
static void unificar_ouro(Painel *p) {
    int votos[MAX_CASAS] = {0}, tem[MAX_CASAS] = {0};
    for (int i = 0; i < p->n; i++)
        for (int k = 0; k < p->l[i].n; k++) { tem[k]++; votos[k] += p->l[i].ouro[k]; }
    for (int i = 0; i < p->n; i++)
        for (int k = 0; k < p->l[i].n; k++) p->l[i].ouro[k] = votos[k] * 2 > tem[k] || (tem[k] == 2 && votos[k]);
}

// Uma linha pode sumir por um instante (realce do mouse, aviso por cima). Se o resto do painel é o mesmo, ela continua lá.
static void completar(Painel *p, const Painel *antes) {
    int iguais = 0;
    for (int i = 0; i < antes->n; i++)
        for (int j = 0; j < p->n; j++)
            iguais += abs(antes->l[i].y - p->l[j].y) <= 3 && antes->l[i].n == p->l[j].n && !memcmp(antes->l[i].runa, p->l[j].runa, antes->l[i].n * sizeof(int));
    if (p->n < 1 || p->n >= antes->n || iguais * 2 < p->n) return;
    for (int i = 0; i < antes->n && p->n < MAX_LINHAS; i++) {
        int j = 0;
        while (j < p->n && abs(antes->l[i].y - p->l[j].y) > p->lado * .6f) j++;
        if (j < p->n) continue;
        for (j = p->n++; j > 0 && p->l[j - 1].y > antes->l[i].y; j--) p->l[j] = p->l[j - 1];
        p->l[j] = antes->l[i];
    }
}

// ---------- barra acima do remnant ----------
// x, y = meio da primeira casa; liq = o ícone do Liquid Verisium está em cima dela (-1 = fora da imagem).
// casas = tamanho do altar, com as vazias que deu para ver. n 1 = altar sem escolha: só a runa fixa, que está na casa `fixa`.
typedef struct { int n, x, y, liq, casas, fixa; int runa[MAX_CASAS], ouro[MAX_CASAS]; } Barra;

static int coroa(const Imagem *im, float cx, float cy, float H) { // arco dourado em volta do círculo
    int total = 0, sim = 0;
    float r1 = H * .0186f, r2 = H * .0232f;
    for (int y = (int)-r2; y < H * .007f; y++)
        for (int x = (int)-r2; x <= r2; x++) {
            float d = sqrtf((float)(x * x + y * y));
            int X = (int)(cx + x), Y = (int)(cy + y);
            if (d < r1 || d >= r2 || X < 0 || Y < 0 || X >= im->w || Y >= im->h) continue;
            const uint8_t *p = im->px + (size_t)Y * im->passo + X * 4;
            total++;
            sim += p[2] > 85 && (p[2] - p[0]) * 10 > p[2] * 4 && p[1] * 100 > p[2] * 65;
        }
    return total && sim * 100 > 17 * total;
}

static int vazia(const Imagem *im, float cx, float cy, float H) { // casa sem runa: miolo cinza-escuro e liso, moldura mais clara em volta
    float s = H / 1080, dentro = 0, fora = 0; int m = (int)(21 * s) + 1, nd = 0, nf = 0;
    if (cx < m || cy < m || cx + m >= im->w || cy + m >= im->h) return 0;
    for (int y = -m; y <= m; y++) for (int x = -m; x <= m; x++) {
        float d = sqrtf((float)(x * x + y * y)) / s;
        if (d > 21 || (d > 11 && d < 17)) continue;
        const uint8_t *p = im->px + (size_t)(int)(cy + y) * im->passo + (int)(cx + x) * 4;
        int v = p[0] > p[1] ? p[0] : p[1]; if (p[2] > v) v = p[2];
        if (d > 11) { fora += v; nf++; continue; }
        if (v > 62) return 0; // nos prints: até 48
        dentro += v; nd++;
    }
    dentro /= nd;
    return dentro > 14 && dentro < 45 && fora / nf > dentro + 8;
}

// Barras com duas ou mais runas = remnant já escolhido (sem escolha, só a runa fixa aparece, em qualquer casa, e as outras ficam vazias).
// H = altura do jogo; im pode ser só um recorte da tela.
// O ícone do Liquid em cima da barra = o remnant ainda não foi rolado: dá para trocar a escolha e para dar reroll. Sem ele, está travado.
// Ele fica no meio do altar inteiro, e a linha escolhida pode deixar casas vazias à direita: procura no meio de cada tamanho possível.
static int tem_liquid(const Imagem *im, float H, const Barra *b) {
#ifdef __AVX2__
    static int16_t desenho[LIQ / 2][3][LIQ / 2]; static int db; static float dbb;
#endif /* __AVX2__ */
    float s = H / 1080, cy = b->y - 55 * s; int m = (int)(23 * s) + 1;
#ifdef __AVX2__
    if (!db) for (int j = 0; j < LIQ; j += 2) for (int i = 0; i < LIQ; i += 2) for (int c = 0; c < 3; c++) { int q = icone_liq[j][i][c]; desenho[j / 2][c][i / 2] = (int16_t)q; db += q; dbb += q * q; }
#endif /* __AVX2__ */
    for (int casas = b->n > 1 ? b->n : b->casas; casas <= MAX_CASAS; casas++) {
        float cx = b->x + (casas - 1) * H * .0263f;
        if (cx < m || cy < m || cx + m >= im->w || cy + m >= im->h) return -1; // o resto não dá para ver: não sei
#ifdef __AVX2__
        // As 121 posições caem nos mesmos 43 x 43 pontos da tela: junta todos uma vez, separados em colunas pares e ímpares.
        enum { M = LIQ / 2, G = LIQ / 2 + 5, K = 2 * G - 1 }; // de -22 a 20
        int16_t g[2][K][3][32]; int X[K];
        for (int i = 0; i < K; i++) X[i] = (int)(cx + (i - G) * s + .5f) * 4;
        for (int j = 0; j < K; j++) { const uint8_t *l = im->px + (size_t)(int)(cy + (j - G) * s + .5f) * im->passo; for (int i = 0; i < K; i++) { const uint8_t *q = l + X[i]; int16_t (*z)[32] = g[i & 1][j]; z[0][i / 2] = q[0]; z[1][i / 2] = q[1]; z[2][i / 2] = q[2]; } }
#endif /* __AVX2__ */
        for (int dy = -5; dy <= 5; dy++) for (int dx = -5; dx <= 5; dx++) {
#ifdef __AVX2__
            __m256i SA = _mm256_setzero_si256(), AB = SA, AA = SA; int sa = 0, ab_ = 0, aa_ = 0;
            for (int j = 0; j < M; j++) for (int c = 0; c < 3; c++) {
                const int16_t *q = g[(dx + 5) & 1][2 * j + dy + 5][c] + (dx + 5) / 2, *d = desenho[j][c]; __m256i u = _mm256_loadu_si256((const __m256i *)q);
                SA = _mm256_add_epi32(SA, _mm256_madd_epi16(u, _mm256_set1_epi16(1))); AB = _mm256_add_epi32(AB, _mm256_madd_epi16(u, _mm256_loadu_si256((const __m256i *)d))); AA = _mm256_add_epi32(AA, _mm256_madd_epi16(u, u));
                sa += q[16]; ab_ += q[16] * d[16]; aa_ += q[16] * q[16];
            }
            for (int k = 0; k < 8; k++) { sa += ((vi)SA)[k]; ab_ += ((vi)AB)[k]; aa_ += ((vi)AA)[k]; }
            float fa = (float)sa, fb = (float)db, m3 = 3 * M * M;
            if ((ab_ - fa * fb / m3) < .59f * sqrtf((aa_ - fa * fa / m3) * (dbb - fb * fb / m3) + 1)) continue; // quase tudo sai aqui; o resto passa pela conta antiga
#endif /* __AVX2__ */
            float a = 0, v = 0, ab = 0, aa = 0, bb = 0; int n = 0;
            for (int j = 0; j < LIQ; j += 2) for (int i = 0; i < LIQ; i += 2) for (int c = 0; c < 3; c++) {
                float p = im->px[(size_t)(int)(cy + (j - LIQ / 2 + dy) * s + .5f) * im->passo + (int)(cx + (i - LIQ / 2 + dx) * s + .5f) * 4 + c], q = icone_liq[j][i][c];
                a += p; v += q; ab += p * q; aa += p * p; bb += q * q; n++;
            }
            float r = (ab - a * v / n) / sqrtf((aa - a * a / n) * (bb - v * v / n) + 1);
            if (r > .6f) return 1; // nos prints: 0,70 ou mais com o ícone, 0,29 ou menos sem ele
        }
    }
    return 0;
}
#ifndef __AVX2__
static int ler_barras(const Imagem *im, float H, Barra *b, int max) {
    static uint32_t *soma; static size_t cabe;
    float a = H * .038f, passo = H * .0526f;
    int w = im->w / 2, h = im->h / 2, achadas = 0, nc = 0;
    size_t precisa = (size_t)(w + 1) * (h + 1);
    if (precisa > cabe) { free(soma); soma = malloc(precisa * 4); cabe = soma ? precisa : 0; }
    if (!soma) return 0;
    memset(soma, 0, (size_t)(w + 1) * 4);
    for (int y = 0; y < h; y++) { // marca o azul e o roxo acesos, um pixel a cada dois
        const uint8_t *p = im->px + (size_t)y * 2 * im->passo;
        uint32_t s = 0, *cima = soma + (size_t)y * (w + 1), *l = cima + w + 1;
        l[0] = 0;
        for (int x = 0; x < w; x++, p += 8) { s += p[0] > 140 && p[0] - p[2] > 35; l[x + 1] = cima[x + 1] + s; }
    }
#define NEON(X, Y, R) (int)(soma[((Y) + (R)) * (w + 1) + (X) + (R)] - soma[((Y) - (R)) * (w + 1) + (X) + (R)] - soma[((Y) + (R)) * (w + 1) + (X) - (R)] + soma[((Y) - (R)) * (w + 1) + (X) - (R)])
    enum { MAX_C = 256 };
    struct { int x, y, s; } c[MAX_C];
    int r = (int)(a * .22f), rq = (int)(a * .27f), r2 = rq + 2; // meio miolo e quina, em meia resolução
    for (int y = r2; y < h - r2; y += 2)
#else /* __AVX2__ */
enum { MAX_C = 256 };
typedef struct { int x, y, s; } Lugar; // em meia resolução
static int lugares_de_barra(const Imagem *im, float H, Lugar *c) { // onde pode haver um círculo de runa
    // Só as linhas da vez ficam guardadas (32 em 1080p), em 16 bits: a diferença entre duas somas nunca passa de um quadradinho, então a volta do contador não atrapalha.
    static uint16_t *soma; static size_t cabe;
    float a = H * .038f;
    int w = im->w / 2, h = im->h / 2, nc = 0, r = (int)(a * .22f), rq = (int)(a * .27f), r2 = rq + 2, N = 32, W = w + 1, feitas = 0; // r = meio miolo, rq = quina, em meia resolução
    while (N < 2 * r2 + 2) N *= 2;
    if ((size_t)W * N > cabe) { free(soma); cabe = (size_t)W * N; soma = malloc(cabe * 2); if (!soma) { cabe = 0; return 0; } }
    memset(soma, 0, (size_t)W * 2);
#define LIN(Y) (soma + (size_t)((Y) & (N - 1)) * W)
#define NEON(X, Y, R) (uint16_t)(LIN((Y) + (R))[(X) + (R)] - LIN((Y) - (R))[(X) + (R)] - LIN((Y) + (R))[(X) - (R)] + LIN((Y) - (R))[(X) - (R)])
    for (int y = r2; y < h - r2; y += 2) {
        for (; feitas < y + r2; feitas++) { // marca o azul e o roxo acesos, um pixel a cada dois
            const uint8_t *p = im->px + (size_t)feitas * 2 * im->passo; const uint16_t *cima = LIN(feitas); uint16_t *l = LIN(feitas + 1), s = 0; int x = 0;
            __m256i t = _mm256_setzero_si256(); l[0] = 0;
            for (; x + 16 <= w; x += 16, p += 128) {
                __m256i v[2]; for (int k = 0; k < 2; k++) {
                    vi z = (vi)_mm256_permute4x64_epi64((__m256i)_mm256_shuffle_ps(_mm256_loadu_ps((const float *)(p + k * 64)), _mm256_loadu_ps((const float *)(p + k * 64 + 32)), 0x88), 0xD8);
                    v[k] = (__m256i)((V_B(z) > 140) & (V_B(z) - V_R(z) > 35));
                }
                __m256i q = _mm256_abs_epi16(_mm256_permute4x64_epi64(_mm256_packs_epi32(v[0], v[1]), 0xD8));
                q = _mm256_add_epi16(q, _mm256_slli_si256(q, 2)); q = _mm256_add_epi16(q, _mm256_slli_si256(q, 4)); q = _mm256_add_epi16(q, _mm256_slli_si256(q, 8));
                q = _mm256_add_epi16(q, _mm256_shuffle_epi8(_mm256_permute2x128_si256(q, q, 0x08), _mm256_set1_epi16(0x0F0E)));
                q = _mm256_add_epi16(q, t); t = _mm256_set1_epi16((short)_mm256_extract_epi16(q, 15));
                _mm256_storeu_si256((__m256i *)(l + x + 1), _mm256_add_epi16(q, _mm256_loadu_si256((const __m256i *)(cima + x + 1))));
            }
            s = (uint16_t)_mm256_extract_epi16(t, 0);
            for (; x < w; x++, p += 8) { s += p[0] > 140 && p[0] - p[2] > 35; l[x + 1] = cima[x + 1] + s; }
        }
        const uint16_t *b_ = LIN(y + r), *c_ = LIN(y - r); const __m256i pouco = _mm256_set1_epi16((short)((9 * 4 * r * r + 99) / 100 - 1));
#endif /* __AVX2__ */
        for (int x = r2; x < w - r2; x += 2) {
#ifdef __AVX2__
            if (x + 16 < w - r2) { // dezesseis colunas, oito lugares: sem azul bastante, pula
                #define L_(p) _mm256_loadu_si256((const __m256i *)(p))
                __m256i n = _mm256_add_epi16(_mm256_sub_epi16(_mm256_sub_epi16(L_(b_ + x + r), L_(c_ + x + r)), L_(b_ + x - r)), L_(c_ + x - r));
                #undef L_
                if (!(_mm256_movemask_epi8(_mm256_cmpgt_epi16(n, pouco)) & 0x33333333)) { x += 14; continue; }
            }
#endif /* __AVX2__ */
            int s = NEON(x, y, r), area = 4 * r * r;
            if (s * 100 < 9 * area || s * 100 > 65 * area) continue;
            // A moldura em volta varia (apagada ou roxa acesa nos remnants grandes), então ela não entra no teste.
            // As quinas entre um círculo e outro são sempre escuras.
            if (NEON(x - rq, y - rq, 1) + NEON(x + rq, y - rq, 1) + NEON(x - rq, y + rq, 1) + NEON(x + rq, y + rq, 1) > 4) continue;
            int j = 0;
            while (j < nc && (abs(c[j].x - x) > r || abs(c[j].y - y) > r)) j++;
            if (j == nc) { if (nc == MAX_C) continue; nc++; c[j].s = 0; }
            if (s > c[j].s) { c[j].x = x; c[j].y = y; c[j].s = s; }
        }
#ifdef __AVX2__
    }
    return nc;
}
static int em_volta_escuro(const Imagem *im, float H, const Lugar *c) { // o círculo é quase preto em volta do desenho; descarta a maior parte do cenário
    static float de, vx[32], vy[32]; int escuros = 0;
    if (de != H) { de = H; for (int k = 0; k < 32; k++) { vx[k] = cosf(k * .19635f) * H * (k & 1 ? .0148f : .0165f); vy[k] = sinf(k * .19635f) * H * (k & 1 ? .0148f : .0165f); } }
    for (int k = 0; k < 32 && escuros + 32 - k >= 21; k++) {
        int X = (int)(c->x * 2 + vx[k]), Y = (int)(c->y * 2 + vy[k]);
        const uint8_t *p = im->px + (size_t)Y * im->passo + X * 4;
        escuros += p[1] < 75 && p[2] < 125; // pelo verde: o brilho roxo da moldura tinge o fundo, mas não de verde
    }
    return escuros >= 21;
}
// Há uma barra que ainda não é seguida? Olhada rápida e exigente, só para chamar a leitura de verdade mais cedo: o que ela
// deixar passar é achado pela leitura completa, como antes. lx, ly = as barras já seguidas (meio), n delas.
static int barra_nova(const Imagem *im, float H, const float *lx, const float *ly, int n) {
    Lugar c[MAX_C]; float a = H * .038f; int nc = lugares_de_barra(im, H, c);
    for (int i = 0; i < nc; i++) {
        float x = c[i].x * 2 - a / 2, y = c[i].y * 2 - a / 2; int j = 0;
        while (j < n && (fabsf(ly[j] - c[i].y * 2) > H * .06f || fabsf(lx[j] - c[i].x * 2) > H * .32f)) j++;
        if (j < n || !em_volta_escuro(im, H, &c[i])) continue;
        comparar(im, &x, &y, a, MARGEM_BARRA, &barra_f, 0, 0, .35f); if (ultima_nota < .35f) continue;
        comparar(im, &x, &y, a, MARGEM_BARRA, &barra_f, 1, H * .0028f, .5f); if (ultima_nota < .5f) continue;
        if (comparar(im, &x, &y, a, MARGEM_BARRA, &barra_f, 1, H * .0009f, 0) >= 0) return 1;
    }
    return 0;
}
static int ler_barras(const Imagem *im, float H, Barra *b, int max) {
    Lugar c[MAX_C]; float a = H * .038f, passo = H * .0526f;
    int achadas = 0, nc = lugares_de_barra(im, H, c);
#endif /* __AVX2__ */
    for (int i = 0; i < nc && achadas < max; i++) {
        float x = c[i].x * 2 - a / 2, y = c[i].y * 2 - a / 2;
        int j = 0;
        while (j < achadas && (fabsf(b[j].y - y - a / 2) > a / 2 || x < b[j].x - passo || x > b[j].x + b[j].casas * passo)) j++;
        if (j < achadas) continue; // faz parte de uma barra já lida
#ifndef __AVX2__
        int escuros = 0; // o círculo é quase preto em volta do desenho; descarta a maior parte do cenário
        for (int k = 0; k < 32; k++) {
            int X = (int)(c[i].x * 2 + cosf(k * .19635f) * H * (k & 1 ? .0148f : .0165f)), Y = (int)(c[i].y * 2 + sinf(k * .19635f) * H * (k & 1 ? .0148f : .0165f));
            const uint8_t *p = im->px + (size_t)Y * im->passo + X * 4;
            escuros += p[1] < 75 && p[2] < 125; // pelo verde: o brilho roxo da moldura tinge o fundo, mas não de verde
        }
        if (escuros < 21) continue; // basta uma runa da barra passar aqui: as vizinhas são achadas a partir dela
        comparar(im, &x, &y, a, MARGEM_BARRA, barra_f, 0, 0); // uma olhada só já descarta quase tudo que é cenário
#else /* __AVX2__ */
        if (!em_volta_escuro(im, H, &c[i])) continue; // basta uma runa da barra passar aqui: as vizinhas são achadas a partir dela
        comparar(im, &x, &y, a, MARGEM_BARRA, &barra_f, 0, 0, .2f); // uma olhada só já descarta quase tudo que é cenário
#endif /* __AVX2__ */
        if (ultima_nota < .2f) continue;
#ifndef __AVX2__
        comparar(im, &x, &y, a, MARGEM_BARRA, barra_f, 1, H * .0028f); // aproxima, depois acerta
#else /* __AVX2__ */
        comparar(im, &x, &y, a, MARGEM_BARRA, &barra_f, 1, H * .0028f, .3f); // aproxima, depois acerta
#endif /* __AVX2__ */
        if (ultima_nota < .3f) continue;
#ifndef __AVX2__
        int rr = comparar(im, &x, &y, a, MARGEM_BARRA, barra_f, 1, H * .0009f);
#else /* __AVX2__ */
        int rr = comparar(im, &x, &y, a, MARGEM_BARRA, &barra_f, 1, H * .0009f, 0);
#endif /* __AVX2__ */
        if (rr < 0) continue;
        int runa[2 * MAX_CASAS + 1], ouro[2 * MAX_CASAS + 1], de = MAX_CASAS, ate = MAX_CASAS;
        float x0 = x, y0 = y;
        runa[de] = rr; ouro[de] = coroa(im, x + a / 2, y + a / 2, H);
        for (int lado = -1; lado <= 1; lado += 2) {
            float px = x, py = y;
            for (int k = 1; k < MAX_CASAS; k++) {
                px += lado * passo;
#ifndef __AVX2__
                if (px < 0 || px + a > im->w || (rr = comparar(im, &px, &py, a, MARGEM_BARRA, barra_f, 1, H * .0014f)) < 0) break;
#else /* __AVX2__ */
                if (px < 0 || px + a > im->w || (rr = comparar(im, &px, &py, a, MARGEM_BARRA, &barra_f, 1, H * .0014f, 0)) < 0) break;
#endif /* __AVX2__ */
                int q = MAX_CASAS + lado * k;
                runa[q] = rr; ouro[q] = coroa(im, px + a / 2, py + a / 2, H);
                if (lado < 0) { de = q; x0 = px; y0 = py; } else ate = q;
            }
        }
        int n = ate - de + 1;
        int casas = n, fixa = 0;
        while (casas < MAX_CASAS && vazia(im, x0 + a / 2 + casas * passo, y0 + a / 2, H)) casas++;
        while (n == 1 && casas < MAX_CASAS && vazia(im, x0 + a / 2 - passo, y0 + a / 2, H)) { x0 -= passo; fixa++; casas++; }
        // Perto da borda da tela a barra pode estar cortada: espera ela entrar inteira.
        if (casas < 2 || n > MAX_CASAS || x0 < passo || x0 + (n > 1 ? n : casas) * passo > im->w - passo * .5f || y0 < H * .014f) continue;
        for (j = 0; j < achadas; j++) if (fabsf(b[j].y - y0 - a / 2) < a / 2 && x0 < b[j].x + b[j].casas * passo && x0 + casas * passo > b[j].x) break;
        if (j < achadas) { // a mesma barra lida por outra runa: fica a leitura mais longa
            if (n <= b[j].n) continue;
            b[j] = b[--achadas];
        }
        b[achadas] = (Barra){.n = n, .casas = casas, .fixa = fixa, .x = (int)(x0 + a / 2), .y = (int)(y0 + a / 2)};
        memcpy(b[achadas].runa, runa + de, n * sizeof(int));
        memcpy(b[achadas].ouro, ouro + de, n * sizeof(int));
        achadas++;
    }
    for (int i = 0; i < achadas; i++) b[i].liq = tem_liquid(im, H, &b[i]);
    return achadas;
}

// ---------- ícones de remnant no mapa ----------
typedef struct { float x, y; } Ponto;

enum { MAX_L = 41 };
static uint8_t molde[MAX_L][MAX_L][4]; static int molde_l;
static void preparar_molde(float H) { // o ícone no tamanho desta tela
    static float de; uint8_t (*t)[MAX_L][4] = molde; int L;
    if (de == H) return;
    L = (int)(ICONE * H / 1080 + .5f) | 1;
    if (L > MAX_L) L = MAX_L;
    for (int y = 0; y < L; y++)
        for (int x = 0; x < L; x++) {
            float X = (x + .5f) * ICONE / L - .5f, Y = (y + .5f) * ICONE / L - .5f;
            int a = X < 0 ? 0 : (int)X, b = Y < 0 ? 0 : (int)Y, a1 = a + 1 < ICONE ? a + 1 : a, b1 = b + 1 < ICONE ? b + 1 : b;
            float u = X > a ? X - a : 0, v = Y > b ? Y - b : 0;
            for (int c = 0; c < 3; c++) t[y][x][c] = (uint8_t)((icone[b][a][c] * (1 - u) + icone[b][a1][c] * u) * (1 - v) + (icone[b1][a][c] * (1 - u) + icone[b1][a1][c] * u) * v + .5f);
            t[y][x][3] = icone[b][a][3] && icone[b][a1][3] && icone[b1][a][3] && icone[b1][a1][3];
        }
    molde_l = L; de = H;
}
static int achar_icones(const Imagem *im, float H, Ponto *out, int max) {
    enum { PROVAS = 6 };
#ifndef __AVX2__
    static struct { int x, y; } prova[PROVAS];
#else /* __AVX2__ */
    static struct { int x, y, o, cor; } prova[PROVAS];
#endif /* __AVX2__ */
    preparar_molde(H);
    static float de; int L = molde_l; uint8_t (*t)[MAX_L][4] = molde;
    if (de != H) { // as provas são só daqui: achar_meio_icone também prepara o molde
        de = H;
        for (int k = 0; k < PROVAS; k++) { // os pontos mais azuis, longe uns dos outros: descartam o cenário com seis olhadas
            int m = -1;
            for (int y = 0; y < L; y++)
                for (int x = 0; x < L; x++) {
                    int perto = 0, azul = t[y][x][0] - t[y][x][2];
                    for (int j = 0; j < k; j++) perto |= abs(prova[j].x - x) + abs(prova[j].y - y) < L / 5;
                    if (t[y][x][3] && !perto && azul > m) { m = azul; prova[k].x = x; prova[k].y = y; }
                }
        }
    }
#ifdef __AVX2__
    for (int k = 0; k < PROVAS; k++) { prova[k].o = prova[k].y * im->passo + prova[k].x * 4; memcpy(&prova[k].cor, t[prova[k].y][prova[k].x], 3); }
#endif /* __AVX2__ */
    float nota[64];
    int n = 0;
    if (max > 64) max = 64;
    for (int y = 0; y + L <= im->h; y++)
        for (int x = 0; x + L <= im->w; x++) {
#ifdef __AVX2__
            if (!(x & 15) && x + L + 16 <= im->w) { // dezesseis de uma vez, byte a byte: quase todo o cenário sai aqui
                int q = 0; __m256i f = _mm256_setzero_si256(); const uint8_t *z = im->px + (size_t)y * im->passo + x * 4;
                for (; q < PROVAS; q++) {
                    __m256i a[2], b[2]; for (int k = 0; k < 2; k++) {
                        __m256i p = _mm256_loadu_si256((const __m256i *)(z + prova[q].o + k * 32)), c = _mm256_set1_epi32(prova[q].cor), so = _mm256_set1_epi32(0x00FFFFFF);
                        a[k] = _mm256_madd_epi16(_mm256_maddubs_epi16(_mm256_and_si256(_mm256_or_si256(_mm256_subs_epu8(p, c), _mm256_subs_epu8(c, p)), so), _mm256_set1_epi8(1)), _mm256_set1_epi16(1));
                        b[k] = _mm256_and_si256(_mm256_subs_epu8(p, _mm256_srli_epi32(p, 16)), _mm256_set1_epi32(255));
                    }
                    // cor longe demais, ou pouco azul: uma falha (a ordem dentro do vetor não importa, é a mesma nas seis provas)
                    f = _mm256_sub_epi16(f, _mm256_or_si256(_mm256_cmpgt_epi16(_mm256_packs_epi32(a[0], a[1]), _mm256_set1_epi16(170)), _mm256_cmpgt_epi16(_mm256_set1_epi16(25), _mm256_packs_epi32(b[0], b[1]))));
                    if (q && _mm256_movemask_epi8(_mm256_cmpgt_epi16(f, _mm256_set1_epi16(1))) == -1) break;
                }
                if (q < PROVAS) { x += 15; continue; }
            }
            if (!(x & 7) && x + L + 8 <= im->w) {
                vi f = {0}; int q = 0;
                for (; q < PROVAS; q++) {
                    vi p = v_ler(im->px + (size_t)(y + prova[q].y) * im->passo + (x + prova[q].x) * 4); const uint8_t *c = t[prova[q].y][prova[q].x];
                    f += (V_B(p) - V_R(p) < 25) | (v_abs(V_B(p) - c[0]) + v_abs(V_G(p) - c[1]) + v_abs(V_R(p) - c[2]) > 170);
                    if (q && v_bits(f < -1) == 255) break;
                }
                if (q < PROVAS) { x += 7; continue; }
                vf ab = {0}, aa = {0}; float bb = 0;
                for (int c = 0; c < 3; c++) {
                    vi a = {0}, AB = {0}, AA = {0}; int b = 0, BB = 0, m = 0;
                    for (int j = 0; j < L; j++) for (int i = 0; i < L; i++) if (t[j][i][3]) { vi u = (v_ler(im->px + (size_t)(y + j) * im->passo + (x + i) * 4) >> (8 * c)) & 255; int v = t[j][i][c]; vi w = {0}; w += v; a += u; b += v; AB += v_mul(u, w); AA += v_mul(u, u); BB += v * v; m++; }
                    ab += v_f(AB) - v_f(a) * ((float)b / m); aa += v_f(AA) - v_f(a) * v_f(a) / (float)m; bb += BB - (float)b * b / m;
                }
                if (!v_bits((f > -2) & (ab >= .70f * v_raiz(aa * bb)))) { x += 7; continue; }
            }
#endif /* __AVX2__ */
            int k = 0, falhas = 0; // uma falha é aceita: algo pode cobrir um pedaço
            for (; k < PROVAS; k++) {
                const uint8_t *p = im->px + (size_t)(y + prova[k].y) * im->passo + (x + prova[k].x) * 4, *q = t[prova[k].y][prova[k].x];
                if ((p[0] - p[2] < 25 || abs(p[0] - q[0]) + abs(p[1] - q[1]) + abs(p[2] - q[2]) > 170) && ++falhas > 1) break;
            }
            if (k < PROVAS) continue;
            float sab = 0, saa = 0, sbb = 0;
            for (int c = 0; c < 3; c++) {
                float a = 0, b = 0, ab = 0, aa = 0, bb = 0, m = 0;
                for (int j = 0; j < L; j++)
                    for (int i = 0; i < L; i++) if (t[j][i][3]) {
                        float u = im->px[(size_t)(y + j) * im->passo + (x + i) * 4 + c], v = t[j][i][c];
                        a += u; b += v; ab += u * v; aa += u * u; bb += v * v; m++;
                    }
                sab += ab - a * b / m; saa += aa - a * a / m; sbb += bb - b * b / m;
            }
            float r = saa > 0 ? sab / sqrtf(saa * sbb) : 0;
            if (r < .72f) continue;
            int j = 0;
            while (j < n && (fabsf(out[j].x - x - L / 2) > L * .4f || fabsf(out[j].y - y - L / 2) > L * .4f)) j++;
            if (j == n) { if (n == max) continue; nota[n++] = 0; }
            if (r > nota[j]) { nota[j] = r; out[j] = (Ponto){(float)(x + L / 2), (float)(y + L / 2)}; }
        }
    return n;
}

// Algo do mapa (um baú, por exemplo) pode cobrir o ícone de um remnant. Perto de (cx, cy), onde uma barra diz que há um,
// basta meio ícone: esquerda, direita, cima ou baixo. Sem a barra não dá: meio ícone parece muita coisa. 0 = não achei.
static int achar_meio_icone(const Imagem *im, float H, float cx, float cy, float raio, Ponto *out) {
    preparar_molde(H);
    int L = molde_l, r = (int)(raio + .5f); float melhor = .85f; int achou = 0;
    for (int y = (int)cy - L / 2 - r; y <= (int)cy - L / 2 + r; y++)
        for (int x = (int)cx - L / 2 - r; x <= (int)cx - L / 2 + r; x++) {
            if (x < 0 || y < 0 || x + L > im->w || y + L > im->h) continue;
            for (int m = 0; m < 4; m++) {
                int i0 = m == 1 ? L - L * 11 / 17 : 0, i1 = m == 0 ? L * 8 / 17 : L, j0 = m == 3 ? L - L * 8 / 17 : 0, j1 = m == 2 ? L * 8 / 17 : L;
                float sab = 0, saa = 0, sbb = 0; int azuis = 0, sao = 0;
                for (int c = 0; c < 3; c++) {
                    float a = 0, b = 0, ab = 0, aa = 0, bb = 0, n = 0;
                    for (int j = j0; j < j1; j++)
                        for (int i = i0; i < i1; i++) if (molde[j][i][3]) {
                            const uint8_t *p = im->px + (size_t)(y + j) * im->passo + (x + i) * 4;
                            float u = p[c], v = molde[j][i][c];
                            a += u; b += v; ab += u * v; aa += u * u; bb += v * v; n++;
                            if (!c && molde[j][i][0] - molde[j][i][2] >= 25) { azuis++; sao += p[0] - p[2] >= 25; }
                        }
                    sab += ab - a * b / n; saa += aa - a * a / n; sbb += bb - b * b / n;
                }
                float nota = saa > 0 ? sab / sqrtf(saa * sbb) : 0;
                // saa * 4 > sbb = com contraste: água lisa também se parece
                if (nota > melhor && sao * 5 >= azuis * 4 && saa * 4 > sbb) { melhor = nota; *out = (Ponto){(float)(x + L / 2), (float)(y + L / 2)}; achou = 1; }
            }
        }
    return achou;
}

// Onde fica, no mapa por cima da tela, o ícone do remnant cuja barra tem o meio em (bx, by). Medido em nove prints: erro de até 1,2 px.
static Ponto no_mapa(float bx, float by, float W, float H) {
    float e = H / 1080, y = by / e;
    return (Ponto){W / 2 + (bx - W / 2) * (.07139f - 2.66e-5f * (y - 540)), e * (485.06f + .11431f * y - 3.237e-5f * y * y)};
}

// ---------- decisão ----------
typedef struct { uint8_t categoria[N_RUNAS]; uint8_t ordem[N_RUNAS]; int reroll_ate, grande_de, sem_rota; float div_min, chaos_div, depois; } Regras; // chaos_div = chaos por divine; depois = runas dos Vestígios seguintes na rota; // sem_rota = ainda não sei quem estoura antes: repetição é palpite; // div_min = recompensa que passa na frente de tudo
typedef enum { PEGAR, GRANDE, REROLL, NEUTRO } Veredito;
typedef struct {
    Veredito v; int linha, casas;   // linha = melhor opção; sempre existe se houver linhas
    int faixa[MAX_LINHAS], nota[MAX_LINHAS];
    int banida[MAX_LINHAS];         // runa de nível 1 que a linha faria propagar, -1 = nenhuma
} Conselho;

// Nível da runa: quanto ela aumenta o loot na conta da rota e quantos chaos ela vale por runa coberta. Ruim só pesa contra, não bane.
static const float PESO_NIVEL[N_CATEGORIAS] = {3, 1.2f, .8f, .12f, .05f, -.05f}, CHAOS_NIVEL[N_CATEGORIAS] = {.96f, .38f, .26f, .04f, .02f, -.02f};
#define PONTOS_DIV(chaos_div) ((chaos_div) * (50.f / 16)) // pontos de loot por divine: segue o câmbio, para rota e painel darem o mesmo valor às runas
#define TETO 5.f // chaos: o máximo que a runa desempata entre duas linhas sem Opulent (nível 6) nova
#define ACEITA .75f // a linha com nível 6 novo vale a pena perdendo até 25% da recompensa
#define RUNAS_DEPOIS 20 // sem rota, quantas runas se supõe que venham depois
static float peso_runa(const Regras *g, int r) { return PESO_NIVEL[g->categoria[r]]; }
static float base_remanescente(int n) { return n * (n >= 7 ? 1.6f : 1); } // 7 ou mais: mais ondas, e é onde a herança mais rende
// Loot da linha: mais runas = mais monstros; as que já propagam valem para ela também; div = recompensa em divines.
#define NINHARIA .5f // chaos: diferença que não justifica pedir uma troca
static float juice_linha(const Regras *g, const Linha *l, const uint8_t *propagando, float div) {
    uint8_t at[N_RUNAS]; float s = 1;
    memcpy(at, propagando, sizeof at);
    for (int k = 0; k < l->n; k++) if (l->runa[k] >= 0) at[l->runa[k]] = 1;
    for (int r = 0; r < N_RUNAS; r++) if (at[r]) s += peso_runa(g, r);
    return base_remanescente(l->n) * (s < .2f ? .2f : s) + (div > 0 ? PONTOS_DIV(g->chaos_div) * div : 0);
}

// A mesma conta no painel e na rota: recompensa em chaos + o que as runas NOVAS rendem nas runas cobertas.
// A dourada vale no próprio Vestígio (proprio) e nos seguintes (depois). Nível 6 (Opulent) sem ouro não passa adiante, mas já vale no próprio.
typedef struct { float valor, vant, desempate; int topo; } Cota; // valor em chaos; topo = traz nível 6 novo
static float vantagem(const float *chaos, int n, const int *runa, const int *ouro, const uint8_t *propagando, float proprio, float depois, int *topo) {
    uint8_t ja[N_RUNAS]; float s = 0; *topo = 0;
    memcpy(ja, propagando, sizeof ja);
    for (int dourada = 1; dourada >= 0; dourada--) for (int k = 0; k < n; k++) {
        int r = runa[k];
        if (r < 0 || (!ouro[k]) == dourada || ja[r] || (!dourada && chaos[r] < CHAOS_NIVEL[SEMPRE])) continue;
        ja[r] = 1; s += chaos[r] * (proprio + (dourada ? depois : 0)); *topo |= chaos[r] >= CHAOS_NIVEL[SEMPRE];
    }
    return s;
}
// Quanto a ganha de b, em chaos. Entre duas sem nível 6, a diferença das runas vale no máximo TETO.
static float ganho_sobre(const Cota *a, const Cota *b) {
    float d = a->vant - b->vant;
    if (!a->topo && !b->topo) d = fminf(fmaxf(d, -TETO), TETO);
    return a->valor - b->valor + d;
}
// Devolve a linha escolhida. filtro em chaos (0 = sem); atual = a que está gravada (-1 = nenhuma); nota[i]: nota[escolhida] - nota[i] = quanto ela ganha de i.
static int escolher_cota(int n, const Cota *q, float filtro, int atual, float *nota) {
    float maior = -1e9f; int m = -1, t = -1, cara = 0, melhor = 0;
    for (int i = 0; i < n; i++) { if (!q[i].topo) maior = fmaxf(maior, q[i].valor); cara |= filtro > 0 && q[i].valor >= filtro; }
    #define SOMA(a) (q[a].valor + q[a].vant)
    #define GANHA(a, b, x, y) ((b) < 0 || (x) > (y) + 1e-4f || ((x) > (y) - 1e-4f && q[a].desempate > q[b].desempate))
    if (cara) { for (int i = 0; i < n; i++) if (q[i].valor >= filtro && GANHA(i, m, q[i].valor, q[m].valor)) m = i; }
    else {
        // Sem nível 6: comparação de duas em duas, fica a que ganha de mais. Assim uma linha que perde das outras não muda a escolha.
        // Só concorre quem está a até TETO da maior recompensa: abaixo disso perde direto dela.
        #define CONCORRE(i) (!q[i].topo && q[i].valor >= maior - TETO - 1e-4f)
        for (int i = 0; i < n; i++) if (CONCORRE(i)) {
            int saldo = 0;
            for (int j = 0; j < n; j++) if (j != i && CONCORRE(j)) { float d = ganho_sobre(&q[i], &q[j]); saldo += (d > 1e-4f) - (d < -1e-4f); }
            int leva = m < 0 || saldo > melhor;
            if (!leva && saldo == melhor) leva = fabsf(ganho_sobre(&q[i], &q[m])) <= 1e-4f ? q[i].desempate > q[m].desempate : q[i].valor > q[m].valor; // em círculo: a mais cara
            if (leva) { m = i; melhor = saldo; }
        }
        #undef CONCORRE
        for (int i = 0; i < n; i++) if (q[i].topo && GANHA(i, t, SOMA(i), SOMA(t))) t = i;
        if (t >= 0 && (m < 0 || SOMA(t) > SOMA(m))) m = t; // contra o nível 6 não há teto
    }
    if (m >= 0 && !q[m].topo && q[m].valor > 0) { // o nível 6 passa na frente se custar até 25% da recompensa
        t = -1;
        for (int i = 0; i < n; i++) if (q[i].topo && q[i].valor >= ACEITA * q[m].valor - 1e-4f && GANHA(i, t, SOMA(i), SOMA(t))) t = i;
        if (t >= 0) m = t;
    }
    #undef GANHA
    #undef SOMA
    if (m >= 0 && atual >= 0 && atual < n && !cara && q[atual].topo == q[m].topo && fabsf(ganho_sobre(&q[m], &q[atual])) < NINHARIA) m = atual;
    for (int i = 0; i < n; i++) nota[i] = m < 0 || i == m ? q[i].valor + q[i].vant : q[m].valor + q[m].vant - ganho_sobre(&q[m], &q[i]);
    return m;
}

enum { NADA_NOVO, NORMAL_NOVA, BOA_TALVEZ, SEMPRE_REPETIDA, BOA_NOVA, TEM_SEMPRE, RECOMPENSA };
// Alguma linha traz runa boa (níveis 6 a 4) que ainda não vale aqui? ouro: só as que passam adiante. ok: aceita também a primeira das de nível 3.
static int tem_boa(const Painel *q, const Regras *g, const uint8_t *p, int ouro, int ok) {
    for (int i = 0; i < q->n; i++) for (int k = 0; k < q->l[i].n; k++) {
        int r = q->l[i].runa[k];
        if (r >= 0 && !p[r] && (q->l[i].ouro[k] || !ouro) && (g->categoria[r] <= BOA || (ok && g->categoria[r] == NORMAL && !g->ordem[r]))) return 1;
    }
    return 0;
}
// Reroll com a rota feita: o = lugar na rota, n = quantos lugares. antes = o que ele herda; outros = o que os Vestígios que ficam já passam.
// Runa repetida não soma nem no próprio Vestígio. No fim quase não há para quem passar: vale o tamanho e a runa que ele mesmo usa.
static int pede_reroll(const Painel *q, const Regras *g, int casas, int o, int n, const uint8_t *antes, const uint8_t *outros) {
    if (casas >= g->grande_de) return 0;
    for (int i = 0; i < q->n; i++) for (int k = 0; k < q->l[i].n; k++) { int r = q->l[i].runa[k]; if (r >= 0 && g->categoria[r] == SEMPRE && !antes[r]) return 0; } // Opulent nova, dourada ou não
    if (o > n - (n + 2) / 3) return casas <= 4 ? o == n || !tem_boa(q, g, antes, 1, 0) : casas == 5 && !tem_boa(q, g, antes, 0, 1);
    return (casas <= g->reroll_ate || o <= (n + 2) / 3) && !tem_boa(q, g, outros, 1, 0);
}
static Veredito veredito(const Conselho *c, const Regras *g) { return c->faixa[c->linha] >= BOA_TALVEZ ? PEGAR : c->casas >= g->grande_de ? GRANDE : c->casas <= g->reroll_ate ? REROLL : NEUTRO; }
// div = quanto vale a recompensa de cada linha, em divines (-1 = não sei); NULL = sem preços.
static Conselho decidir(const Painel *p, const Regras *g, const uint8_t *propagando, const float *div) {
    Conselho c = {.v = NEUTRO, .linha = -1};
    for (int i = 0; i < p->n; i++) if (p->l[i].n > c.casas) c.casas = p->l[i].n;
    int grande = c.casas >= g->grande_de;
    float depois = !g->sem_rota ? g->depois : grande ? 0 : RUNAS_DEPOIS; // o grande fica para o final
    float chaos[N_RUNAS], nota[MAX_LINHAS]; Cota q[MAX_LINHAS] = {{0}};
    for (int r = 0; r < N_RUNAS; r++) chaos[r] = CHAOS_NIVEL[g->categoria[r]];
    for (int i = 0; i < p->n; i++) {
        const Linha *l = &p->l[i];
        int sempre = 0, talvez = 0, boa = 0, normal = 0;
        c.banida[i] = -1;
        for (int k = 0; k < l->n; k++) {
            int r = l->runa[k];
            if (r >= 0 && g->sem_rota && propagando[r] && l->ouro[k] && g->categoria[r] <= BOA) talvez = 1; // o outro remnant pode nem entrar na rota
            if (r >= 0 && !l->ouro[k] && g->categoria[r] == SEMPRE && !propagando[r]) sempre = 1; // Opulent sem ouro: vale neste
            if (r < 0 || !l->ouro[k] || propagando[r]) continue;
            int cat = g->categoria[r];
            sempre |= cat == SEMPRE; boa |= cat == OTIMA || cat == BOA; normal |= cat > BOA;
            if (cat == BANIDA) c.banida[i] = r; // só o aviso
        }
        c.faixa[i] = sempre ? TEM_SEMPRE : boa ? BOA_NOVA : talvez ? BOA_TALVEZ : normal ? NORMAL_NOVA : NADA_NOVO;
        float d_ = div ? div[i] : -1;
        q[i].valor = d_ > 0 ? d_ * g->chaos_div : 0;
        q[i].vant = vantagem(chaos, l->n, l->runa, l->ouro, propagando, base_remanescente(l->n), depois, &q[i].topo);
        q[i].desempate = juice_linha(g, l, propagando, d_);
        if (d_ >= g->div_min && g->div_min > 0) c.faixa[i] = RECOMPENSA;
    }
    c.linha = escolher_cota(p->n, q, g->div_min > 0 ? g->div_min * g->chaos_div : 0, -1, nota);
    for (int i = 0; i < p->n; i++) c.nota[i] = (int)(100 * (nota[i] < 1e7f ? nota[i] : 1e7f));
    if (c.linha < 0) return c;
    c.v = veredito(&c, g);
    return c;
}
#endif
