// Tela de abertura: mostra o trabalho que já acontece ao abrir (carregar, buscar atualização, preços) e some.
// A rede continua nas threads de sempre, que avisam a janela principal; aqui só se olha o estado delas, com prazo.
// Fundo e ícone vêm do ExpeditionOverlay.rc (arte\splash\fundo.bmp e arte\icone\app.ico).
enum { AB_L = 720, AB_A = 405, AB_PE = 96, T_ABRIR = 1 };
enum { AB_VERSAO, AB_PERGUNTA, AB_BAIXAR, AB_PRECOS, AB_PRONTO };
enum { PRAZO_VERSAO = 12000, PRAZO_PERGUNTA = 15000, PRAZO_PARADO = 30000, PRAZO_PRECOS = 25000, LER_PRONTO = 500, LER_AVISO = 2000 };
static HWND splash; static HBITMAP fundo; static HFONT ab_grande, ab_media;
#define AB_AZUL RGB(105, 175, 255)
static int ab_fase, ab_fim, ab_fechou; // ab_fim = pode abrir o app; ab_fechou = X ou Esc
static DWORD ab_desde; static float ab_barra; static LONG ab_recebido; static wchar_t ab_passo[96], ab_aviso[128];

static RECT ab_x(void) { return caixa(AB_L - 36, 8, 28, 28); }
static RECT ab_botao(int i) { return caixa(i ? AB_L - 164 : AB_L - 304, 336, i ? 140 : 132, 28); } // 0 = Atualizar, 1 = Agora não
static void ab_mostrar(const wchar_t *passo, float barra) {
    if (passo) swprintf(ab_passo, 96, L"%ls", passo);
    if (barra > ab_barra) ab_barra = barra > 1 ? 1 : barra; // a barra nunca volta
    InvalidateRect(splash, NULL, FALSE); UpdateWindow(splash);
}
static void ab_ir(int fase, const wchar_t *passo, float barra) { ab_fase = fase; ab_desde = GetTickCount(); ab_mostrar(passo, barra); }
static void ab_precos(void) { ab_ir(AB_PRECOS, T(L"Atualizando preços do mercado", L"Updating market prices"), .7f); }
// Um passo da abertura; chamado várias vezes por segundo.
static void ab_andar(void) {
    DWORD ha = GetTickCount() - ab_desde;
    if (ab_fase == AB_VERSAO) {
        if (atu_ocupado == 1 && ha < PRAZO_VERSAO) return;
        if (atualizacao == HA_VERSAO_NOVA && pode_trocar()) { // instalar só com o seu clique, como o botão de sempre
            wchar_t t[96]; swprintf(t, 96, T(L"Versão %ls disponível. Atualizar agora?", L"Version %ls is available. Update now?"), versao_nova);
            ab_ir(AB_PERGUNTA, t, .4f);
        } else {
            if (atu_ocupado == 1 || atualizacao == NAO_VERIFICOU) wcscpy(ab_aviso, T(L"Não deu para buscar atualização agora", L"Could not check for updates right now"));
            ab_precos();
        }
    } else if (ab_fase == AB_PERGUNTA) {
        if (ha >= PRAZO_PERGUNTA) ab_precos(); else ab_mostrar(NULL, 0); // o número no botão anda
    } else if (ab_fase == AB_BAIXAR) {
        if (atu_falhou) { wcscpy(ab_aviso, T(L"Não atualizou. Abrindo a versão atual", L"Update failed. Opening the current version")); ab_precos(); return; }
        if (atu_ocupado != 2) { ab_precos(); return; }
        LONG n = atu_recebido;
        if (n != ab_recebido) { ab_recebido = n; ab_desde = GetTickCount(); }
        else if (ha >= PRAZO_PARADO) { wcscpy(ab_aviso, T(L"Download parado. Abrindo a versão atual", L"Download stalled. Opening the current version")); atu_desistiu = 1; ab_precos(); return; }
        float f = atu_release.tamanho ? (float)n / atu_release.tamanho : 0; if (f > 1) f = 1;
        wchar_t t[96]; swprintf(t, 96, T(L"Baixando atualização (%d%%)", L"Downloading update (%d%%)"), (int)(f * 100));
        ab_mostrar(t, .4f + .3f * f);
    } else if (ab_fase == AB_PRECOS) {
        if (baixando && ha < PRAZO_PRECOS) return;
        if (baixando || falhou) wcscpy(ab_aviso, precos.quando ? T(L"Sem preços novos agora. Usando os salvos", L"No new prices right now. Using saved ones") : T(L"Sem preços agora. Usando valores de referência", L"No prices right now. Using reference values"));
        ab_ir(AB_PRONTO, T(L"Pronto", L"Ready"), 1);
    } else if (ab_fase == AB_PRONTO && ha >= (*ab_aviso ? LER_AVISO : LER_PRONTO)) ab_fim = 1;
}
static void ab_desenhar(HWND h) { ONDE(650);
    PAINTSTRUCT ps; RECT t; GetClientRect(h, &t);
    HDC d = BeginPaint(h, &ps), dc = CreateCompatibleDC(d), img = CreateCompatibleDC(d);
    HBITMAP b = CreateCompatibleBitmap(d, t.right, t.bottom), velho = SelectObject(dc, b);
    bloco(dc, t, L"", FUNDO, BRANCO, 0);
    BITMAP m;
    if (fundo && GetObjectW(fundo, sizeof m, &m)) {
        HGDIOBJ v = SelectObject(img, fundo);
        SetStretchBltMode(dc, HALFTONE); SetBrushOrgEx(dc, 0, 0, NULL);
        StretchBlt(dc, 0, 0, t.right, t.bottom, img, 0, 0, m.bmWidth, m.bmHeight, SRCCOPY);
        SelectObject(img, v);
    }
    SetBkMode(dc, TRANSPARENT);
#define AB_TEXTO(r, s, cor_, como) do { RECT q_ = r; SetTextColor(dc, cor_); DrawTextW(dc, s, -1, &q_, (como) | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX); } while (0)
    int pergunta = ab_fase == AB_PERGUNTA, larg = pergunta ? 370 : AB_L - 48;
    SelectObject(dc, ab_grande);
    AB_TEXTO(caixa(26, 20, 440, 44), L"ExpeditionOverlay", 0, DT_LEFT); // sombra
    AB_TEXTO(caixa(24, 18, 440, 44), L"ExpeditionOverlay", RGB(240, 240, 244), DT_LEFT);
    AB_TEXTO(caixa(AB_L - 40 + 2, 6, 28, 44), L"\u00d7", 0, DT_CENTER);
    AB_TEXTO(caixa(AB_L - 40, 4, 28, 44), L"\u00d7", RGB(240, 240, 244), DT_CENTER);
    SelectObject(dc, ab_media);
    wchar_t v[40]; swprintf(v, 40, T(L"Versão %ls", L"Version %ls"), VERSAO);
    AB_TEXTO(caixa(24, 60, 300, 20), v, RGB(175, 175, 185), DT_LEFT);
    if (*ab_aviso) AB_TEXTO(caixa(24, 324, larg, 20), ab_aviso, LARANJA, DT_LEFT);
    AB_TEXTO(caixa(24, 346, larg, 20), ab_passo, RGB(240, 240, 244), DT_LEFT);
    if (pergunta) {
        int resta = (int)(PRAZO_PERGUNTA - (GetTickCount() - ab_desde) + 999) / 1000; if (resta < 0) resta = 0;
        wchar_t nao[40]; swprintf(nao, 40, T(L"Agora não (%d)", L"Not now (%d)"), resta);
        SelectObject(dc, fonte);
        bloco(dc, ab_botao(0), T(L"Atualizar", L"Update"), AB_AZUL, 0, DT_CENTER);
        bloco(dc, ab_botao(1), nao, RGB(45, 45, 53), BRANCO, DT_CENTER);
    }
#undef AB_TEXTO
    RECT barra = caixa(24, 375, 672, 8);
    bloco(dc, barra, L"", RGB(45, 45, 53), 0, 0);
    barra.right = barra.left + (int)((barra.right - barra.left) * ab_barra + .5f);
    bloco(dc, barra, L"", AB_AZUL, 0, 0);
    BitBlt(d, 0, 0, t.right, t.bottom, dc, 0, 0, SRCCOPY);
    SelectObject(dc, velho); DeleteObject(b); DeleteDC(dc); DeleteDC(img); EndPaint(h, &ps);
}
static LRESULT CALLBACK ab_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    POINT p = {GET_X_LPARAM(l), GET_Y_LPARAM(l)};
    switch (m) {
    case WM_PAINT: ab_desenhar(h); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_TIMER: if (!ab_fim && !ab_fechou) ab_andar(); return 0;
    case WM_KEYDOWN: if (w == VK_ESCAPE) ab_fechou = 1; return 0;
    case WM_CLOSE: ab_fechou = 1; return 0;
    case WM_LBUTTONDOWN: {
        RECT x = ab_x(), sim = ab_botao(0), nao = ab_botao(1);
        if (PtInRect(&x, p)) ab_fechou = 1;
        else if (ab_fase == AB_PERGUNTA && PtInRect(&sim, p)) {
            ab_recebido = atu_recebido = 0;
            atualizar_programa(tela);
            ab_ir(AB_BAIXAR, T(L"Baixando atualização", L"Downloading update"), .4f);
        } else if (ab_fase == AB_PERGUNTA && PtInRect(&nao, p)) ab_precos();
        return 0;
    }
    }
    return DefWindowProcW(h, m, w, l);
}
// Degradê no pé da arte, onde ficam o texto e a barra (assim a imagem pode ser qualquer uma).
static void ab_escurecer(void) {
    DIBSECTION d;
    if (!fundo || GetObjectW(fundo, sizeof d, &d) != sizeof d || d.dsBm.bmBitsPixel != 24 || !d.dsBm.bmBits) return;
    int a = d.dsBm.bmHeight, pe = a * AB_PE / AB_A;
    static const int alvo[3] = {12, 8, 8}; // RGB 8,8,12 na ordem do bitmap (azul primeiro)
    for (int y = 0; y < pe; y++) { // y conta a partir de baixo: no último pixel a opacidade é 235/255
        uint8_t *l = (uint8_t *)d.dsBm.bmBits + (size_t)(d.dsBmih.biHeight > 0 ? y : a - 1 - y) * d.dsBm.bmWidthBytes;
        int op = 235 * (pe - y) / pe;
        for (int x = 0; x < d.dsBm.bmWidth * 3; x++) l[x] = (uint8_t)((l[x] * (255 - op) + alvo[x % 3] * op) / 255);
    }
}
static void ab_fontes(void) {
    ab_grande = CreateFontW(-px(32), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI Semibold");
    ab_media = CreateFontW(-px(15), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
}
static void ab_criar(HINSTANCE inst) {
    fundo = LoadImageW(inst, L"FUNDO", IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION);
    ab_escurecer();
    ab_fontes();
    WNDCLASSEXW c = {.cbSize = sizeof c, .lpfnWndProc = ab_proc, .hInstance = inst, .lpszClassName = L"ExpeditionOverlayAbertura", .hCursor = LoadCursor(NULL, IDC_ARROW),
                     .hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1)), .hIconSm = LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0)};
    RegisterClassExW(&c);
    MONITORINFO m = {.cbSize = sizeof m}; // no meio da tela onde o app vai aparecer
    GetMonitorInfoW(MonitorFromPoint(lugar_janela, MONITOR_DEFAULTTOPRIMARY), &m);
    int w = px(AB_L), h = px(AB_A);
    splash = CreateWindowExW(WS_EX_APPWINDOW, L"ExpeditionOverlayAbertura", L"ExpeditionOverlay", WS_POPUP | WS_SYSMENU,
                             (m.rcWork.left + m.rcWork.right - w) / 2, (m.rcWork.top + m.rcWork.bottom - h) / 2, w, h, NULL, NULL, inst, NULL);
    ShowWindow(splash, SW_SHOWNORMAL);
}
static void ab_tirar(void) {
    KillTimer(splash, T_ABRIR);
    if (GetForegroundWindow() == splash && IsWindow(jogo)) SetForegroundWindow(jogo); // devolve o foco ao jogo
    DestroyWindow(splash); splash = NULL;
    if (fundo) DeleteObject(fundo);
    DeleteObject(ab_grande); DeleteObject(ab_media);
    fundo = NULL;
}
// Fica até ficar pronto. 1 = abrir o app; 0 = fechado por você ou trocado pela versão nova.
static int ab_rodar(void) { ONDE(110);
    ab_ir(AB_VERSAO, T(L"Buscando atualização", L"Checking for updates"), .2f);
    SetTimer(splash, T_ABRIR, 50, NULL);
    for (MSG msg; !ab_fim && !ab_fechou;) {
        if (GetMessageW(&msg, NULL, 0, 0) <= 0) return 0;
        DispatchMessageW(&msg);
    }
    ab_tirar();
    return !ab_fechou;
}
