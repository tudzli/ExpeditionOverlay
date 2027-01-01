// Preços das recompensas (poe2scout). A recompensa de cada linha é decidida pelas runas dela, então não é preciso ler texto.
// Duas chamadas, em outra thread: com o programa aberto, sozinho a cada 5 minutos e pelo botão; os dois só no refúgio, na cidade ou com o jogo fechado.
#include <winhttp.h>
#include <time.h>
#include "receitas.h"
#ifndef HOST // o teste aponta para um servidor local
#define HOST L"api.poe2scout.com"
#define PORTA INTERNET_DEFAULT_HTTPS_PORT
#define SEGURO WINHTTP_FLAG_SECURE
#endif
enum { VALIDADE = 4 * 3600, ESPERA = 300, M_PRECOS = WM_APP + 1 };
typedef struct { float ex[N_RECEITAS], divine, chaos, liquid; long long quando; } Precos; // em Exalted; 0 = sem preço
static Precos precos; static char arq_precos[MAX_PATH], liga[64]; static HWND avisar;
static volatile LONG baixando; static int falhou; static long long tentou; // última busca, com ou sem sucesso

enum { DIVINE, EXALTED, CHAOS, N_MOEDAS };
static const wchar_t *nome_moeda[N_MOEDAS] = {L"div", L"ex", L"chaos"};
static int moeda; static float filtro = 1; // em que moeda mostrar, e a partir de quanto a recompensa tem prioridade
static float taxa(int m) { return m == DIVINE ? precos.divine > 0 ? precos.divine : 300 : m == CHAOS ? precos.chaos > 0 ? precos.chaos : 14 : 1; } // em Exalted
static int achar_receita(const int *r, int n) {
    for (int i = 0; i < N_RECEITAS; i++) {
        if (receita[i].n != n) continue;
        int k = 0;
        while (k < n && receita[i].r[k] == r[k]) k++;
        if (k == n) return i;
    }
    return -1;
}
// Valor em divines; -1 = não sei. *estimado = 1 quando não há preço do dia e vale a referência.
static float valor_receita(int i, int *estimado) {
    *estimado = 0;
    if (i < 0) return -1;
    if (precos.divine > 0 && precos.ex[i] > 0) return precos.ex[i] * receita[i].qtd / precos.divine;
    *estimado = 1;
    return receita[i].ref;
}
static void escrever_valor(wchar_t *s, int cabe, float v, int estimado) { // v em divines; escreve na moeda escolhida
    const wchar_t *q = estimado ? L"~" : L"";
    float u = v * taxa(DIVINE) / taxa(moeda);
    if (u < .01f) swprintf(s, cabe, L"<0.01 %ls", nome_moeda[moeda]);
    else swprintf(s, cabe, u >= 9.95f ? L"%ls%.0f %ls" : u >= .995f ? L"%ls%.1f %ls" : L"%ls%.2f %ls", q, u, nome_moeda[moeda]);
    for (wchar_t *p = s; *p && !ingles; p++) if (*p == '.') *p = ',';
}

// Copia o texto entre aspas em q, trocando os escapes do JSON. Devolve onde parou.
static const char *ler_nome(const char *q, char *nome, int cabe) {
    int n = 0;
    while (*q == ' ') q++;
    if (*q == '"') for (q++; *q && *q != '"'; q++) {
        unsigned c = (unsigned char)*q;
        if (c == '\\' && q[1] == 'u') { char h[5] = {0}; for (int i = 0; i < 4 && q[2 + i]; i++) h[i] = q[2 + i]; c = strtoul(h, NULL, 16); q += strlen(h) + 1; if (c == 0x2019) c = '\''; }
        else if (c == '\\' && q[1]) c = (unsigned char)*++q;
        if (n < cabe - 1) nome[n++] = (char)c;
    }
    nome[n] = 0;
    return q;
}
// Lê a lista de itens: objetos com "Text" (nome) e "CurrentPrice" (Exalted). Devolve quantos nomes reconheceu.
static int ler_resposta(const char *j, Precos *p) {
    int achados = 0;
    memset(p, 0, sizeof *p);
    for (const char *q = j; (q = strstr(q, "\"Text\":"));) {
        char nome[96];
        q = ler_nome(q + 7, nome, 96);
        const char *v = strstr(q, "\"CurrentPrice\":"), *outro = strstr(q, "\"Text\":");
        if (!v || (outro && outro < v)) continue;
        float ex = strtof(v + 15, NULL); // null vira 0
        if (!(ex > 0) || ex > 1e8f) continue;
        if (!strcmp(nome, "Divine Orb")) p->divine = ex;
        if (!strcmp(nome, "Chaos Orb")) p->chaos = ex;
        if (!strcmp(nome, "Liquid Verisium")) p->liquid = ex;
        if (!strcmp(nome, "Exalted Orb")) continue; // é a própria unidade
        for (int i = 0; i < N_RECEITAS; i++) if (!strcmp(nome, receita[i].nome)) { p->ex[i] = ex; achados++; }
    }
    for (int i = 0; i < N_RECEITAS; i++) if (!strcmp(receita[i].nome, "Exalted Orb")) p->ex[i] = 1;
    return p->divine > 0 ? achados : 0;
}
// Acerta os preços pelos pares da última hora, os mesmos da página Exchange do site e do Currency Exchange do jogo. O preço da
// lista de itens é uma média de todos os pares, e para o próprio Divine em Exalted ela sai uns 4% fora da troca direta.
// Aqui a taxa Divine/Exalted e Divine/Chaos é a direta, e cada item usa o par que mais girou; com pouco giro, fica a média.
static double campo(const char *o, const char *grupo, const char *nome) { const char *q = strstr(o, grupo); q = q ? strstr(q, nome) : NULL; return q ? strtod(q + strlen(nome), NULL) : 0; }
static void ler_pares(char *j, Precos *p) {
    static const char *moedas[N_MOEDAS] = {"Divine Orb", "Exalted Orb", "Chaos Orb"}; static const char ini_par[] = "{\"CurrencyExchangeSnapshotPairId\"";
    double um[N_MOEDAS] = {1}, melhor[N_RECEITAS + 1] = {0}, v[N_RECEITAS + 1]; float antes = p->divine;
    if (!(antes > 0)) return;
    for (int volta = 0; volta < 2; volta++) { // primeiro as taxas entre as três moedas, depois os itens
        for (char *q = strstr(j, ini_par), *f; q; q = f) {
            if ((f = strstr(q + 1, ini_par))) *f = 0; // um par de cada vez
            char a[2][96] = {"", ""}; const char *t; int m[2] = {-1, -1};
            for (int k = 0; k < 2; k++) if ((t = strstr(q, k ? "\"CurrencyTwo\":" : "\"CurrencyOne\":")) && (t = strstr(t, "\"Text\":"))) ler_nome(t + 7, a[k], 96);
            for (int k = 0; k < 2; k++) for (int i = 0; i < N_MOEDAS; i++) if (!strcmp(a[k], moedas[i])) m[k] = i;
            if (m[0] >= 0 || m[1] >= 0) {
                double n[2] = {campo(q, "\"CurrencyOneData\":", "\"VolumeTraded\":"), campo(q, "\"CurrencyTwoData\":", "\"VolumeTraded\":")};
                int k = m[0] < 0 ? 0 : 1; // k = o item, o outro lado é a moeda
                if (!volta && n[0] > 0 && n[1] > 0 && m[0] >= 0 && m[1] >= 0 && (m[0] == DIVINE || m[1] == DIVINE)) { int d = m[0] == DIVINE ? 0 : 1; if (n[d] >= 100) um[m[!d]] = n[d] / n[!d]; }
                if (volta && n[0] > 0 && n[1] > 0 && m[k] < 0) {
                    double girou = n[!k] * um[m[!k]]; // em divines
                    if (girou >= 20) for (int i = 0; i <= N_RECEITAS; i++) if (!strcmp(a[k], i < N_RECEITAS ? receita[i].nome : "Liquid Verisium") && girou > melhor[i]) { melhor[i] = girou; v[i] = girou / n[k]; }
                }
            }
            if (f) *f = '{';
        }
        if (um[EXALTED] <= 0 || um[CHAOS] <= 0 || 1 / um[EXALTED] > 2 * antes || 1 / um[EXALTED] < antes / 2) return; // sem a troca direta, fica como veio
    }
    double k = 1 / um[EXALTED] / antes; // tudo é guardado em Exalted; o valor em divines não muda
    for (int i = 0; i < N_RECEITAS; i++) {
        p->ex[i] = (float)(melhor[i] > 0 ? v[i] / um[EXALTED] : p->ex[i] * k);
        for (int m = 0; m < N_MOEDAS; m++) if (!strcmp(receita[i].nome, moedas[m])) p->ex[i] = (float)(um[m] / um[EXALTED]);
    }
    p->liquid = (float)(melhor[N_RECEITAS] > 0 ? v[N_RECEITAS] / um[EXALTED] : p->liquid * k);
    p->divine = (float)(1 / um[EXALTED]); p->chaos = (float)(um[CHAOS] / um[EXALTED]);
}
static char *buscar(const wchar_t *caminho) { // GET https://api.poe2scout.com<caminho>
    enum { MAXIMO = 16 << 20 };
    char *b = NULL; size_t n = 0, cabe = 0; int ok = 0;
    HINTERNET s = WinHttpOpen(L"ExpeditionOverlay (+https://github.com/tudzli/ExpeditionOverlay)", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, NULL, NULL, 0), c = NULL, r = NULL;
    if (s) {
        DWORD z = WINHTTP_DECOMPRESSION_FLAG_ALL;
        WinHttpSetOption(s, WINHTTP_OPTION_DECOMPRESSION, &z, sizeof z);
        DWORD sim = TRUE; WinHttpSetOption(s, 140, &sim, sizeof sim); // WINHTTP_OPTION_IPV6_FAST_FALLBACK: IPv6 quebrado cai para IPv4
        WinHttpSetTimeouts(s, 10000, 10000, 10000, 20000);
        c = WinHttpConnect(s, HOST, PORTA, 0);
    }
    if (c) r = WinHttpOpenRequest(c, L"GET", caminho, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, SEGURO);
    if (r && WinHttpSendRequest(r, WINHTTP_NO_ADDITIONAL_HEADERS, 0, NULL, 0, 0, 0) && WinHttpReceiveResponse(r, NULL)) {
        DWORD st = 0, t = sizeof st;
        WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &st, &t, NULL);
        for (ok = st == 200; ok;) {
            if (n + 65536 > cabe) { char *m = cabe < MAXIMO ? realloc(b, (cabe = cabe ? cabe * 2 : 1 << 20) + 1) : NULL; if (!m) { ok = 0; break; } b = m; }
            DWORD li = 0;
            if (!WinHttpReadData(r, b + n, 65536, &li)) ok = 0;
            if (!li) break;
            n += li;
        }
    }
    if (r) WinHttpCloseHandle(r);
    if (c) WinHttpCloseHandle(c);
    if (s) WinHttpCloseHandle(s);
    if (!ok) { free(b); return NULL; }
    b[n] = 0;
    return b;
}
static DWORD WINAPI tarefa_precos(void *u) { ONDE(810);
    (void)u;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST);
    wchar_t cam[256] = L"/poe2/Leagues/"; size_t n = wcslen(cam);
    for (const char *p = liga; *p && n < 230; p++) n += (*p >= '0' && *p <= '9') || ((*p | 32) >= 'a' && (*p | 32) <= 'z') ? swprintf(cam + n, 8, L"%c", *p) : swprintf(cam + n, 8, L"%%%02X", (unsigned char)*p);
    wcscpy(cam + n, L"/Items");
    char *j = buscar(cam); Precos *p = malloc(sizeof *p);
    if (j && p && ler_resposta(j, p) >= 60) { // menos que isso não é a lista de preços
        wcscpy(cam + n, L"/SnapshotPairs"); char *pares = buscar(cam); // sem eles, valem as médias
        if (pares) ler_pares(pares, p);
        free(pares);
        p->quando = time(NULL);
        char novo[MAX_PATH + 8]; snprintf(novo, sizeof novo, "%s.novo", arq_precos);
        FILE *f = fopen(novo, "w");
        if (f) {
            fprintf(f, "%lld\t%g\t%g\t%s\n", p->quando, p->divine, p->chaos, liga);
            for (int i = 0; i < N_RECEITAS; i++) if (p->ex[i] > 0) fprintf(f, "%s\t%g\n", receita[i].nome, p->ex[i]);
            if (p->liquid > 0) fprintf(f, "Liquid Verisium\t%g\n", p->liquid);
            int ok = !ferror(f); if (fclose(f)) ok = 0;
            if (ok) MoveFileExA(novo, arq_precos, MOVEFILE_REPLACE_EXISTING); // nunca deixa um arquivo pela metade
            else DeleteFileA(novo);
        }
    } else { free(p); p = NULL; }
    free(j);
    PostMessageW(avisar, M_PRECOS, 0, (LPARAM)p); // quem mexe em `precos` é só a janela
    return 0;
}
static void baixar_precos(HWND h) {
    if (InterlockedExchange(&baixando, 1)) return;
    avisar = h; tentou = time(NULL);
    HANDLE t = CreateThread(NULL, 0, tarefa_precos, NULL, 0, NULL);
    if (t) CloseHandle(t); else baixando = 0;
}
static void carregar_precos(void) { ONDE(720); // o que ficou guardado da última vez
    char l[160], dono[64] = ""; float ex;
    FILE *f = fopen(arq_precos, "r");
    if (!f) return;
    Precos p = {0};
    if (fgets(l, sizeof l, f) && sscanf(l, "%lld\t%f\t%f\t%63[^\n]", &p.quando, &p.divine, &p.chaos, dono) == 4 && !strcmp(dono, liga))
        while (fgets(l, sizeof l, f)) {
            char *t = strchr(l, '\t');
            if (!t) continue;
            *t = 0; ex = strtof(t + 1, NULL);
            if (!strcmp(l, "Liquid Verisium")) p.liquid = ex;
            for (int i = 0; i < N_RECEITAS; i++) if (!strcmp(l, receita[i].nome)) p.ex[i] = ex;
        }
    fclose(f);
    if (p.divine > 0) precos = p;
}
static int precos_velhos(void) { long long d = time(NULL) - precos.quando; return d < 0 || d >= VALIDADE; }
// Hora de buscar sozinho: 5 minutos desde os preços guardados e desde a última tentativa (sem internet não insiste).
static int precos_na_hora(void) { long long agora = time(NULL), d = agora - precos.quando; return !baixando && agora - tentou >= ESPERA && (d < 0 || d >= ESPERA); }
