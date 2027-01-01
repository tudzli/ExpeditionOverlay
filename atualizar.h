// Atualização pelo GitHub Releases. Nada aqui mexe em janela: quem chama decide quando e mostra o resultado.
// Só HTTPS, só o repositório abaixo, e o exe baixado tem de bater com o tamanho e o SHA-256 que o GitHub informa.
// Ligar com -lbcrypt (já vem no Windows).
#include <bcrypt.h>
#ifndef ATU_API // o teste aponta para um servidor local
#define ATU_API L"api.github.com"
#define ATU_SITE L"github.com"
#define ATU_PORTA INTERNET_DEFAULT_HTTPS_PORT
#define ATU_SEGURO WINHTTP_FLAG_SECURE
#endif
#define ATU_REPO L"tudzli/ExpeditionOverlay"
#define ATU_ARQUIVO "ExpeditionOverlay.exe" // nome do arquivo anexado em cada release
#define ATU_ARQUIVO_W L"ExpeditionOverlay.exe"
enum { ATU_MAXIMO = 32 << 20 };
static volatile LONG atu_recebido; // bytes já baixados, para a barra da abertura
typedef struct { int v[3]; char tag[24], sha[65]; size_t tamanho; } Release;

static DWORD atu_status; // código HTTP da última resposta; 0 = não houve resposta
// GET; devolve o corpo (com um 0 no fim) ou NULL. O redirecionamento do GitHub é seguido; de HTTPS para HTTP o Windows recusa.
static uint8_t *atu_get(const wchar_t *host, const wchar_t *caminho, size_t maximo, size_t *tam) {
    uint8_t *b = NULL; size_t n = 0, cabe = 0; int ok = 0;
    atu_status = 0;
    HINTERNET s = WinHttpOpen(L"ExpeditionOverlay", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, NULL, NULL, 0), c = NULL, r = NULL;
    if (s) { WinHttpSetTimeouts(s, 10000, 10000, 10000, 20000); c = WinHttpConnect(s, host, ATU_PORTA, 0); }
    if (c) r = WinHttpOpenRequest(c, L"GET", caminho, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, ATU_SEGURO);
    if (r && WinHttpSendRequest(r, WINHTTP_NO_ADDITIONAL_HEADERS, 0, NULL, 0, 0, 0) && WinHttpReceiveResponse(r, NULL)) {
        DWORD st = 0, t = sizeof st;
        WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &st, &t, NULL);
        atu_status = st;
        for (ok = st == 200; ok;) {
            if (n + 65536 > cabe) { size_t novo = cabe ? cabe * 2 : 1 << 18; uint8_t *m = cabe <= maximo ? realloc(b, novo + 1) : NULL; if (!m) { ok = 0; break; } b = m; cabe = novo; }
            DWORD li = 0;
            if (!WinHttpReadData(r, b + n, 65536, &li)) ok = 0;
            if (!li) break;
            n += li;
            InterlockedExchange(&atu_recebido, (LONG)n);
            if (n > maximo) ok = 0;
        }
    }
    if (r) WinHttpCloseHandle(r);
    if (c) WinHttpCloseHandle(c);
    if (s) WinHttpCloseHandle(s);
    if (!ok) { free(b); return NULL; }
    b[n] = 0; if (tam) *tam = n;
    return b;
}
// "v1.2.3" ou "1.2.3", e nada além disso (a etiqueta vira parte do endereço).
static int atu_numeros(const char *s, int *v) {
    if (*s == 'v') s++;
    for (int i = 0; i < 3; i++) {
        int d = 0; v[i] = 0;
        while (*s >= '0' && *s <= '9' && d < 5) v[i] = v[i] * 10 + *s++ - '0', d++;
        if (!d || *s != (i < 2 ? '.' : 0)) return 0;
        if (i < 2) s++;
    }
    return 1;
}
// Valor que vem depois de "chave": a partir de p; NULL se não houver.
static const char *atu_valor(const char *p, const char *chave) {
    size_t n = strlen(chave);
    for (; p && (p = strstr(p, chave)); p += n) {
        const char *q = p + n;
        while (*q == ' ' || *q == '\n') q++;
        if (*q != ':') continue;
        for (q++; *q == ' ' || *q == '\n';) q++;
        return q;
    }
    return NULL;
}
static int atu_texto(const char *q, char *d, int cabe) {
    int n = 0;
    if (!q || *q != '"') return 0;
    for (q++; *q && *q != '"' && n < cabe - 1; q++) d[n++] = *q;
    d[n] = 0;
    return *q == '"';
}
static int atu_ler(const char *j, Release *r) {
    memset(r, 0, sizeof *r);
    if (!atu_texto(atu_valor(j, "\"tag_name\""), r->tag, sizeof r->tag) || !atu_numeros(r->tag, r->v)) return 0;
    const char *p = strstr(j, "\"assets\""), *fim;
    for (; (p = atu_valor(p, "\"name\"")); ) { // o anexo com o nome certo; size e digest dele vêm antes do endereço
        char nome[64];
        if (!atu_texto(p, nome, sizeof nome) || strcmp(nome, ATU_ARQUIVO)) continue;
        if (!(fim = atu_valor(p, "\"browser_download_url\""))) return 0;
        const char *t = atu_valor(p, "\"size\""), *d = atu_valor(p, "\"digest\""); char dg[80];
        if (!t || t > fim || !d || d > fim || !atu_texto(d, dg, sizeof dg) || strncmp(dg, "sha256:", 7) || strlen(dg) != 71) return 0;
        r->tamanho = strtoul(t, NULL, 10); strcpy(r->sha, dg + 7);
        return r->tamanho > 0 && r->tamanho <= ATU_MAXIMO;
    }
    return 0;
}
// 1 = há versão mais nova, 0 = não há (ou o repositório ainda não tem release: 404), -1 = não deu para saber (sem internet, erro do servidor, resposta estranha).
static int atu_procurar(const char *atual, Release *r) {
    int a[3];
    char *j = (char *)atu_get(ATU_API, L"/repos/" ATU_REPO L"/releases/latest", 1 << 20, NULL);
    if (!j && atu_status == 404) return 0;
    int ok = j && atu_numeros(atual, a) && atu_ler(j, r);
    free(j);
    if (!ok) return -1;
    for (int i = 0; i < 3; i++) if (r->v[i] != a[i]) return r->v[i] > a[i];
    return 0;
}
static int atu_confere(const uint8_t *b, size_t n, const Release *r) {
    BCRYPT_ALG_HANDLE alg; uint8_t h[32]; char hex[65];
    if (n != r->tamanho || n < 2 || b[0] != 'M' || b[1] != 'Z') return 0;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, 0)) return 0;
    int ok = !BCryptHash(alg, NULL, 0, (PUCHAR)b, (ULONG)n, h, 32);
    BCryptCloseAlgorithmProvider(alg, 0);
    for (int i = 0; i < 32; i++) snprintf(hex + i * 2, 3, "%02x", h[i]);
    return ok && !_stricmp(hex, r->sha);
}
// Baixa para `destino` (um arquivo ao lado do exe). Só fica no disco se conferir. 1 = pronto.
static int atu_baixar(const Release *r, const wchar_t *destino) {
    wchar_t cam[200]; size_t n = 0;
    swprintf(cam, 200, L"/" ATU_REPO L"/releases/download/%hs/" ATU_ARQUIVO_W, r->tag);
    uint8_t *b = atu_get(ATU_SITE, cam, ATU_MAXIMO, &n);
    int ok = b && atu_confere(b, n, r);
    if (ok) {
        HANDLE f = CreateFileW(destino, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        DWORD e = 0;
        ok = f != INVALID_HANDLE_VALUE && WriteFile(f, b, (DWORD)n, &e, NULL) && e == n && FlushFileBuffers(f);
        if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
        if (!ok) DeleteFileW(destino);
    }
    free(b);
    return ok;
}
// Troca o exe em uso (o Windows deixa renomear um programa aberto) e abre o novo. O novo avisa com atu_avisar_que_abriu().
// Se não abrir, o antigo volta para o lugar. 1 = o novo está rodando: quem chamou deve fechar.
// Antes de chamar, soltar o mutex de instância única; se voltar 0, pegá-lo de novo.
#define ATU_EVENTO L"ExpeditionOverlayAtualizado"
static int atu_trocar(const wchar_t *exe, const wchar_t *novo, const wchar_t *velho) {
    DeleteFileW(velho);
    if (!MoveFileExW(exe, velho, MOVEFILE_REPLACE_EXISTING)) return 0;
    if (!MoveFileExW(novo, exe, MOVEFILE_COPY_ALLOWED | MOVEFILE_WRITE_THROUGH)) { MoveFileExW(velho, exe, MOVEFILE_REPLACE_EXISTING); return 0; } // copia se o exe estiver em outro disco
    HANDLE ev = CreateEventW(NULL, TRUE, FALSE, ATU_EVENTO);
    STARTUPINFOW si = {.cb = sizeof si}; PROCESS_INFORMATION pi; int ok = 0;
    wchar_t linha[MAX_PATH + 4]; swprintf(linha, MAX_PATH + 4, L"\"%ls\"", exe);
    if (ev && CreateProcessW(exe, linha, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        HANDLE h[2] = {ev, pi.hProcess};
        DWORD q = WaitForMultipleObjects(2, h, FALSE, 20000);
        ok = q == WAIT_OBJECT_0 || q == WAIT_TIMEOUT; // fechou antes de avisar = falhou; ainda rodando = deixa
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    }
    if (ev) CloseHandle(ev);
    if (!ok) { // volta o antigo mesmo que o novo tenha sumido (antivírus)
        if (!MoveFileExW(exe, novo, MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED)) DeleteFileW(exe);
        MoveFileExW(velho, exe, MOVEFILE_REPLACE_EXISTING); DeleteFileW(novo);
    } else SetFileAttributesW(velho, FILE_ATTRIBUTE_HIDDEN); // o exe pode estar na área de trabalho: a sobra não aparece
    return ok;
}
static void atu_avisar_que_abriu(void) {
    HANDLE ev = OpenEventW(EVENT_MODIFY_STATE, FALSE, ATU_EVENTO);
    if (ev) { SetEvent(ev); CloseHandle(ev); }
}
