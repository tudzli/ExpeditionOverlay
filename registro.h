// Registro de erros: error-log.txt na pasta de dados. Fica só no PC, nada é enviado.
// Guarda as 10 últimas sessões (até 64 KB). Sem nomes, caminhos, texto do Client.txt ou imagem da tela.
//   E01 o programa caiu (código do Windows e ponto do código)
//   E02 a sessão anterior terminou sem fechar (antivírus, Gerenciador de Tarefas, queda de energia...)
//   E04 o Windows Defender detectou o programa nos últimos 30 dias (só o nome do alerta, a hora e a ação; sem caminho)
//   E10 captura da tela falhou   E20 Client.txt não achado   E30 preços não baixaram
//   E40 opções não gravadas      E50 atualização falhou
#include <winevt.h>
enum { REG_SESSOES = 10, REG_MAXIMO = 64 * 1024, REG_COPIA = 1800 }; // REG_COPIA cabe numa mensagem do Discord
typedef struct { DWORD marca, aberta, segundos, gdi, etapa; char inicio[40]; DWORD bloco[3]; } Sessao; // session.dat, em memória mapeada: sobrevive a um fim forçado
static Sessao sessao_solta, *sessao = &sessao_solta;
static wchar_t reg_arq[MAX_PATH];
static unsigned reg_ja; static ULONGLONG reg_t0;

static void reg_escrever(const char *s) {
    if (!*reg_arq) return;
    HANDLE f = CreateFileW(reg_arq, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    DWORD n; WriteFile(f, s, (DWORD)strlen(s), &n, NULL);
    CloseHandle(f);
}
static void reg_erro(int codigo, const char *texto) { // cada código uma vez por sessão: o arquivo não cresce
    DWORD erro = GetLastError();
    unsigned bit = 1u << (codigo / 10);
    if (reg_ja & bit) return;
    reg_ja |= bit;
    char s[200];
    int n = snprintf(s, sizeof s, "E%02d at %lus: %s", codigo, (unsigned long)((GetTickCount64() - reg_t0) / 1000), texto);
    if (codigo == 10 || codigo == 20 || codigo == 40) n += snprintf(s + n, sizeof s - n, " (Windows error %lu)", erro); // nos outros o número não diz nada
    snprintf(s + n, sizeof s - n, "\r\n");
    reg_escrever(s);
}
static const char *reg_etapa(DWORD e) { // o que estava sendo feito: mensagem << 16 | timer
    UINT m = e >> 16, t = e & 0xffff;
    if (!e) return "startup";
    if (m == WM_PAINT) return "drawing";
    if (m == WM_TIMER) return t == T_AREA ? "game check" : t == T_LER || t == T_JA || t == T_VIGIA || t == T_FOTO ? "reading screen" : t == T_MAPA ? "reading map" : t == T_ROTA ? "route" : t == T_RUMOR ? "rumors" : "timer";
    if (m == M_BANDEJA) return "tray menu";
    if (m == WM_LBUTTONDOWN || m == WM_LBUTTONUP || m == WM_MOUSEMOVE) return "mouse";
    return "idle";
}
static void reg_onde(char *q, int n, int a, int rota, int rede) { // "M310 panel reading | route: M510 | network: M810"
    int c = a ? snprintf(q, n, "M%03d %s", a, onde_nome(a)) : snprintf(q, n, "idle");
    if (rota) c += snprintf(q + c, n - c, " | route: M%03d %s", rota, onde_nome(rota));
    if (rede) snprintf(q + c, n - c, " | background: M%03d %s", rede, onde_nome(rede));
}
static LONG WINAPI reg_queda(EXCEPTION_POINTERS *x) {
    static LONG ja; static char s[300], modulo[MAX_PATH];
    if (InterlockedExchange(&ja, 1)) return EXCEPTION_CONTINUE_SEARCH;
    char *ponto = x->ExceptionRecord->ExceptionAddress; MEMORY_BASIC_INFORMATION mi = {0};
    const char *nome_ = "?";
    if (VirtualQuery(ponto, &mi, sizeof mi) && mi.AllocationBase && GetModuleFileNameA(mi.AllocationBase, modulo, MAX_PATH)) {
        char *b = strrchr(modulo, '\\'); nome_ = b ? b + 1 : modulo; // só o nome, sem a pasta
    }
    char onde[64]; reg_onde(onde, sizeof onde, onde_atual(), 0, 0); // a linha que caiu é a que está rodando isto
    snprintf(s, sizeof s, "E01 CRASH at %lus: 0x%08lX in %.60s+0x%llX | where: %s | step: %s | GDI %lu\r\n",
             (unsigned long)((GetTickCount64() - reg_t0) / 1000), x->ExceptionRecord->ExceptionCode, nome_,
             (unsigned long long)(mi.AllocationBase ? ponto - (char *)mi.AllocationBase : 0), onde, reg_etapa(sessao->etapa),
             GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS));
    reg_escrever(s);
    sessao->aberta = 0; // já está explicado: não vira E02 na próxima
    return EXCEPTION_CONTINUE_SEARCH; // o Windows segue como antes (Visualizador de Eventos)
}
// Fica com as últimas sessões, para a nova caber.
static void reg_aparar(void) {
    static char t[REG_MAXIMO + 1];
    HANDLE f = CreateFileW(reg_arq, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    LARGE_INTEGER tam_; DWORD n = 0;
    if (GetFileSizeEx(f, &tam_) && tam_.QuadPart > REG_MAXIMO) { LARGE_INTEGER p = {.QuadPart = -REG_MAXIMO}; SetFilePointerEx(f, p, NULL, FILE_END); }
    ReadFile(f, t, REG_MAXIMO, &n, NULL); CloseHandle(f); t[n] = 0;
    char *fica = t + n; int sessoes = 0;
    for (char *p = t + n; p-- > t; )
        if (!strncmp(p, "=== ", 4)) { if (t + n - p > REG_MAXIMO - 2048) break; fica = p; if (++sessoes == REG_SESSOES - 1) break; }
    f = CreateFileW(reg_arq, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    WriteFile(f, fica, (DWORD)(t + n - fica), &n, NULL); CloseHandle(f);
}
// Campo <Data Name='nome'>valor</Data> do XML de um evento.
static int reg_campo(const wchar_t *x, const wchar_t *nome_, char *q, int n) {
    wchar_t marca[48]; _snwprintf(marca, 48, L"Name='%ls'>", nome_); marca[47] = 0;
    const wchar_t *p = wcsstr(x, marca);
    *q = 0; if (!p) return 0;
    int i = 0;
    for (p += wcslen(marca); *p && *p != L'<' && i < n - 1; p++) q[i++] = *p >= 32 && *p < 127 ? (char)*p : '?';
    q[i] = 0;
    return i;
}
static int reg_e_nosso(const wchar_t *x) { // o arquivo detectado é um ExpeditionOverlay*.exe? (pasta com esse nome não conta)
    const wchar_t *p = wcsstr(x, L"Name='Path'>"), *fim = p ? wcschr(p, L'<') : NULL;
    while (fim && (p = wcsstr(p, L"\\ExpeditionOverlay")) && p < fim) {
        const wchar_t *q = ++p;
        while (q < fim && *q != L'\\' && *q != L';') q++;
        if (q - p > 4 && !_wcsnicmp(q - 4, L".exe", 4)) return 1;
    }
    return 0;
}
static DWORD WINAPI tarefa_defender(void *u) { ONDE(150); (void)u; // o registro do Defender é legível sem administrador
    static wchar_t x[8192]; static char ja[REG_MAXIMO + 1]; DWORD lido = 0;
    HANDLE f = CreateFileW(reg_arq, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (f != INVALID_HANDLE_VALUE) { ReadFile(f, ja, REG_MAXIMO, &lido, NULL); CloseHandle(f); }
    ja[lido] = 0;
    EVT_HANDLE r = EvtQuery(NULL, L"Microsoft-Windows-Windows Defender/Operational",
                            L"*[System[(EventID=1116 or EventID=1117) and TimeCreated[timediff(@SystemTime) <= 2592000000]]]",
                            EvtQueryChannelPath | EvtQueryReverseDirection); // o mais novo primeiro: a ação vem antes da detecção
    if (!r) return 0;
    EVT_HANDLE e; DWORD n; int vistos = 0, novos = 0; char feitas[8][32];
    while (vistos < 8 && novos < 3 && EvtNext(r, 1, &e, 2000, 0, &n)) {
        DWORD usado = 0, campos = 0;
        if (EvtRender(NULL, e, EvtRenderEventXml, sizeof x - sizeof *x, x, &usado, &campos) && usado < sizeof x) {
            x[usado / sizeof *x] = 0;
            char hora[32], nome_[80], acao[8], s[240];
            if (reg_e_nosso(x) && reg_campo(x, L"Detection Time", hora, 20)) { // 2026-01-31T10:20:30
                int repetida = 0;
                for (int i = 0; i < vistos; i++) if (!strcmp(feitas[i], hora)) repetida = 1;
                if (!repetida) {
                    strcpy(feitas[vistos++], hora);
                    hora[10] = ' ';
                    if (!strstr(ja, hora)) {
                        reg_campo(x, L"Threat Name", nome_, sizeof nome_); reg_campo(x, L"Action ID", acao, sizeof acao);
                        int a = atoi(acao);
                        snprintf(s, sizeof s, "E04 Windows Defender flagged this app: %s | detected %s UTC | action: %s\r\n", nome_, hora,
                                 a == 1 ? "cleaned" : a == 2 ? "quarantined" : a == 3 ? "removed" : a == 6 ? "allowed" : a == 10 ? "blocked" : "not recorded");
                        reg_escrever(s); novos++;
                    }
                }
            }
        }
        EvtClose(e);
    }
    EvtClose(r);
    return 0;
}
static void reg_iniciar(const wchar_t *pasta, const char *variante) {
    wchar_t dat[MAX_PATH];
    juntar_nome(reg_arq, pasta, L"\\error-log.txt"); juntar_nome(dat, pasta, L"\\session.dat");
    reg_t0 = GetTickCount64(); reg_ja = 0;
    HANDLE f = CreateFileW(dat, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_ALWAYS, 0, NULL);
    if (f != INVALID_HANDLE_VALUE) {
        HANDLE m = CreateFileMappingW(f, NULL, PAGE_READWRITE, 0, sizeof(Sessao), NULL);
        Sessao *v = m ? MapViewOfFile(m, FILE_MAP_WRITE, 0, 0, sizeof(Sessao)) : NULL;
        if (v) sessao = v;
        if (m) CloseHandle(m);
        CloseHandle(f);
    }
    reg_aparar();
    char s[420];
    if (sessao->marca == 0x31474552 && sessao->aberta) {
        char onde[160]; reg_onde(onde, sizeof onde, sessao->bloco[0], sessao->bloco[1], sessao->bloco[2]);
        snprintf(s, sizeof s, "E02 the session started %.39s ended without closing (antivirus can close or delete the app): ran %lus | where: %s | step: %s | GDI %lu\r\n", sessao->inicio, sessao->segundos, onde, reg_etapa(sessao->etapa), sessao->gdi);
        reg_escrever(s);
    }
    SYSTEMTIME h; GetLocalTime(&h);
    OSVERSIONINFOW so = {.dwOSVersionInfoSize = sizeof so};
    LONG (WINAPI *versao_so)(OSVERSIONINFOW *) = (void *)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion");
    if (versao_so) versao_so(&so);
    memset(sessao, 0, sizeof *sessao);
    snprintf(sessao->inicio, sizeof sessao->inicio, "%04d-%02d-%02d %02d:%02d", h.wYear, h.wMonth, h.wDay, h.wHour, h.wMinute);
    sessao->marca = 0x31474552; sessao->aberta = 1;
    blocos = sessao->bloco; onde_por(100);
    HDC d = GetDC(NULL); int dpi = GetDeviceCaps(d, LOGPIXELSX); ReleaseDC(NULL, d);
    snprintf(s, sizeof s, "=== %s | v%ls (build %s %s, %s) | Windows %lu.%lu | screen %dx%d %d%% x%d\r\n", sessao->inicio, VERSAO, __DATE__, __TIME__, variante,
             so.dwMajorVersion, so.dwBuildNumber, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), dpi * 100 / 96, GetSystemMetrics(SM_CMONITORS));
    reg_escrever(s);
    ULONG folga = 64 * 1024; SetThreadStackGuarantee(&folga); // para anotar também um estouro de pilha
    SetUnhandledExceptionFilter(reg_queda);
    HANDLE t = CreateThread(NULL, 0, tarefa_defender, NULL, 0, NULL); // fora da abertura: não atrasa o programa
    if (t) CloseHandle(t);
}
static void reg_fechar(void) { sessao->aberta = 0; }
static void reg_reabrir(void) { sessao->aberta = 1; }
// O fim do registro, a partir de um começo de sessão, no tamanho de uma mensagem.
static int reg_texto(char *q, int n) {
    static char t[REG_MAXIMO + 1]; DWORD lido = 0;
    HANDLE f = CreateFileW(reg_arq, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    ReadFile(f, t, REG_MAXIMO, &lido, NULL); CloseHandle(f); t[lido] = 0;
    char *de = NULL;
    for (char *p = t + lido; p-- > t; )
        if (!strncmp(p, "=== ", 4)) { if (t + lido - p >= n) break; de = p; }
    if (!de) de = (int)lido >= n ? t + lido - (n - 1) : t;
    int c = (int)strlen(de); if (c > n - 1) c = n - 1; memcpy(q, de, c); q[c] = 0;
    return c;
}
static int reg_copiar(HWND h) {
    HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, REG_COPIA);
    char *q = g ? GlobalLock(g) : NULL;
    if (!q) { if (g) GlobalFree(g); return 0; }
    int n = reg_texto(q, REG_COPIA); GlobalUnlock(g);
    if (n && OpenClipboard(h)) {
        EmptyClipboard();
        int ok = SetClipboardData(CF_TEXT, g) != NULL;
        CloseClipboard();
        if (ok) return 1;
    }
    GlobalFree(g);
    return 0;
}
