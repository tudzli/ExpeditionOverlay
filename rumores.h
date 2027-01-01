// Rumores do Atlas: acha a janelinha "Uncharted Waters / Island Rumours" pelo cabeçalho e reconhece cada frase inteira.
// Tudo em unidades de 1080p (s = altura do jogo / 1080). Incluir depois de nucleo.h.
#ifdef GERANDO_RUMORES // o gerador usa as mesmas contas do programa, antes de os modelos existirem
enum { CAB_W = 165, CAB_H = 24, RU_W = 200, RU_H = 30, N_MODELOS_RUMOR = 0, N_GLIFOS = 0 };
static const uint8_t modelo_cab[CAB_W * CAB_H], modelo_rumor[1][RU_W * RU_H]; static const int largura_rumor[1];
typedef struct { char letra; uint8_t origem, w; uint16_t ini; } Glifo; static const Glifo glifo[1]; static const uint8_t glifo_px[1];
#else
#include "rumor_modelos.h"
#endif

static const int DESLOC[3] = {38, 77, 119}; // do meio do cabeçalho ao meio de cada linha
enum { RU_MAX = 3, RU_FAIXA = 270, RU_ALT = 38, RU_PASSO3 = 3, RU_CANDIDATOS = 12 };
#define RU_CAB_MIN .72f   // nota do cabeçalho
#define RU_FRASE_MIN .80f // abaixo disso a frase é "?": melhor não dizer que dizer errado
// Frase sem modelo, montada letra por letra: nota mínima, folga sobre a segunda colocada, nota das 3 piores letras e parte da frase com letra conhecida.
#define RU_MONTA_MIN .78f
#define RU_MONTA_FOLGA .12f
#define RU_MONTA_PIORES .50f
#define RU_MONTA_COBRE .70f
#define RU_TINTA .58f // tinta: abaixo desta parte do fundo
#define RU_GRAO 20     // o grão do pergaminho, que não é letra
#ifndef RU_PULAR
#define RU_PULAR(origem) 0 // os testes usam para deixar uma frase de fora
#endif
typedef struct { int y, w, x0, y0, x1, y1; float nota; char frase[48]; } RumorLinha; // frase vazia = não reconhecida; x0..y1 = recorte da escrita, em px
typedef struct { int ok, cx, cy, n; RumorLinha l[RU_MAX]; } Rumores;    // cx, cy = meio do cabeçalho, em px

static float ru_lum(const Imagem *im, float x, float y) {
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x > im->w - 2) x = (float)(im->w - 2);
    if (y > im->h - 2) y = (float)(im->h - 2);
    int i = (int)x, j = (int)y; float a = x - i, b = y - j;
    const uint8_t *p = im->px + (size_t)j * im->passo + i * 4, *q = p + im->passo;
#define L_(p) ((p)[0] * .114f + (p)[1] * .587f + (p)[2] * .299f)
    return (L_(p) * (1 - a) + L_(p + 4) * a) * (1 - b) + (L_(q) * (1 - a) + L_(q + 4) * a) * b;
#undef L_
}
// Um ponto em unidades de 1080p; em telas maiores, média de 2x2.
static float ru_ponto(const Imagem *im, float s, float u, float v) {
    if (s <= 1.4f) return ru_lum(im, (u + .5f) * s - .5f, (v + .5f) * s - .5f);
    float t = 0;
    for (int k = 0; k < 4; k++) t += ru_lum(im, (u + .25f + .5f * (k & 1)) * s - .5f, (v + .25f + .5f * (k >> 1)) * s - .5f);
    return t / 4;
}
static float ru_ncc(const float *a, const uint8_t *m, int n) { // correlação normalizada
    float sa = 0, sm = 0, aa = 0, mm = 0, am = 0;
    for (int i = 0; i < n; i++) { float x = a[i], y = m[i]; sa += x; sm += y; aa += x * x; mm += y * y; am += x * y; }
    float d = (aa - sa * sa / n) * (mm - sm * sm / n);
    return d > 1 ? (am - sa * sm / n) / sqrtf(d) : 0;
}
#ifndef __AVX2__
static void ru_recorte(const Imagem *im, float s, float u0, float v0, float *d) { // o cabeçalho com canto em (u0, v0)
    for (int j = 0; j < CAB_H; j++) for (int i = 0; i < CAB_W; i++) d[j * CAB_W + i] = ru_ponto(im, s, u0 + i, v0 + j);
}
#endif /* ! __AVX2__ */
// Melhor encaixe do cabeçalho com canto em volta de (*u, *v).
#ifdef __AVX2__
typedef uint8_t v8b_ __attribute__((vector_size(8)));
#endif /* __AVX2__ */
static float ru_ajustar(const Imagem *im, float s, int *u, int *v) {
    enum { R = 3 }; // até 3 pontos para cada lado
#ifndef __AVX2__
    float buf[CAB_W * CAB_H], melhor = -1; int bu = *u, bv = *v;
#else /* __AVX2__ */
    float melhor = -1; int bu = *u, bv = *v; enum { G = CAB_W + 2 * R }; static float g[(CAB_H + 2 * R) * G]; // um recorte só, com folga: os 49 lugares usam os mesmos pontos
    for (int j = 0; j < CAB_H + 2 * R; j++) for (int i = 0; i < G; i++) g[j * G + i] = ru_ponto(im, s, (float)(*u - R) + i, (float)(*v - R) + j);
    int sm = 0, mm = 0; for (int i = 0; i < CAB_W * CAB_H; i++) sm += modelo_cab[i], mm += modelo_cab[i] * modelo_cab[i];
#endif /* __AVX2__ */
    for (int dv = -R; dv <= R; dv++) for (int du = -R; du <= R; du++) {
#ifndef __AVX2__
        ru_recorte(im, s, (float)(*u + du), (float)(*v + dv), buf);
        float n = ru_ncc(buf, modelo_cab, CAB_W * CAB_H);
#else /* __AVX2__ */
        vf a = {0}, aa = {0}, am = {0}; float sa = 0, saa = 0, sam = 0; const int N = CAB_W * CAB_H;
        for (int j = 0; j < CAB_H; j++) {
            const float *p = g + (j + dv + R) * G + du + R; const uint8_t *q = modelo_cab + j * CAB_W; int i = 0;
            for (; i + 8 <= CAB_W; i += 8) { vf x, y; v8b_ c; memcpy(&x, p + i, 32); memcpy(&c, q + i, 8); y = __builtin_convertvector(c, vf); a += x; aa += x * x; am += x * y; }
            for (; i < CAB_W; i++) { sa += p[i]; saa += p[i] * p[i]; sam += p[i] * q[i]; }
        }
        for (int k = 0; k < 8; k++) sa += a[k], saa += aa[k], sam += am[k];
        float d = (saa - sa * sa / N) * (mm - (float)sm * sm / N), n = d > 1 ? (sam - sa * sm / N) / sqrtf(d) : 0;
#endif /* __AVX2__ */
        if (n > melhor) melhor = n, bu = *u + du, bv = *v + dv;
    }
    *u = bu; *v = bv;
    return melhor;
}
// Procura o cabeçalho na tela inteira: primeiro 3x menor, depois confere os melhores lugares.
static int ru_achar(const Imagem *im, float s, int *cx, int *cy) {
    enum { MW = CAB_W / RU_PASSO3, MH = CAB_H / RU_PASSO3 };
    int w = (int)(im->w / s) / RU_PASSO3, h = (int)(im->h / s) / RU_PASSO3;
    if (w <= MW || h <= MH) return 0;
    float *g = malloc((size_t)w * h * sizeof *g);
    uint32_t *soma = calloc((size_t)(w + 1) * (h + 1), 4), *quad = calloc((size_t)(w + 1) * (h + 1), 4);
    if (!g || !soma || !quad) { free(g); free(soma); free(quad); return 0; }
#ifdef __AVX2__
    static float lin[2][8192], fra[8192]; static int col[8192];
    if (im->w > 8192 || w * 2 > 8192) { free(g); free(soma); free(quad); return 0; }
    for (int x = 0; x < w * 2; x++) { float X = (x / 2 * 3 + .75f + 1.5f * (x & 1)) * s - .5f; if (X < 0) X = 0; if (X > im->w - 2) X = (float)(im->w - 2); col[x] = (int)X; fra[x] = X - col[x]; }
#endif /* __AVX2__ */
    for (int y = 0; y < h; y++) {
        uint32_t a = 0, b = 0;
#ifdef __AVX2__
        for (int k = 0; k < 2; k++) { // a luz de cada linha uma vez só
            float Y = (y * 3 + .75f + 1.5f * k) * s - .5f; if (Y < 0) Y = 0; if (Y > im->h - 2) Y = (float)(im->h - 2);
            int j = (int)Y; float f = Y - j; const uint8_t *p = im->px + (size_t)j * im->passo; int i = 0;
            for (; i + 8 <= im->w; i += 8) { vi c = v_ler(p + i * 4), d = v_ler(p + im->passo + i * 4); vf r = (v_f(V_B(c)) * .114f + v_f(V_G(c)) * .587f + v_f(V_R(c)) * .299f) * (1 - f) + (v_f(V_B(d)) * .114f + v_f(V_G(d)) * .587f + v_f(V_R(d)) * .299f) * f; memcpy(lin[k] + i, &r, 32); }
            for (; i < im->w; i++) { const uint8_t *c = p + i * 4, *d = c + im->passo; lin[k][i] = (c[0] * .114f + c[1] * .587f + c[2] * .299f) * (1 - f) + (d[0] * .114f + d[1] * .587f + d[2] * .299f) * f; }
        }
#endif /* __AVX2__ */
        for (int x = 0; x < w; x++) {
            float t = 0;
#ifndef __AVX2__
            for (int k = 0; k < 4; k++) t += ru_lum(im, (x * 3 + .75f + 1.5f * (k & 1)) * s - .5f, (y * 3 + .75f + 1.5f * (k >> 1)) * s - .5f);
#else /* __AVX2__ */
            for (int k = 0; k < 2; k++) { int i = col[x * 2 + k]; float f = fra[x * 2 + k]; t += (lin[0][i] + lin[1][i]) * (1 - f) + (lin[0][i + 1] + lin[1][i + 1]) * f; }
#endif /* __AVX2__ */
            int c = (int)(t / 4 + .5f); g[y * w + x] = (float)c; a += c; b += c * c;
            soma[(y + 1) * (w + 1) + x + 1] = soma[y * (w + 1) + x + 1] + a; quad[(y + 1) * (w + 1) + x + 1] = quad[y * (w + 1) + x + 1] + b;
        }
    }
    float m[MW * MH], mm = 0, media = 0;
    for (int j = 0; j < MH; j++) for (int i = 0; i < MW; i++) {
        int t = 0;
        for (int q = 0; q < 9; q++) t += modelo_cab[(j * 3 + q / 3) * CAB_W + i * 3 + q % 3];
        m[j * MW + i] = t / 9.f; media += t / 9.f;
    }
    media /= MW * MH;
    for (int k = 0; k < MW * MH; k++) m[k] -= media, mm += m[k] * m[k];
    struct { float n; int x, y; } c[RU_CANDIDATOS] = {0};
#define SOMA(t) (t[(y + MH) * (w + 1) + x + MW] - t[y * (w + 1) + x + MW] - t[(y + MH) * (w + 1) + x] + t[y * (w + 1) + x])
    for (int y = 0; y + MH <= h; y++) for (int x = 0; x + MW <= w; x++) {
        float sa = (float)(uint32_t)SOMA(soma), med = sa / (MW * MH);
        if (med < 70 || med > 200) continue; // o cabeçalho é claro: o mar e a moldura nem são comparados
        float var = (float)(uint32_t)SOMA(quad) - sa * med;
        if (var < 150.f * MW * MH) continue;
        float am = 0;
#ifndef __AVX2__
        for (int j = 0; j < MH; j++) { const float *p = g + (y + j) * w + x; for (int i = 0; i < MW; i++) am += p[i] * m[j * MW + i]; }
#else /* __AVX2__ */
        vf A = {0};
        for (int j = 0; j < MH; j++) { const float *p = g + (y + j) * w + x, *q = m + j * MW; int i = 0; for (; i + 8 <= MW; i += 8) { vf a, b; memcpy(&a, p + i, 32); memcpy(&b, q + i, 32); A += a * b; } for (; i < MW; i++) am += p[i] * q[i]; }
        for (int k = 0; k < 8; k++) am += A[k];
#endif /* __AVX2__ */
        float n = am / sqrtf(var * mm);
        if (n < .35f) continue;
        int pior = 0, perto = -1;
        for (int k = 0; k < RU_CANDIDATOS; k++) {
            if (c[k].n > 0 && abs(c[k].x - x) <= 4 && abs(c[k].y - y) <= 2) perto = k;
            if (c[k].n < c[pior].n) pior = k;
        }
        if (perto >= 0) pior = perto;
        if (n > c[pior].n) c[pior].n = n, c[pior].x = x, c[pior].y = y;
    }
#undef SOMA
    free(g); free(soma); free(quad);
    float melhor = 0; int bu = 0, bv = 0;
    for (int k = 0; k < RU_CANDIDATOS; k++) {
        if (c[k].n <= 0) continue;
        int u = c[k].x * 3, v = c[k].y * 3;
        float n = ru_ajustar(im, s, &u, &v);
        if (n > melhor) melhor = n, bu = u, bv = v;
    }
    if (melhor < RU_CAB_MIN) return 0;
    *cx = (int)((bu + CAB_W / 2) * s + .5f); *cy = (int)((bv + CAB_H / 2) * s + .5f);
    return 1;
}
// A janelinha continua onde estava? Ajusta alguns pixels.
static int ru_continua(const Imagem *im, float s, int *cx, int *cy) {
    int u = (int)(*cx / s + .5f) - CAB_W / 2, v = (int)(*cy / s + .5f) - CAB_H / 2;
    if (ru_ajustar(im, s, &u, &v) < RU_CAB_MIN) return 0;
    *cx = (int)((u + CAB_W / 2) * s + .5f); *cy = (int)((v + CAB_H / 2) * s + .5f);
    return 1;
}
// A escrita de uma linha do pergaminho, recortada em RU_W x RU_H em volta do meio dela. 0 = linha vazia.
static int ru_escrita(const Imagem *im, float s, float cu, float cv, int k, float *tela, RumorLinha *l) {
    static float g[RU_ALT][RU_FAIXA];
    float u0 = cu - RU_FAIXA / 2, v0 = cv + DESLOC[k] - RU_ALT / 2;
    int hist[256] = {0};
    for (int j = 0; j < RU_ALT; j++) for (int i = 0; i < RU_FAIXA; i++) { g[j][i] = ru_ponto(im, s, u0 + i, v0 + j); hist[(int)g[j][i] & 255]++; }
    int fundo = 255, n = 0;
    while (fundo > 0 && (n += hist[fundo]) < RU_ALT * RU_FAIXA / 4) fundo--; // o pergaminho: o quarto mais claro
    if (fundo < 90) return 0; // não é pergaminho
    // O pergaminho escurece nos cantos (mais na 3ª linha): o fundo é medido coluna a coluna, e tinta é o que está bem abaixo dele.
    float base[RU_FAIXA], liso[RU_FAIXA];
    for (int i = 0; i < RU_FAIXA; i++) {
        float c[RU_ALT];
        for (int j = 0; j < RU_ALT; j++) { float x = g[j][i]; int k = j; while (k && c[k - 1] > x) c[k] = c[k - 1], k--; c[k] = x; }
        base[i] = c[RU_ALT * 4 / 5];
    }
    for (int i = 0; i < RU_FAIXA; i++) {
        float t = 0; int q = 0;
        for (int k = i - 4; k <= i + 4; k++) if (k >= 0 && k < RU_FAIXA) t += base[k], q++;
        liso[i] = t / q > 40 ? t / q : 40;
    }
    int linha[RU_ALT] = {0}, coluna[RU_FAIXA] = {0}, x0 = 0, x1 = -1, y0 = 0, y1 = -1, total = 0, maior = 0;
    for (int j = 0; j < RU_ALT; j++) for (int i = 0; i < RU_FAIXA; i++) linha[j] += g[j][i] < liso[i] * RU_TINTA;
    // A escrita é o bloco de linhas seguidas com mais tinta; o risco que separa as frases fica de fora.
    for (int j = 0, ini = -1, soma = 0; j <= RU_ALT; j++) {
        int tem = j < RU_ALT && linha[j] >= 3 && linha[j] < RU_FAIXA * 2 / 5;
        if (tem) { if (ini < 0) ini = j, soma = 0; soma += linha[j]; }
        else if (ini >= 0) { if (j - ini >= 8 && soma > maior) maior = soma, y0 = ini, y1 = j - 1; ini = -1; }
    }
    for (int j = y0; j <= y1; j++) for (int i = 0; i < RU_FAIXA; i++) coluna[i] += g[j][i] < liso[i] * RU_TINTA;
    // Na largura vale o bloco com mais tinta: sujeira ou sombra longe das palavras não estica a frase.
    for (int i = 0, ini = -1, fim = 0, soma = 0; i <= RU_FAIXA; i++) {
        if (i < RU_FAIXA && coluna[i] >= 2) { if (ini < 0) ini = i, soma = 0; fim = i; soma += coluna[i]; }
        else if (ini >= 0 && (i == RU_FAIXA || i - fim > 16)) { if (soma > total) total = soma, x0 = ini, x1 = fim; ini = -1; }
    }
    if (total < 90 || x1 - x0 < 30 || y1 - y0 < 8) return 0;
    float mx = u0 + (x0 + x1 + 1) / 2.f, my = v0 + (y0 + y1 + 1) / 2.f;
    for (int j = 0; j < RU_H; j++) for (int i = 0; i < RU_W; i++) {
        int c = (int)(mx - RU_W / 2 + i - u0);
        float f = liso[c < 0 ? 0 : c >= RU_FAIXA ? RU_FAIXA - 1 : c], d = (f - ru_ponto(im, s, mx - RU_W / 2 + i, my - RU_H / 2 + j)) * 255 / f - RU_GRAO;
        tela[j * RU_W + i] = d > 0 ? d : 0;
    }
    l->w = x1 - x0 + 1; l->y = (int)((cv + DESLOC[k]) * s + .5f);
    l->x0 = (int)((u0 + x0 - 4) * s); l->x1 = (int)((u0 + x1 + 5) * s); l->y0 = (int)((v0 + y0 - 4) * s); l->y1 = (int)((v0 + y1 + 5) * s);
    return 1;
}
// ---------- a lista: nota e efeito de cada rumor (notas: exphelper.net) ----------
enum { RU_LISTA = 40 };
typedef struct { char frase[48], nota[4], pt[64], en[64]; } Rumor;
static const char *const RU_PADRAO =
    "# Atlas rumours. Grades: exphelper.net\n"
    "# in-game phrase|grade (S A B C D F)|effect in Portuguese|effect in English\n"
    "Fallen Stars|S|runestones (Perfect Flux / Aldur's Saga)|runestones (Perfect Flux / Aldur's Saga)\n"
    "Cold as ice|A|expedição antiga|ancient expedition\n"
    "Nothin' to drink|A|óleo|oil\n"
    "Sulphite!|A|mais raridade|more rarity\n"
    "Endless cliffs|A|raridade e Rogue Exiles|rarity and Rogue Exiles\n"
    "Unknown ruins|B|Precursor Leylines|Precursor Leylines\n"
    "Warm but risky|B|experiência, Beyond, hoards|experience, Beyond, hoards\n"
    "Somethin' fishy|C|ouro|gold\n"
    "Bleak and awful|C|strongboxes|strongboxes\n"
    "It's dry at least|D|monstros mais fortes|stronger monsters\n"
    "Wild, roaming free|D|Azmeri Spirits|Azmeri Spirits\n"
    "Crazed chieftain|A|gema de suporte Lineage (Rakiata)|Lineage support gem (Rakiata)\n"
    "All that glitters|B|mapa de ouro|gold map\n"
    "A good fellow|D|único Moment of Zen (Seer)|Moment of Zen unique (Seer)\n"
    "Reflective waters|F|único, bases de anel (Kalandra)|unique, ring bases (Kalandra)\n"
    "Almost paradise|F|único, só experiência|unique, experience only\n"
    "Stardrinker|A|chefe Uhtred|Uhtred boss\n"
    "Origin of the fall|B|chefe Olroth|Olroth boss\n"
    "End of the circle|D|chefe Medved|Medved boss\n"
    "Last to fall|F|chefe Vorana|Vorana boss\n";
// A frase de cada modelo, na ordem de rumor_modelos.h. Só estas o programa reconhece.
static const char *const RU_FRASE_MODELO[] = {"It's dry at least", "Cold as ice", "Nothin' to drink", "Sulphite!", "Bleak and awful", "End of the circle", "Endless cliffs", "Warm but risky", "Unknown ruins"};
#ifndef GERANDO_RUMORES
_Static_assert(sizeof RU_FRASE_MODELO / sizeof *RU_FRASE_MODELO == N_MODELOS_RUMOR, "uma frase para cada modelo");
#endif
// Outras grafias vistas nos guias: valem a mesma linha da lista.
static const char *const RU_GRAFIA[][2] = {{"Fallen stars", "Fallen Stars"}, {"Crazed Chieftain", "Crazed chieftain"}, {"Wild roaming free", "Wild, roaming free"}, {"The last to fall", "Last to fall"}};

static void ru_campo(char *d, size_t max, const char *a, const char *b) { // sem espaços nas pontas, sem cortar letra acentuada no meio
    while (a < b && (*a == ' ' || *a == '\t')) a++;
    while (b > a && (b[-1] == ' ' || b[-1] == '\t' || b[-1] == '\r')) b--;
    size_t n = (size_t)(b - a);
    if (n >= max) { n = max - 1; while (n && ((uint8_t)a[n] & 0xC0) == 0x80) n--; }
    memcpy(d, a, n); d[n] = 0;
}
// Lê o texto da lista por cima do que já está em v: linha repetida troca a anterior.
static void ru_lista(const char *t, Rumor *v, int *n) {
    if (!strncmp(t, "\xEF\xBB\xBF", 3)) t += 3; // marca do Bloco de Notas
    while (*t) {
        const char *fim = strchr(t, '\n'); if (!fim) fim = t + strlen(t);
        const char *p[5] = {t}; int k = 1;
        for (const char *c = t; c < fim && k < 4; c++) if (*c == '|') p[k++] = c + 1;
        if (*t != '#' && k >= 3) {
            Rumor r;
            ru_campo(r.frase, sizeof r.frase, p[0], p[1] - 1);
            ru_campo(r.nota, sizeof r.nota, p[1], p[2] - 1);
            ru_campo(r.pt, sizeof r.pt, p[2], k > 3 ? p[3] - 1 : fim);
            if (k > 3) ru_campo(r.en, sizeof r.en, p[3], fim); else strcpy(r.en, r.pt);
            int i = 0;
            while (i < *n && strcmp(v[i].frase, r.frase)) i++;
            if (*r.frase && i < RU_LISTA) { v[i] = r; if (i == *n) ++*n; }
        }
        t = *fim ? fim + 1 : fim;
    }
}
static const Rumor *ru_item(const Rumor *v, int n, const char *frase) {
    for (int i = 0; *frase && i < n; i++) if (!strcmp(v[i].frase, frase)) return &v[i];
    return NULL;
}

// ---------- frase sem modelo: montada com as letras recortadas das que têm ----------
enum { RU_BASE = 22, RU_BASE_MIN = 20, RU_BASE_MAX = 26, RU_LETRAS = 48, RU_FIM = RU_W + 24, RU_ESPACO = 6 };
typedef struct { float nota, piores, cobre; } Montagem;
static int ru_falta(char c) { // largura provável das letras que nenhum print tem ainda
    return c == 'A' ? 13 : c == 'O' ? 12 : c == 'R' || c == 'T' ? 11 : c == 'F' || c == 'L' || c == 'g' ? 10 : c == ',' ? 5 : 9;
}
static float ru_letra(const float *tela, float (*cache)[RU_W], int g, int p, int b) { // nota de uma letra na coluna p
    int w = glifo[g].w;
    if (p < 0 || p + w > RU_W) return 0;
    if (cache[g][p] > -1.5f) return cache[g][p];
    const uint8_t *m = glifo_px + glifo[g].ini * RU_H;
    float sa = 0, sm = 0, aa = 0, mm = 0, am = 0;
    for (int y = 0; y < RU_H; y++) {
        int yy = y + b - RU_BASE;
        for (int x = 0; x < w; x++) {
            float a = yy >= 0 && yy < RU_H ? tela[yy * RU_W + p + x] : 0, c = m[y * w + x];
            sa += a; sm += c; aa += a * a; mm += c * c; am += a * c;
        }
    }
    int n = w * RU_H;
    float d = (aa - sa * sa / n) * (mm - sm * sm / n);
    return cache[g][p] = d > 1 ? (am - sa * sm / n) / sqrtf(d) : 0;
}
// O melhor jeito de escrever a frase sobre a linha lida, com a linha de base em b.
static void ru_montar(const float *tela, int ow, const char *frase, int b, float (*cache)[RU_W], Montagem *r) {
    char le[RU_LETRAS]; int esp[RU_LETRAS], n = 0, sp = 0, fim = (int)strlen(frase);
    while (fim && frase[fim - 1] == '.') fim--;
    for (int i = 0; i <= fim && n < RU_LETRAS; i++) {
        char c = i < fim ? frase[i] : fim && frase[fim - 1] == '!' ? 0 : '.'; // '.' é o "..." do fim
        if (!c) break;
        if (c == ' ') { sp = RU_ESPACO; continue; }
        le[n] = c; esp[n] = sp; sp = 0; n++;
    }
    *r = (Montagem){0};
    float esperada = 0;
    for (int i = 0; i < n; i++) {
        int soma = 0, q = 0;
        for (int g = 0; g < N_GLIFOS; g++) if (glifo[g].letra == le[i] && !RU_PULAR(glifo[g].origem)) soma += glifo[g].w, q++;
        esperada += esp[i] + (q ? (float)soma / q : (float)ru_falta(le[i]));
    }
    if (!n || fabsf(esperada - ow) > 14) return;
    static float st[RU_LETRAS][RU_FIM]; static int16_t qual[RU_LETRAS][RU_FIM], antes[RU_LETRAS][RU_FIM], col[RU_LETRAS][RU_FIM];
    float xl = RU_W / 2 - ow / 2.f, xr = xl + ow;
    for (int i = 0; i < n; i++) {
        for (int e = 0; e < RU_FIM; e++) st[i][e] = -1e9f;
        int tem = 0;
        for (int g = 0; g < N_GLIFOS; g++) tem += glifo[g].letra == le[i] && !RU_PULAR(glifo[g].origem);
        for (int g = tem ? 0 : -1; g < (tem ? N_GLIFOS : 0); g++) { // g = -1: letra desconhecida, só ocupa lugar
            if (g >= 0 && (glifo[g].letra != le[i] || RU_PULAR(glifo[g].origem))) continue;
            int w = g < 0 ? ru_falta(le[i]) : glifo[g].w;
            for (int a = 0; a < (i ? RU_FIM : 1); a++) {
                if (i && st[i - 1][a] < -1e8f) continue;
                int lo = i ? a + esp[i] - 2 : (int)xl - 3, hi = i ? a + esp[i] + 2 : (int)xl + 3;
                int folga = g < 0 ? 4 : 0; // a largura da letra desconhecida é só um palpite
                for (int p = lo; p <= hi; p++) for (int e = p + w - folga; e <= p + w + folga; e++) {
                    if (p < 0 || e >= RU_FIM) continue;
                    float v = (i ? st[i - 1][a] - .3f * abs(p - a - esp[i]) : 0) + (g < 0 ? 0 : ru_letra(tela, cache, g, p, b) * w);
                    if (v > st[i][e]) st[i][e] = v, qual[i][e] = (int16_t)g, antes[i][e] = (int16_t)a, col[i][e] = (int16_t)p;
                }
            }
        }
    }
    int melhor = -1;
    for (int e = 0; e < RU_FIM; e++) if (fabsf(e - xr) <= 5 && st[n - 1][e] > -1e8f && (melhor < 0 || st[n - 1][e] > st[n - 1][melhor])) melhor = e;
    if (melhor < 0) return;
    // Desenha a frase montada e compara inteira, sem as colunas das letras desconhecidas.
    static float comp[RU_W * RU_H]; uint8_t usa[RU_W] = {0};
    memset(comp, 0, sizeof comp);
    float pior[3] = {2, 2, 2}; int conhecida = 0, total = 0, letras = 0;
    for (int i = n - 1, e = melhor; i >= 0; i--) {
        int g = qual[i][e], p = col[i][e], a = antes[i][e], w = e - p;
        total += w;
        if (g >= 0) {
            conhecida += w; letras++;
            float v = ru_letra(tela, cache, g, p, b);
            for (int k = 0; k < 3; k++) if (v < pior[k]) { float t = pior[k]; pior[k] = v; v = t; }
            const uint8_t *m = glifo_px + glifo[g].ini * RU_H;
            for (int x = 0; x < w && p + x < RU_W; x++) {
                usa[p + x] = 1;
                for (int y = 0; y < RU_H; y++) {
                    int yy = y + b - RU_BASE;
                    if (yy >= 0 && yy < RU_H && m[y * w + x] > comp[yy * RU_W + p + x]) comp[yy * RU_W + p + x] = m[y * w + x];
                }
            }
        }
        if (i && esp[i]) for (int x = a; x < p && x < RU_W; x++) if (x >= 0) usa[x] = 1; // o vão entre palavras também conta
        e = a;
    }
    if (letras < 3) return;
    float sa = 0, sm = 0, aa = 0, mm = 0, am = 0; int q = 0;
    for (int x = 0; x < RU_W; x++) if (usa[x]) for (int y = 0; y < RU_H; y++) {
        float u = tela[y * RU_W + x], v = comp[y * RU_W + x];
        sa += u; sm += v; aa += u * u; mm += v * v; am += u * v; q++;
    }
    if (!q) return;
    float d = (aa - sa * sa / q) * (mm - sm * sm / q);
    r->nota = d > 1 ? (am - sa * sm / q) / sqrtf(d) : 0;
    r->piores = (pior[0] + pior[1] + pior[2]) / 3;
    r->cobre = (float)conhecida / total;
}
enum { RU_GRAFIAS = sizeof RU_GRAFIA / sizeof *RU_GRAFIA };
// Todas as frases da lista tentam; só vale a que ganhar com folga.
static void ru_compor(const float *tela, RumorLinha *l, const Rumor *v, int n) {
    static float cache[N_GLIFOS ? N_GLIFOS : 1][RU_W];
    static Montagem de[RU_LISTA];
    memset(de, 0, sizeof de);
    for (int b = RU_BASE_MIN; b <= RU_BASE_MAX; b++) {
        for (int g = 0; g < N_GLIFOS; g++) for (int p = 0; p < RU_W; p++) cache[g][p] = -2;
        for (int k = 0; k < n + RU_GRAFIAS; k++) {
            int i = k; const char *f;
            if (k < n) f = v[k].frase;
            else {
                f = RU_GRAFIA[k - n][0];
                const Rumor *dono = ru_item(v, n, RU_GRAFIA[k - n][1]);
                if (!dono) continue;
                i = (int)(dono - v);
            }
            Montagem m; ru_montar(tela, l->w, f, b, cache, &m);
            if (m.nota > de[i].nota) de[i] = m;
        }
    }
    int a = -1; float segunda = 0;
    for (int i = 0; i < n; i++) if (a < 0 || de[i].nota > de[a].nota) a = i;
    if (a < 0) return;
    for (int i = 0; i < n; i++) if (i != a && de[i].nota > segunda) segunda = de[i].nota;
    l->nota = de[a].nota;
    if (de[a].nota >= RU_MONTA_MIN && de[a].nota - segunda >= RU_MONTA_FOLGA && de[a].piores >= RU_MONTA_PIORES && de[a].cobre >= RU_MONTA_COBRE)
        strcpy(l->frase, v[a].frase);
}
// Primeiro o modelo da frase inteira; sem ele, a montagem por letras.
static void ru_reconhecer(const float *tela, RumorLinha *l, const Rumor *v, int n) {
    static float d[RU_W * RU_H];
    int id = -1; l->nota = 0; l->frase[0] = 0;
    for (int m = 0; m < N_MODELOS_RUMOR; m++) {
        if (RU_PULAR(m) || abs(l->w - largura_rumor[m]) > 6) continue;
        for (int dy = -2; dy <= 2; dy++) for (int dx = -2; dx <= 2; dx++) {
            for (int j = 0; j < RU_H; j++) for (int i = 0; i < RU_W; i++) {
                int x = i + dx, y = j + dy;
                d[j * RU_W + i] = x >= 0 && y >= 0 && x < RU_W && y < RU_H ? tela[y * RU_W + x] : 0;
            }
            float c = ru_ncc(d, modelo_rumor[m], RU_W * RU_H);
            if (c > l->nota) l->nota = c, id = m;
        }
    }
    if (id >= 0 && l->nota >= RU_FRASE_MIN) strcpy(l->frase, RU_FRASE_MODELO[id]);
    else ru_compor(tela, l, v, n);
}
static float ru_telas[RU_MAX][RU_W * RU_H]; // a escrita de cada linha da última leitura
static uint8_t ru_lida[RU_MAX][RU_W * RU_H]; static RumorLinha ru_era[RU_MAX]; // a mesma escrita não é lida de novo
static void ru_ler(const Imagem *im, float s, int cx, int cy, const Rumor *v, int n, Rumores *r) {
    memset(r, 0, sizeof *r); r->ok = 1; r->cx = cx; r->cy = cy;
    for (int k = 0; k < RU_MAX; k++) {
        RumorLinha l = {0}; int i = r->n; float *tela = ru_telas[i];
        if (!ru_escrita(im, s, cx / s, cy / s, k, tela, &l)) continue;
        if (abs(l.w - ru_era[i].w) <= 1 && ru_ncc(tela, ru_lida[i], RU_W * RU_H) > .99f) { l.nota = ru_era[i].nota; strcpy(l.frase, ru_era[i].frase); }
        else {
            ru_reconhecer(tela, &l, v, n); ru_era[i] = l;
            for (int p = 0; p < RU_W * RU_H; p++) ru_lida[i][p] = (uint8_t)tela[p];
        }
        r->l[r->n++] = l;
    }
}
