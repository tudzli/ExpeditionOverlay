// Rumores do Atlas na tela: com a janelinha "Island Rumours" à vista, nota e efeito ao lado de cada frase.
// Só fotografa e desenha; não clica nem pega o foco. Incluir em ExpeditionOverlay.c depois de fotografar().
#include "rumores.h"
static HWND janela_rumor;
// Ritmo (ms): o relógio bate a cada RU_PASSO. Sem a janelinha, a tela só é fotografada quando o mouse para (e mais duas vezes
// logo depois, para a janelinha que demora a abrir) ou, de resto, a cada RU_PROCURA. Ver onde o mouse está não custa nada.
enum { RU_PASSO = 100, RU_VISTA = 150, RU_PROCURA = 1200 };
static HDC ru_dc; static HBITMAP ru_bmp, ru_nada; static uint8_t *ru_px; static int ru_w, ru_h;
static Rumores ru_visto; static Rumor ru_itens[RU_LISTA]; static int ru_n;
static float ru_s = 1;

static void ru_arquivo(char *nome, const char *fim) { strcpy(nome, fim); } // sem caminho: cai na pasta de dados, como as opções
static void ru_carregar_lista(void) { // relida toda vez que a janelinha aparece: a edição vale sem reabrir
    static char t[8192]; char nome[MAX_PATH];
    ru_n = 0; ru_lista(RU_PADRAO, ru_itens, &ru_n);
    memset(ru_era, 0, sizeof ru_era); // a lista pode ter mudado: ler de novo
    ru_arquivo(nome, "rumores.txt");
    FILE *f = fopen(nome, "rb");
    if (f) { t[fread(t, 1, sizeof t - 1, f)] = 0; ru_lista(t, ru_itens, &ru_n); }
    else if ((f = fopen(nome, "wb"))) fputs(RU_PADRAO, f);
    if (f) fclose(f);
}
static void ru_soltar(void) { if (ru_bmp) { SelectObject(ru_dc, ru_nada); DeleteObject(ru_bmp); } ru_bmp = NULL; ru_px = NULL; ru_w = ru_h = 0; }
static int ru_foto(int x, int y, int w, int h, int larg, int alt) { // parte da tela do jogo, no lugar dela numa foto do tamanho do jogo
    if (larg != ru_w || alt != ru_h) {
        ru_soltar();
        if (!ru_dc) ru_dc = CreateCompatibleDC(NULL);
        BITMAPINFO b = {.bmiHeader = {sizeof(BITMAPINFOHEADER), larg, -alt, 1, 32, BI_RGB, 0, 0, 0, 0, 0}};
        ru_bmp = CreateDIBSection(ru_dc, &b, DIB_RGB_COLORS, (void **)&ru_px, NULL, 0);
        if (!ru_bmp) { ru_w = ru_h = 0; return 0; }
        ru_nada = SelectObject(ru_dc, ru_bmp); ru_w = larg; ru_h = alt;
    }
    if (x < 0) w += x, x = 0;
    if (y < 0) h += y, y = 0;
    if (x + w > larg) w = larg - x;
    if (y + h > alt) h = alt - y;
    POINT o = {0, 0}; ClientToScreen(jogo, &o);
    HDC d = GetDC(NULL);
    BOOL ok = BitBlt(ru_dc, x, y, w, h, d, o.x + x, o.y + y, SRCCOPY);
    ReleaseDC(NULL, d);
    GdiFlush();
    return ok;
}
// O recorte já guardado é desta mesma frase? Passa pela mesma extração da tela, então um pixel de diferença não engana.
static int ru_mesmo(const char *nome, const uint8_t *tela) {
    static uint8_t b[840 * 120 * 4]; static float outra[RU_W * RU_H]; // recorte de até 3 x 1080p
    BITMAPFILEHEADER cab; BITMAPINFOHEADER inf; RumorLinha l;
    FILE *f = fopen(nome, "rb");
    if (!f) return 0;
    int ok = fread(&cab, sizeof cab, 1, f) == 1 && fread(&inf, sizeof inf, 1, f) == 1 && inf.biBitCount == 32 && inf.biWidth >= 100 && inf.biWidth <= 840 && inf.biHeight <= -20 && inf.biHeight >= -120;
    ok = ok && fread(b, (size_t)inf.biWidth * -inf.biHeight * 4, 1, f) == 1;
    fclose(f);
    if (!ok) return 0;
    Imagem im = {b, inf.biWidth, -inf.biHeight, inf.biWidth * 4};
    return ru_escrita(&im, inf.biWidth / 280.f, 140, 20.f - DESLOC[0], 0, outra, &l) && ru_ncc(outra, tela, RU_W * RU_H) > .8f;
}
// Frase sem modelo: guarda o recorte em rumores\ (na pasta de dados) para o usuário mandar. Só depois de duas leituras iguais, e uma vez só.
static void ru_guardar(int i) {
    enum { MAX_REC = 30 };
    static uint8_t antes[RU_MAX][RU_W * RU_H], feito[RU_MAX][RU_W * RU_H], agora[RU_W * RU_H];
    int estavel = ru_ncc(ru_telas[i], antes[i], RU_W * RU_H) > .9f;
    for (int k = 0; k < RU_W * RU_H; k++) antes[i][k] = agora[k] = (uint8_t)ru_telas[i][k];
    if (!estavel || ru_ncc(ru_telas[i], feito[i], RU_W * RU_H) > .9f) return;
    memcpy(feito[i], agora, sizeof agora);
    char pasta[MAX_PATH], nome[MAX_PATH + 32];
    ru_arquivo(pasta, "rumores");
    CreateDirectoryA(pasta, NULL);
    int livre = 0;
    for (int num = 1; num <= MAX_REC; num++) {
        snprintf(nome, sizeof nome, "%s\\desconhecido-%02d.bmp", pasta, num);
        if (GetFileAttributesA(nome) == INVALID_FILE_ATTRIBUTES) { if (!livre) livre = num; }
        else if (ru_mesmo(nome, agora)) return;
    }
    if (!livre) return;
    snprintf(nome, sizeof nome, "%s\\desconhecido-%02d.bmp", pasta, livre);
    int x = ru_visto.cx - (int)(140 * ru_s), y = ru_visto.l[i].y - (int)(20 * ru_s), w = (int)(280 * ru_s), h = (int)(40 * ru_s);
    if (x < 0 || y < 0 || x + w > ru_w || y + h > ru_h) return;
    BITMAPFILEHEADER cab = {0x4D42, (DWORD)(54 + w * h * 4), 0, 0, 54};
    BITMAPINFOHEADER inf = {sizeof inf, w, -h, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
    FILE *s = fopen(nome, "wb");
    if (!s) return;
    fwrite(&cab, sizeof cab, 1, s); fwrite(&inf, sizeof inf, 1, s);
    for (int j = 0; j < h; j++) fwrite(ru_px + ((size_t)(y + j) * ru_w + x) * 4, 4, w, s);
    fclose(s);
}
// Vale a pena fotografar a tela inteira agora?
static int ru_hora_de_procurar(void) {
    static POINT antes, visto; static DWORD quando; static int extra;
    POINT p = {0, 0}; GetCursorPos(&p);
    int parado = abs(p.x - antes.x) <= 3 && abs(p.y - antes.y) <= 3;
    antes = p;
    DWORD agora = GetTickCount(), passou = agora - quando;
    if (parado && (abs(p.x - visto.x) > 3 || abs(p.y - visto.y) > 3)) { visto = p; extra = 2; }
    else if (!(extra == 2 && passou >= 250) && !(extra == 1 && passou >= 450) && passou < RU_PROCURA) return 0;
    else if (extra) extra--;
    quando = agora;
    return 1;
}
static void ru_esconder(void) {
    if (!ru_visto.ok) return;
    ru_visto.ok = 0;
    ShowWindow(janela_rumor, SW_HIDE);
}
enum { RU_LARG = 330 };
static void ru_desenhar(HWND h) {
    PAINTSTRUCT ps; RECT t; GetClientRect(h, &t);
    HDC dc = BeginPaint(h, &ps);
    bloco(dc, t, L"", CHAVE, 0, 0);
    SelectObject(dc, fonte);
    RECT w; GetWindowRect(h, &w);
    POINT o = {0, 0}; ClientToScreen(jogo, &o);
    int esquerda = w.left - o.x < ru_visto.cx; // à esquerda da janelinha, o texto encosta nela
    for (int i = 0; i < ru_visto.n; i++) {
        wchar_t s[128] = L""; COLORREF c = FRACO;
        const Rumor *r = ru_item(ru_itens, ru_n, ru_visto.l[i].frase);
        if (r) {
            wchar_t nota[8] = L"", efeito[96] = L"";
            MultiByteToWideChar(CP_UTF8, 0, r->nota, -1, nota, 8);
            MultiByteToWideChar(CP_UTF8, 0, ingles ? r->en : r->pt, -1, efeito, 96);
            swprintf(s, 128, L"%ls: %ls", nota, efeito);
            c = *nota == L'S' || *nota == L'A' ? VERDE : *nota == L'B' ? RGB(240, 215, 80) : *nota == L'C' ? LARANJA : *nota == L'D' || *nota == L'F' ? RGB(240, 90, 80) : FRACO;
        } else wcscpy(s, T(L"?: rumor não reconhecido", L"?: unknown rumour"));
        int y = o.y + ru_visto.l[i].y - w.top - px(11);
        SIZE z; GetTextExtentPoint32W(dc, s, (int)wcslen(s), &z);
        int larg = z.cx + px(16) < t.right ? z.cx + px(16) : t.right, x = esquerda ? t.right - larg : 0;
        bloco(dc, (RECT){x, y, x + larg, y + px(22)}, s, FUNDO, c, DT_CENTER);
    }
    EndPaint(h, &ps);
}
static void ru_mostrar(void) {
    POINT o = {0, 0}; RECT c; ClientToScreen(jogo, &o); GetClientRect(jogo, &c);
    int w = px(RU_LARG), meia = (int)(195 * ru_s), x = ru_visto.cx + meia, y = ru_visto.cy + (int)(20 * ru_s);
    if (x + w > c.right) x = ru_visto.cx - meia - w; // sem espaço à direita: vai para a esquerda
    int h = (int)(120 * ru_s) + px(48);
    SetWindowPos(janela_rumor, HWND_TOPMOST, o.x + x, o.y + y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(janela_rumor, NULL, FALSE);
}
// Uma olhada. Devolve em quantos ms olhar de novo.
static UINT olhar_rumores(void) {
    RECT c; GetClientRect(jogo, &c);
    if (c.bottom < 600) { ru_esconder(); return RU_PROCURA; }
    if (!ru_visto.ok && !ru_hora_de_procurar()) return RU_PASSO;
    float s = c.bottom / 1080.f;
    Imagem im; int cx = ru_visto.cx, cy = ru_visto.cy, achou = 0;
    if (ru_visto.ok && c.right == ru_w && c.bottom == ru_h && ru_foto(cx - (int)(200 * s), cy - (int)(30 * s), (int)(400 * s), (int)(180 * s), c.right, c.bottom)) {
        im = (Imagem){ru_px, ru_w, ru_h, ru_w * 4};
        achou = ru_continua(&im, s, &cx, &cy);
    }
    if (!achou) { // apareceu agora, ou mudou de lugar: procura na tela inteira
        if (!ru_foto(0, 0, c.right, c.bottom, c.right, c.bottom)) { ru_esconder(); return RU_PASSO; }
        im = (Imagem){ru_px, ru_w, ru_h, ru_w * 4};
        achou = ru_achar(&im, s, &cx, &cy);
    }
    if (!achou) { ru_esconder(); return RU_PASSO; }
    if (!ru_visto.ok) ru_carregar_lista();
    static int leituras; // nas primeiras, a janelinha pode estar abrindo: nada de reaproveitar o que foi lido
    if (!ru_visto.ok) leituras = 0;
    if (leituras < 3) leituras++, memset(ru_era, 0, sizeof ru_era);
    Rumores r; ru_ler(&im, s, cx, cy, ru_itens, ru_n, &r); ru_s = s;
    static POINT onde; POINT o = {0, 0}; ClientToScreen(jogo, &o);
    int mudou = o.x != onde.x || o.y != onde.y || !ru_visto.ok || r.n != ru_visto.n || abs(r.cx - ru_visto.cx) > 1 || abs(r.cy - ru_visto.cy) > 1;
    for (int i = 0; !mudou && i < r.n; i++) mudou = strcmp(r.l[i].frase, ru_visto.l[i].frase) || abs(r.l[i].y - ru_visto.l[i].y) > 2;
    if (mudou) { onde = o; ru_visto = r; ru_mostrar(); }
    for (int i = 0; i < r.n; i++) if (!r.l[i].frase[0]) ru_guardar(i);
    return RU_VISTA;
}
