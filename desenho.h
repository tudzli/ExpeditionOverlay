// Desenho da rota: uma janela transparente com o caminho pronto; andar no mapa só muda a janela de lugar.
enum { MAX_ICONES = 32 };
typedef struct { Rota r; Pedido p; float s, det[2]; int ok, sem_memoria, postos, restam, seta, budget, idx[MAX_REM]; } Resultado; // postos = explosivos já no mapa; restam e seta = o botão do jogo na partida (-1 = não li); budget = quantos dava para usar; idx = qual ícone do mapa é cada remnant
typedef struct { wchar_t t[24]; COLORREF c; int cheio; } Pedaco; // cheio = fundo na cor e letra preta
typedef struct { Pedaco valor, r[MAX_CASAS + 1]; int nr; COLORREF aro; } Rotulo; // o que se escreve em cima de um remnant: valor, e embaixo "6 Rag Reb"
static const COLORREF cor_perna[8] = {RGB(255, 214, 70), RGB(90, 200, 255), RGB(255, 140, 90), RGB(190, 150, 255), RGB(120, 230, 140), RGB(255, 120, 190), RGB(120, 240, 235), RGB(240, 240, 240)};
typedef struct { uint32_t *px; int w, h; } Tela32; // BGRA pré-multiplicado

static void misturar(Tela32 *t, int x, int y, COLORREF c, float a) {
    if (x < 0 || y < 0 || x >= t->w || y >= t->h || a <= 0) return;
    if (a > 1) a = 1;
    uint32_t *p = t->px + (size_t)y * t->w + x, v = *p, r = 0; int n[4] = {GetBValue(c), GetGValue(c), GetRValue(c), 255};
    for (int k = 0; k < 4; k++) r |= (uint32_t)(n[k] * a + ((v >> (8 * k)) & 255) * (1 - a) + .5f) << (8 * k);
    *p = r;
}
static void traco(Tela32 *t, float x, float y, float X, float Y, float raio, COLORREF c, float alfa) { // linha grossa; x = X e y = Y é um disco
    float dx = X - x, dy = Y - y, q = dx * dx + dy * dy;
    for (int j = (int)(fminf(y, Y) - raio - 1); j <= fmaxf(y, Y) + raio + 1; j++)
        for (int i = (int)(fminf(x, X) - raio - 1); i <= fmaxf(x, X) + raio + 1; i++) {
            float u = q > 0 ? ((i - x) * dx + (j - y) * dy) / q : 0; u = u < 0 ? 0 : u > 1 ? 1 : u;
            float d = hypotf(i - x - u * dx, j - y - u * dy);
            if (d < raio + .5f) misturar(t, i, j, c, alfa * (d < raio - .5f ? 1 : raio + .5f - d));
        }
}
static void apagar_disco(Tela32 *t, float x, float y, float raio) { // deixa o ícone do jogo à mostra: é por ele que o mapa é seguido
    for (int j = (int)(y - raio); j <= y + raio; j++) for (int i = (int)(x - raio); i <= x + raio; i++)
        if (i >= 0 && j >= 0 && i < t->w && j < t->h && hypotf(i - x, j - y) < raio) t->px[(size_t)j * t->w + i] = 0;
}
static void numero(Tela32 *t, float x, float y, float raio, int n, COLORREF c) {
    enum { N = 64 };
    traco(t, x, y, x, y, raio + 1.5f, RGB(0, 0, 0), 1); traco(t, x, y, x, y, raio, c, 1);
    HDC dc = CreateCompatibleDC(NULL); BITMAPINFO b = {.bmiHeader = {sizeof(BITMAPINFOHEADER), N, -N, 1, 32, BI_RGB, 0, 0, 0, 0, 0}}; uint32_t *p;
    HBITMAP m = CreateDIBSection(dc, &b, DIB_RGB_COLORS, (void **)&p, NULL, 0); HGDIOBJ v = SelectObject(dc, m);
    HFONT f = CreateFontW(-(int)(raio * 1.45f), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Segoe UI"); HGDIOBJ g = SelectObject(dc, f);
    memset(p, 0, N * N * 4); SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(255, 255, 255));
    wchar_t s[8]; swprintf(s, 8, L"%d", n); RECT r = {0, 0, N, N}; DrawTextW(dc, s, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE); GdiFlush();
    for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) misturar(t, (int)(x + .5f) + i - N / 2, (int)(y + .5f) + j - N / 2, RGB(0, 0, 0), ((p[j * N + i] >> 8) & 255) / 255.f);
    SelectObject(dc, g); SelectObject(dc, v); DeleteObject(f); DeleteObject(m); DeleteDC(dc);
}
// Uma linha de pedaços coloridos sobre fundo escuro, centrada em x, com o pé em y. Devolve a altura; *larg = a largura.
static float linha_texto(Tela32 *t, float x, float y, float s, const Pedaco *p, int n, int tam, int *larg) { // tam = altura da letra
    enum { W = 320, H = 40 }; float alt = (tam + 4) * s;
    HDC dc = CreateCompatibleDC(NULL); BITMAPINFO b = {.bmiHeader = {sizeof(BITMAPINFOHEADER), W, -H, 1, 32, BI_RGB, 0, 0, 0, 0, 0}}; uint32_t *q;
    HBITMAP m = CreateDIBSection(dc, &b, DIB_RGB_COLORS, (void **)&q, NULL, 0); HGDIOBJ v = SelectObject(dc, m);
    HFONT f = CreateFontW(-(int)(tam * s + .5f), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Segoe UI"); HGDIOBJ g = SelectObject(dc, f);
    memset(q, 0, W * H * 4); SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(255, 255, 255));
    int fim[MAX_CASAS + 1], X = (int)(4 * s); SIZE z;
    for (int i = 0; i < n; i++) { int l = (int)wcslen(p[i].t); GetTextExtentPoint32W(dc, p[i].t, l, &z); TextOutW(dc, X, ((int)alt - z.cy) / 2, p[i].t, l); fim[i] = X + z.cx + (int)(3 * s); X += z.cx + (int)((p[i].cheio ? 7 : 4) * s); }
    GdiFlush(); if (X > W) X = W;
    int x0 = (int)(x - X / 2.f), y0 = (int)(y - alt);
    for (int j = 0; j < (int)alt && j < H; j++) for (int i = 0, k = 0; i < X; i++) { while (k < n - 1 && i >= fim[k]) k++; int c = p[k].cheio; misturar(t, x0 + i, y0 + j, c ? p[k].c : RGB(20, 20, 26), c ? 1 : .88f); misturar(t, x0 + i, y0 + j, c ? 0 : p[k].c, ((q[j * W + i] >> 8) & 255) / 255.f); }
    SelectObject(dc, g); SelectObject(dc, v); DeleteObject(f); DeleteObject(m); DeleteDC(dc);
    *larg = X; return (float)(int)alt;
}
// Pinta a rota e entrega à janela. icones = todos os remnants do mapa, em u. Devolve o canto do desenho em *x0, *y0 (u) e marca `tinta`.
static void pintar_rota(HWND janela, const Resultado *q, const float (*icones)[2], const Rotulo *rot, int ni, float *x0, float *y0, uint8_t *tinta) {
    const Rota *r = &q->r; float s = q->s, a = 1e9f, b = 1e9f, c = -1e9f, d = -1e9f;
    for (int i = 0; i < r->nl; i++) { a = fminf(a, r->l[i].x); b = fminf(b, r->l[i].y); c = fmaxf(c, r->l[i].x); d = fmaxf(d, r->l[i].y); }
    for (int i = 0; i < ni; i++) if (*rot[i].valor.t) { a = fminf(a, icones[i][0]); b = fminf(b, icones[i][1]); c = fmaxf(c, icones[i][0]); d = fmaxf(d, icones[i][1]); }
    a = floorf(a - 60); b = floorf(b - 50); c += 60; d += 50; *x0 = a; *y0 = b;
    Tela32 t = {.w = (int)((c - a) * s), .h = (int)((d - b) * s)};
    HDC dc = CreateCompatibleDC(NULL); BITMAPINFO bi = {.bmiHeader = {sizeof(BITMAPINFOHEADER), t.w, -t.h, 1, 32, BI_RGB, 0, 0, 0, 0, 0}};
    HBITMAP m = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)&t.px, NULL, 0);
    if (!m) { DeleteDC(dc); return; }
    HGDIOBJ v = SelectObject(dc, m); memset(t.px, 0, (size_t)t.w * t.h * 4);
#define TX(X) (((X) - a) * s)
#define TY(Y) (((Y) - b) * s)
    for (int f = 0; f < 2; f++) for (int i = 1; i < r->nl; i++) { // cada trecho um pouco à direita do sentido dele: ida e volta não se cobrem
        float x = TX(r->l[i - 1].x), y = TY(r->l[i - 1].y), X = TX(r->l[i].x), Y = TY(r->l[i].y), n = hypotf(X - x, Y - y);
        if (n < 1) continue;
        float ox = -(Y - y) / n * 2.2f * s, oy = (X - x) / n * 2.2f * s;
        traco(&t, x + ox, y + oy, X + ox, Y + oy, (f ? 1.3f : 2.4f) * s, f ? cor_perna[r->l[i].perna % 8] : RGB(0, 0, 0), f ? .95f : .6f);
    }
    float ocup[2 * MAX_EXP + MAX_ICONES + 8][3]; int no = 0; // x, y e raio do que os números não podem tapar
#define OCUPA(X, Y, R) (ocup[no][0] = (X), ocup[no][1] = (Y), ocup[no++][2] = (R))
    for (int i = 0; i < ni && i < MAX_ICONES; i++) { apagar_disco(&t, TX(icones[i][0]), TY(icones[i][1]), 12 * s); OCUPA(icones[i][0], icones[i][1], 9); }
    apagar_disco(&t, TX(q->det[0]), TY(q->det[1]), 11 * s); OCUPA(q->det[0], q->det[1], 10);
    if (q->postos) OCUPA(q->p.det_x, q->p.det_y, 8); // continua do último explosivo posto
    float alvo[MAX_EXP + 1][2]; int cor[MAX_EXP + 1], na = 0; alvo[na][0] = q->p.det_x; alvo[na][1] = q->p.det_y; cor[na++] = -1;
    for (int i = 0; i < r->ne; i++) { // bolinha = só ligação; alvo de miolo branco = aqui estoura remnant, com o alcance em volta
        float x = r->e[i].x, y = r->e[i].y; int c = (na - 1) % 8, perto = 0;
        if (r->e[i].rem) {
            alvo[na][0] = x; alvo[na][1] = y; cor[na++] = c;
            for (int k = 0; k < 120; k++) misturar(&t, (int)TX(x + q->p.raio * cosf(k * .05236f)), (int)TY(y + q->p.raio * K_CHAO * sinf(k * .05236f)), cor_perna[c], .8f);
            for (int k = 0; k < ni; k++) perto |= hypotf(icones[k][0] - x, icones[k][1] - y) < 12;
            if (perto) continue; // em cima do próprio remnant: o ícone já é a marca
        }
        float g = r->e[i].rem ? 5 : 3.6f;
        traco(&t, TX(x), TY(y), TX(x), TY(y), (g + 1.3f) * s, RGB(0, 0, 0), 1); traco(&t, TX(x), TY(y), TX(x), TY(y), g * s, cor_perna[c], 1);
        if (r->e[i].rem) traco(&t, TX(x), TY(y), TX(x), TY(y), 2 * s, RGB(255, 255, 255), 1);
        OCUPA(x, y, g + 1);
    }
    for (int i = 0; i < na; i++) { // um número por explosivo que estoura remnant, no lado mais livre, sem esconder explosivo
        float X = alvo[i][0], Y = alvo[i][1], mx = 0, my = 0, folga = -1e9f;
        for (int k = 0; k < 24; k++) {
            float R = k < 12 ? 19 : 26, x = X + R * cosf(k * .5236f + .6f), y = Y + R * sinf(k * .5236f + .6f), f = 6 - k * .1f;
            for (int j = 0; j < ni; j++) if (*rot[j].valor.t) { float e = rot[j].nr ? 42 : 27; if (y < icones[j][1] + 1 && y > icones[j][1] - 2 - e && fabsf(x - icones[j][0]) < 36) f -= 8; } // ali vai o texto
            for (int j = 0; j < no; j++) { float d = hypotf(ocup[j][0] - x, ocup[j][1] - y) - ocup[j][2] - 10; if (d < 0) f += d * 2; }
            if (f > folga) { folga = f; mx = x; my = y; }
        }
        numero(&t, TX(mx), TY(my), 8.5f * s, i, cor[i] < 0 ? RGB(255, 255, 255) : cor_perna[cor[i]]); OCUPA(mx, my, 10);
    }
    for (int i = 0; i < ni; i++) if (*rot[i].valor.t) { // por último: o texto fica por cima das linhas
        float x = TX(icones[i][0]), pe = TY(icones[i][1] - 9), y = pe; int l1 = 0, l2 = 0;
        if (rot[i].nr) y -= linha_texto(&t, x, y, s, rot[i].r, rot[i].nr, 11, &l1);
        float topo = y - linha_texto(&t, x, y, s, &rot[i].valor, 1, 13, &l2);
        if (!rot[i].aro) continue;
        int e = s < 1.25f ? 2 : (int)(2 * s + .5f), l = l1 > l2 ? l1 : l2, x0 = (int)(x - l / 2.f) - e, x1 = x0 + l + 2 * e, y0 = (int)topo - e, y1 = (int)pe; // em volta; embaixo vai por dentro, para não descer sobre o ícone
        for (int v = y0; v < y1; v++) for (int u = x0; u < x1; u++) if (u < x0 + e || u >= x1 - e || v < y0 + e || v >= y1 - e) misturar(&t, u, v, rot[i].aro, 1);
    }
    GdiFlush();
    memset(tinta, 0, TAM_BITS);
    for (int y = 0; y < t.h; y++) for (int x = 0; x < t.w; x++) if (t.px[(size_t)y * t.w + x] >> 24) {
        int X = (int)(a + x / s) + ROX, Y = (int)(b + y / s) + ROY;
        for (int j = -2; j <= 2; j++) for (int i = -2; i <= 2; i++) if (X + i >= 0 && Y + j >= 0 && X + i < RW && Y + j < RH) PINTAR_TINTA(tinta, (size_t)(Y + j) * RW + X + i);
    }
    SIZE z = {t.w, t.h}; POINT o = {0, 0}; BLENDFUNCTION bf = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    UpdateLayeredWindow(janela, NULL, NULL, &z, dc, &o, 0, &bf, ULW_ALPHA);
    SelectObject(dc, v); DeleteObject(m); DeleteDC(dc);
}
