// Gera rumor_modelos.h a partir de prints da janelinha (BMP de 32 bits, escala de 1080p).
// Uso: gerar_rumores <saida.h> <cabecalho.bmp> <x> <y> [<print.bmp> <cx> <cy> <linha 1-3> <indice da frase>]...
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
typedef struct { const uint8_t *px; int w, h, passo; } Imagem;
#define GERANDO_RUMORES
#include "hoje/rumores.h"
static Imagem abrir(const char *nome) {
    FILE *f = fopen(nome, "rb"); uint8_t h[54]; Imagem im = {0};
    if (!f || fread(h, 1, 54, f) != 54 || h[28] != 32) { fprintf(stderr, "BMP de 32 bits esperado: %s\n", nome); exit(1); }
    int w = *(int32_t *)(h + 18), a = *(int32_t *)(h + 22), ini = *(int32_t *)(h + 10), alt = abs(a);
    uint8_t *px = malloc((size_t)w * alt * 4);
    for (int y = 0; y < alt; y++) { fseek(f, ini + (long)(a > 0 ? alt - 1 - y : y) * w * 4, SEEK_SET); if (fread(px + (size_t)y * w * 4, 4, w, f) != (size_t)w) exit(1); }
    fclose(f); im.px = px; im.w = w; im.h = alt; im.passo = w * 4;
    return im;
}
// Onde cada letra começa e acaba (colunas do modelo), na ordem dos modelos. '_' = espaço, '.' = as reticências.
static const char *const CORTES[] = {
    "I25,33 t33,41 '41,44 s44,51 _ d58,69 r69,76 y76,87 _ a94,103 t104,112 _ l119,124 e124,133 a133,142 s142,151 t151,159 .159,177",
    "C45,57 o57,65 l66,72 d72,85 _ a91,102 s102,110 _ i117,122 c122,130 e130,139 .139,156",
    "N24,39 o39,48 t48,56 h56,66 i66,71 n71,81 '81,86 _ t92,101 o101,110 _ d117,128 r128,136 i136,141 n141,150 k150,162 .162,177",
    "S63,75 u75,84 l84,92 p92,101 h101,112 i113,119 t119,125 e125,134 !134,138",
    "B22,35 l35,40 e41,50 a50,60 k60,73 _ a76,86 n86,96 d96,109 _ a116,125 w125,138 f138,146 u146,155 l155,162 .162,180",
    "E22,33 n33,42 d42,54 _ o60,70 f71,81 _ t85,93 h93,103 e103,112 _ c119,128 i128,133 r133,139 c139,147 l147,153 e153,162 .162,181",
    "E35,45 n45,54 d54,66 l66,72 e72,81 s81,89 s89,96 _ c103,111 l111,117 i120,124 f124,133 f136,144 s144,151 .151,167",
    "W30,46 a46,55 r55,62 m62,75 _ b82,91 u91,100 t100,108 _ r115,121 i121,127 s127,133 k133,142 y142,153 .154,171",
    "U31,43 n43,54 k54,66 n66,75 o75,86 w86,99 n99,108 _ r115,122 u122,132 i132,137 n137,146 s146,154 .154,170"};
static int tinta(const uint8_t *m, int x) { int s = 0; for (int y = 0; y < RU_H; y++) if (m[y * RU_W + x] > 90) s += m[y * RU_W + x]; return s; }
static void letras(FILE *f, uint8_t m[][RU_W * RU_H], int n) {
    static struct { char c; int origem, w, ini; } g[256]; static uint8_t px[RU_W * RU_H * 16]; int q = 0, cols = 0;
    for (int k = 0; k < n && k < (int)(sizeof CORTES / sizeof *CORTES); k++) {
        struct { char c; int a, b; } l[48]; int t = 0, lido;
        for (const char *p = CORTES[k]; *p && t < 48; p += *p == ' ') {
            if (*p == '_') { l[t++].c = 0; p++; continue; }
            l[t].c = *p; if (sscanf(p + 1, "%d,%d%n", &l[t].a, &l[t].b, &lido) != 2) break;
            p += 1 + lido; t++;
        }
        // linha de base: o meio do "..." (a do "Sulphite!" é fixa)
        int base = 23; float soma = 0, peso = 0;
        if (l[t - 1].c == '.') {
            for (int y = 12; y < RU_H; y++) for (int x = l[t - 1].a; x < l[t - 1].b; x++) if (m[k][y * RU_W + x] > 90) soma += (float)m[k][y * RU_W + x] * y, peso += m[k][y * RU_W + x];
            base = (int)(soma / peso + 2);
        }
        for (int i = 0; i < t; i++) { // cada corte vai para a coluna vizinha com menos tinta
            if (!l[i].c) continue;
            for (int lado = 0; lado < 2; lado++) {
                int x = lado ? l[i].b : l[i].a, melhor = x;
                for (int d = -1; d <= 1; d += 2) if (tinta(m[k], x + d) < tinta(m[k], melhor)) melhor = x + d;
                if (lado && i + 1 < t && l[i + 1].c && l[i + 1].a == l[i].b) l[i + 1].a = melhor;
                if (lado) l[i].b = melhor;
                else if (!i || !l[i - 1].c) l[i].a = melhor;
            }
        }
        for (int i = 0; i < t; i++) {
            if (!l[i].c) continue;
            int w = l[i].b - l[i].a;
            g[q].c = l[i].c; g[q].origem = k; g[q].w = w; g[q].ini = cols;
            for (int y = 0; y < RU_H; y++) for (int x = 0; x < w; x++) {
                int yy = y + base - 22; // 22 = RU_BASE
                px[cols * RU_H + y * w + x] = yy >= 0 && yy < RU_H ? m[k][yy * RU_W + l[i].a + x] : 0;
            }
            cols += w; q++;
        }
    }
    fprintf(f, "typedef struct { char letra; uint8_t origem, w; uint16_t ini; } Glifo; // ini em colunas\nenum { N_GLIFOS = %d };\nstatic const Glifo glifo[N_GLIFOS] = {\n", q);
    for (int i = 0; i < q; i++) fprintf(f, "{%d,%d,%d,%d},", g[i].c, g[i].origem, g[i].w, g[i].ini);
    fprintf(f, "};\nstatic const uint8_t glifo_px[%d] = {", cols * RU_H);
    for (int k = 0; k < cols * RU_H; k++) fprintf(f, "%d,", px[k]);
    fprintf(f, "};\n");
}
int main(int argc, char **argv) {
    if (argc < 5 || (argc - 5) % 5) return 1;
    static uint8_t cab[CAB_W * CAB_H], m[32][RU_W * RU_H]; static int larg[32], n;
    Imagem im = abrir(argv[2]); int u = atoi(argv[3]), v = atoi(argv[4]);
    for (int j = 0; j < CAB_H; j++) for (int i = 0; i < CAB_W; i++) cab[j * CAB_W + i] = (uint8_t)(ru_ponto(&im, 1, (float)(u + i), (float)(v + j)) + .5f);
    for (int a = 5; a < argc; a += 5) {
        Imagem p = abrir(argv[a]); static float tela[RU_W * RU_H]; RumorLinha l = {0};
        int id = atoi(argv[a + 4]);
        if (id < 0 || id >= 32) { fprintf(stderr, "indice de frase fora de 0..31: %d\n", id); return 1; }
        if (!ru_escrita(&p, 1, (float)atoi(argv[a + 1]), (float)atoi(argv[a + 2]), atoi(argv[a + 3]) - 1, tela, &l)) { fprintf(stderr, "linha vazia: %s %s\n", argv[a], argv[a + 3]); return 1; }
        float maior = 1;
        for (int k = 0; k < RU_W * RU_H; k++) if (tela[k] > maior) maior = tela[k];
        for (int k = 0; k < RU_W * RU_H; k++) m[id][k] = (uint8_t)(tela[k] * 255 / maior + .5f);
        larg[id] = l.w; if (id >= n) n = id + 1;
        printf("frase %d: largura %d\n", id, l.w);
    }
    FILE *f = fopen(argv[1], "wb");
    fprintf(f, "// Gerado por gerar_rumores.c. Letras e desenho da janelinha: Grinding Gear Games.\nenum { CAB_W = %d, CAB_H = %d, RU_W = %d, RU_H = %d, N_MODELOS_RUMOR = %d };\n", CAB_W, CAB_H, RU_W, RU_H, n);
    fprintf(f, "static const uint8_t modelo_cab[CAB_W * CAB_H] = {");
    for (int k = 0; k < CAB_W * CAB_H; k++) fprintf(f, "%d,", cab[k]);
    fprintf(f, "};\nstatic const int largura_rumor[N_MODELOS_RUMOR] = {");
    for (int i = 0; i < n; i++) fprintf(f, "%d,", larg[i]);
    fprintf(f, "};\nstatic const uint8_t modelo_rumor[N_MODELOS_RUMOR][RU_W * RU_H] = {\n");
    for (int i = 0; i < n; i++) { fprintf(f, "{"); for (int k = 0; k < RU_W * RU_H; k++) fprintf(f, "%d,", m[i][k]); fprintf(f, "},\n"); }
    fprintf(f, "};\n");
    letras(f, m, n);
    fclose(f);
    return 0;
}
