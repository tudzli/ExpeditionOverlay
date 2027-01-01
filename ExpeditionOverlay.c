// Overlay de runas para Expedition (Path of Exile 2).
// Só tira foto da janela do jogo e lê a linha de área do logs\Client.txt.
// Não lê a memória do jogo e não olha nem envia teclas ou cliques. Internet: preços (precos.h) e atualizações no GitHub (atualizar.h).
#ifndef UNICODE
#define UNICODE
#endif
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <stdio.h>
static int ingles; // idioma dos textos; os nomes de runas e recompensas ficam como no jogo em inglês, que é o que o programa lê
#define T(pt, en) (ingles ? en : pt)
#include "blocos.h"
#include "nucleo.h"
#include "mini.h"
#include "precos.h"
#include "rota.h"
#include "desenho.h"

#define BRANCO  RGB(238, 238, 238)
#define FRACO   RGB(150, 150, 160)
#define FUNDO   RGB(24, 24, 28)
#define APAGADA RGB(46, 46, 54)
#define VERDE   RGB(90, 210, 120)
#define VERDE_FUNDO RGB(118, 186, 122) // fundo cheio perto do mapa: menos vivo que o círculo de colocar explosivo, que é achado pela cor
#define LARANJA RGB(255, 150, 60)
#define CHAVE   RGB(255, 0, 255) // cor transparente da janela de avisos

static const COLORREF cor[N_CATEGORIAS] = {RGB(240, 190, 60), RGB(178, 138, 255), RGB(120, 215, 180), RGB(105, 175, 255), RGB(150, 150, 155), RGB(235, 85, 85)};
static COLORREF natural(int r) { // a cor da runa no jogo, seja qual for a lista dela
    static const char *roxas = " Power Death Bond Soul Oath Time Life ";
    char n[24]; snprintf(n, sizeof n, " %s ", nome_runa[r]);
    return !strcmp(nome_runa[r], "Opulent") ? RGB(240, 190, 60) : !strcmp(nome_runa[r], "Wisdom") ? RGB(205, 205, 228) : strstr(roxas, n) ? RGB(178, 138, 255) : RGB(105, 175, 255);
}
static const wchar_t *titulo[2][N_CATEGORIAS] = {{L"6 Excelente", L"5 Ótima", L"4 Boa", L"3 Comum", L"2 Fraca", L"1 Ruim"}, {L"6 Excellent", L"5 Great", L"4 Good", L"3 Common", L"2 Weak", L"1 Bad"}};
static const char *chave[N_CATEGORIAS] = {"Nivel6", "Nivel5", "Nivel4", "Nivel3", "Nivel2", "Nivel1"};
static const char *padrao[N_CATEGORIAS] = {
    "Opulent", "Power,Death,Oath", "Bond,Time,Soul,Rebirth",
    "Wisdom,Fire,Cold,Lightning,Moon,Sky,Earth,Tidal,Momentum,Rage,Stone,Life", // a Wisdom abre: é a que o reroll ainda aceita
    "Ward,Arcane,Electrocuting,Vision,Tempest,Celestial,Volcanic,Bloodletting", "Toxic,Adaptive,Prismatic,Protective,Cyclonic"};
// As listas da 1.1.0, só para migrar o ini antigo.
static const char *chave_antiga[5] = {"Sempre", "Boas", "Normais", "Indesejadas", "Banidas"};
static const char *padrao_antigo[5] = {
    "Opulent", "Power,Death,Bond,Soul,Oath,Time,Rebirth",
    "Wisdom,Fire,Cold,Lightning,Moon,Sky,Earth,Tidal,Momentum,Rage,Ward,Life,Stone,Arcane",
    "Electrocuting,Vision,Tempest,Celestial,Volcanic,Bloodletting", "Toxic,Adaptive,Prismatic,Protective,Cyclonic"};

// Um remnant já escolhido. Ele é reconhecido pelas próprias runas: dois iguais contam como um, e não faz diferença,
// porque runa repetida não soma. `tirada` = você clicou para tirar; não volta sozinha.
enum { SEI_LA, LIVRE, TRAVADA }; // LIVRE = ainda tem o ícone do Liquid: dá para trocar de linha e para dar reroll
typedef struct { int n, manual, trava; Painel lista; int runa[MAX_CASAS], ouro[MAX_CASAS], tirada[MAX_CASAS]; } Escolha; // lista = as opções dele, se você já abriu o painel
static int usar_rumores = 1; // Opções > Mapa: rumores do Atlas
static int usa_liquid; // já vi o ícone alguma vez; sem a passiva do atlas ele nunca aparece, e aí a falta dele não quer dizer nada
static Escolha escolha[64]; static int n_escolhas; static unsigned mudancas; // mudancas: para redesenhar só quando preciso
static int watcher = 100, seguindo; // intervalo em ms; timer ligado?
static Regras regras = {.reroll_ate = 5, .grande_de = 7, .div_min = 1};
static int lista[N_CATEGORIAS][N_RUNAS], tam[N_CATEGORIAS]; // runas de cada categoria, em ordem de prioridade

static HWND tela, avisos, jogo;
static HFONT fonte, fonte_grande, fonte_mini, fonte_valor;
static float esc = 1; // tamanho da interface: 1 = jogo em 1080p
static float esc_p = 1; static HFONT fonte_p, fonte_grande_p; static int alt_tela = 1080; // tamanho só do painel
static int painel_pct = 100, transp; // Opções > Programa; 100 e 0 = como sempre foi
static float dir_rel, topo_rel; // lugar da janela, em alturas do jogo
static char ini[MAX_PATH];
enum { MAX_MAPA = 32 };
static HWND etiqueta[MAX_MAPA]; static int com_icone; static HDC mini_dc; static int usar_mapa = 1, ritmo_mapa = 100, ligado_mapa;
static int no_refugio; static float vale[MAX_LINHAS]; static int vale_est[MAX_LINHAS]; // recompensa de cada linha do painel, em divines
enum { ROTA_OPTIMAL = 1, ROTA_RUSH };
static int modo_rota = ROTA_OPTIMAL, max_exp = 15, alc_pct = 100, area_pct = 100; // 100% = RAIO_BASE e CORDA_BASE
// A rota só existe depois do botão: nada é procurado, calculado nem seguido antes dele.
static int rota_ligada, quer_rota, rota_velha, fotos_pedido; static int corda_lida, area_lida; static DWORD quer_ate, medir_ate; static wchar_t recado[96];
static HWND janela_rota; static Resultado rota_feita; static float rota_x, rota_y; static uint8_t *tinta;
static Memoria postos = {.total = -1, .restam = -1, .duvida = -1}; static int falta_exp; // 0 = nada; senão, por que os explosivos já postos ainda não deixam calcular
static int ha_exp, conta_rota, exp_mudou; // ha_exp = sem contagem, há ícone de explosivo no mapa? (-1 = não olhei); exp_mudou = a contagem saiu de conta_rota durante o cálculo
static float arr_x, arr_y, arr_des[2]; static int arr_visto; // quanto o mapa foi arrastado (ver_arrasto)
static Contorno contorno; static int det_ok, quer_aqui, falta_det, det_meio; static volatile LONG calculando; // det_ok: 1 = vi o ícone, 2 = o jogador marcou onde está
static float det_u[2], det_visto[2], det_enc[2], eu_visto[2], enc_x, enc_y;
static int com_mapa(void) { return usar_mapa || rota_ligada || quer_rota || medir_ate; } // seguir o mapa é o que pesa
static int config, na_ilha, tem_log, pega = -1; // pega = runa sendo arrastada
static POINT pega_em;
// Depois do Detonate Explosives o overlay some e para de fotografar, até a próxima área ou um clique na bandeja.
static int detonado, armado, apagadas; // armado = vi o "0" com a seta acesa nesta ilha; apagadas = fotos seguidas com ela cinza
static int escondido(void) { return detonado && na_ilha && IsWindow(jogo); }
// Tamanho da janela: muda só a quantidade de informação. Runas e Opções abrem em todos.
enum { INTEIRO, ESSENCIAL, MINIMO };
static int tamanho;
static POINT lugar_janela; // onde você deixou a janela; ao crescer ela pode aparecer mais para dentro da tela, e volta ao encolher
static int arrastando; static RECT antes_de_arrastar;

static Painel painel; static Conselho conselho; static int aberto, linha_escolhida = -1, falhas, escala_busca;
static int atual = -1; // escolha que pertence ao remnant do painel aberto
static int palpite; // 1 = a barra não está à vista e foi a memória que disse qual é: pode ser outro altar, então a trava dela não aparece
static LARGE_INTEGER foto_hora; // quando a última foto inteira foi tirada
static uint8_t *foto_px; static int foto_passo, foto_w, foto_h; // foto_px só vale logo depois de fotografar: aponta para a foto da placa de vídeo, sem copiar, ou para o bitmap abaixo; foto_w = maior largura já pedida
static HDC foto_dc; static HBITMAP foto, foto_nada; static uint8_t *dib_px; static int dib_w, dib_h; static DWORD dib_uso; // só para o BitBlt; dib_uso = última vez que precisou de mais da metade dele
#ifdef VIGIA // foto pela placa de vídeo; só na parte do exe para AVX2
#include "quadro.h"
#endif

static int px(float v) { return (int)(v * esc + .5f); }

// ---------- pasta de dados ----------
// Tudo o que o programa grava vai para %LOCALAPPDATA%\ExpeditionOverlay, e o exe pode ficar em qualquer lugar. O programa trabalha
// dentro dela: os nomes sem caminho (opções, preços, rumores) caem lá, mesmo que o nome do usuário do Windows tenha acento.
static wchar_t pasta_exe[MAX_PATH], pasta_dados[MAX_PATH]; // pasta_exe com a barra no fim
static int sem_dados; // não deu para criar ou gravar
static void juntar_nome(wchar_t *d, const wchar_t *a, const wchar_t *b) { _snwprintf(d, MAX_PATH - 1, L"%ls%ls", a, b); d[MAX_PATH - 1] = 0; }
static void reg_erro(int codigo, const char *texto); static void reg_fechar(void), reg_reabrir(void); static int reg_copiar(HWND h); // registro.h
static int existe(const wchar_t *a) { return GetFileAttributesW(a) != INVALID_FILE_ATTRIBUTES; }
static int usar_pasta(const wchar_t *p) { // cria, entra e confere se dá para gravar
    CreateDirectoryW(p, NULL);
    if (!SetCurrentDirectoryW(p)) return 0;
    HANDLE f = CreateFileW(L"teste.tmp", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    CloseHandle(f);
    return 1;
}
// Copia de\nome para a pasta de dados, sem passar por cima e sem apagar a origem. 0 = havia o que copiar e não deu.
static int trazer(const wchar_t *de, const wchar_t *nome, const wchar_t *como) {
    wchar_t o[MAX_PATH]; juntar_nome(o, de, nome);
    return !existe(o) || CopyFileW(o, como, TRUE) || GetLastError() == ERROR_FILE_EXISTS;
}
static int trazer_tudo(const wchar_t *de) { // preços, rumores e os recortes das frases não reconhecidas
    int ok = trazer(de, L"precos.txt", L"precos.txt") & trazer(de, L"rumores.txt", L"rumores.txt");
    wchar_t busca[MAX_PATH], nome[MAX_PATH]; juntar_nome(busca, de, L"rumores\\desconhecido-*.bmp");
    WIN32_FIND_DATAW w; HANDLE h = FindFirstFileW(busca, &w);
    if (h == INVALID_HANDLE_VALUE) return ok;
    CreateDirectoryW(L"rumores", NULL);
    do { juntar_nome(nome, L"rumores\\", w.cFileName); ok &= trazer(de, nome, nome); } while (FindNextFileW(h, &w));
    FindClose(h);
    return ok;
}
// Uma vez: traz o que as versões anteriores gravavam ao lado do exe. Arquivos soltos (precos.txt, rumores...) só se houver ali
// um arquivo de opções deste programa: sem isso podem ser de outra coisa. 0 = não deu para trazer as opções.
static int migrar_pasta(void) {
    if (GetPrivateProfileIntA("regras", "migrado", 0, ini)) return 1;
    wchar_t cfg[MAX_PATH], a[MAX_PATH], v[8]; juntar_nome(cfg, pasta_exe, L"configs\\");
    juntar_nome(a, cfg, L"ExpeditionOverlay.ini"); int de_cfg = existe(a);
    juntar_nome(a, pasta_exe, L"ExpeditionOverlay.ini"); int solto = existe(a);
    juntar_nome(a, pasta_exe, L"runas.ini"); int antigo = GetPrivateProfileStringW(L"runas", NULL, L"", v, 8, a) > 0; // nome antigo das opções
    if (!de_cfg && !solto && !antigo) return 1;
    int opcoes = 1, resto = 1;
    if (de_cfg) { opcoes &= trazer(cfg, L"ExpeditionOverlay.ini", L"ExpeditionOverlay.ini"); resto &= trazer_tudo(cfg); }
    if (solto) opcoes &= trazer(pasta_exe, L"ExpeditionOverlay.ini", L"ExpeditionOverlay.ini");
    if (antigo) opcoes &= trazer(pasta_exe, L"runas.ini", L"ExpeditionOverlay.ini");
    if (solto || antigo) resto &= trazer_tudo(pasta_exe);
    if (opcoes && resto) WritePrivateProfileStringA("regras", "migrado", "1", ini); // senão tenta de novo na próxima
    return opcoes;
}
static void preparar_pasta(void) { ONDE(120);
    GetModuleFileNameW(NULL, pasta_exe, MAX_PATH - 40);
    wchar_t *b = wcsrchr(pasta_exe, L'\\'); if (b) b[1] = 0;
    wchar_t base[MAX_PATH]; DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", base, MAX_PATH - 60);
    if ((!n || n >= MAX_PATH - 60) && SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, base)) base[0] = 0;
    strcpy(ini, ".\\ExpeditionOverlay.ini"); // com ".\\", senão o Windows procura na pasta dele
    int ok = 0;
    if (base[0]) { juntar_nome(pasta_dados, base, L"\\ExpeditionOverlay"); ok = usar_pasta(pasta_dados) && migrar_pasta(); }
    if (!ok) { juntar_nome(pasta_dados, pasta_exe, L"configs"); ok = usar_pasta(pasta_dados); } // como antes, ao lado do exe; nada se perde
    sem_dados = !ok;
}
// Sobras de uma atualização: o exe anterior só pode ser apagado depois que ele fecha.
static void limpar_sobras(void) {
    static const wchar_t *const nome[] = {L"ExpeditionOverlay-velho.exe", L"configs\\ExpeditionOverlay-velho.exe", L"configs\\ExpeditionOverlay-novo.exe"}; // as de configs\ são da 1.0.1
    wchar_t a[MAX_PATH];
    for (int i = 0; i < 3; i++) { juntar_nome(a, pasta_exe, nome[i]); DeleteFileW(a); }
}

// ---------- categorias ----------
static void aplicar_listas(void) {
    for (int c = 0; c < N_CATEGORIAS; c++)
        for (int i = 0; i < tam[c]; i++) { regras.categoria[lista[c][i]] = c; regras.ordem[lista[c][i]] = i; }
}
static void aplicar_filtro(void) { regras.chaos_div = taxa(DIVINE) / taxa(CHAOS); regras.div_min = .999f * filtro * taxa(moeda) / taxa(DIVINE); } // .999: 1 divine bruta passa num filtro de 1 divine em qualquer moeda
static void salvar(void) { ONDE(140);
    char t[1024];
    for (int c = 0; c < N_CATEGORIAS; c++) {
        t[0] = 0;
        for (int i = 0; i < tam[c]; i++) { if (i) strcat(t, ","); strcat(t, nome_runa[lista[c][i]]); }
        WritePrivateProfileStringA("runas", chave[c], t, ini);
    }
    snprintf(t, sizeof t, "%d", usar_mapa); if (!WritePrivateProfileStringA("regras", "mapa", t, ini)) reg_erro(40, "settings could not be saved");
    snprintf(t, sizeof t, "%d", modo_rota); WritePrivateProfileStringA("rota", "modo", t, ini);
    snprintf(t, sizeof t, "%d", max_exp); WritePrivateProfileStringA("rota", "explosivos", t, ini);
    snprintf(t, sizeof t, "%d", alc_pct); WritePrivateProfileStringA("rota", "alcance", t, ini);
    snprintf(t, sizeof t, "%d", area_pct); WritePrivateProfileStringA("rota", "area", t, ini);
    snprintf(t, sizeof t, "%g", filtro); WritePrivateProfileStringA("precos", "filtro", t, ini);
    snprintf(t, sizeof t, "%ls", nome_moeda[moeda]); WritePrivateProfileStringA("precos", "moeda", t, ini);
    snprintf(t, sizeof t, "%d", com_icone); WritePrivateProfileStringA("regras", "icones", t, ini);
    WritePrivateProfileStringA("regras", "idioma", ingles ? "en" : "pt", ini);
    snprintf(t, sizeof t, "%d", usar_rumores); WritePrivateProfileStringA("regras", "rumores", t, ini);
    RECT c;
    if (IsWindow(jogo) && GetClientRect(jogo, &c) && c.bottom >= 600) { // também em proporção à tela do jogo, contada da direita
        POINT o = {c.right, 0}; ClientToScreen(jogo, &o);
        dir_rel = (float)(o.x - lugar_janela.x) / c.bottom; topo_rel = (float)(lugar_janela.y - o.y) / c.bottom;
        snprintf(t, sizeof t, "%d", (int)(dir_rel * 10000)); WritePrivateProfileStringA("janela", "direita", t, ini);
        snprintf(t, sizeof t, "%d", (int)(topo_rel * 10000)); WritePrivateProfileStringA("janela", "topo", t, ini);
    }
    snprintf(t, sizeof t, "%ld", lugar_janela.x); WritePrivateProfileStringA("janela", "x", t, ini);
    snprintf(t, sizeof t, "%ld", lugar_janela.y); WritePrivateProfileStringA("janela", "y", t, ini);
    snprintf(t, sizeof t, "%d", tamanho); WritePrivateProfileStringA("janela", "tamanho", t, ini);
    snprintf(t, sizeof t, "%d", painel_pct); WritePrivateProfileStringA("janela", "escala", t, ini);
    snprintf(t, sizeof t, "%d", transp); WritePrivateProfileStringA("janela", "transparencia", t, ini);
}
// A 1.0.0 gravava "pt" sozinha: na primeira abertura sobre um ini antigo o idioma passa para inglês, uma vez só.
// idioma_v marca que já foi feito; daí em diante vale o que for escolhido em Options > Program.
static void migrar_idioma(void) {
    if (GetPrivateProfileIntA("regras", "idioma_v", 0, ini)) return;
    if (WritePrivateProfileStringA("regras", "idioma", "en", ini)) WritePrivateProfileStringA("regras", "idioma_v", "1", ini);
}
static void carregar_listas(int do_ini);
static void por_na_lista(char *t, int c, int *posta) {
    for (char *p = strtok(t, ", "); p; p = strtok(NULL, ", "))
        for (int r = 0; r < N_RUNAS; r++)
            if (!posta[r] && !_stricmp(p, nome_runa[r])) { posta[r] = 1; lista[c][tam[c]++] = r; }
}
// Ini da 1.1.0 (cinco listas): runa que você não mudou de lista vai para o nível novo de fábrica; a que você mudou segue a sua escolha.
static int migrar_listas(void) {
    char t[1024]; int posta[N_RUNAS] = {0}, ordem[N_RUNAS], antiga[N_RUNAS], fabrica[N_RUNAS], novo[N_RUNAS], n = 0, tem = 0;
    for (int c = 0; c < N_CATEGORIAS; c++) { GetPrivateProfileStringA("runas", chave[c], "", t, sizeof t, ini); if (*t) return 0; }
    for (int c = 0; c < 5; c++) {
        GetPrivateProfileStringA("runas", chave_antiga[c], "\x01", t, sizeof t, ini);
        if (*t == 1) strcpy(t, padrao_antigo[c]); else tem = 1;
        for (char *p = strtok(t, ", "); p; p = strtok(NULL, ", "))
            for (int r = 0; r < N_RUNAS; r++) if (!posta[r] && !_stricmp(p, nome_runa[r])) { posta[r] = 1; antiga[r] = c; ordem[n++] = r; }
    }
    if (!tem) return 0;
    for (int r = 0; r < N_RUNAS; r++) if (!posta[r]) { antiga[r] = 2; ordem[n++] = r; }
    carregar_listas(0);
    for (int c = 0; c < N_CATEGORIAS; c++) for (int i = 0; i < tam[c]; i++) novo[lista[c][i]] = c;
    for (int c = 0; c < 5; c++) {
        char u[1024]; strcpy(u, padrao_antigo[c]);
        for (char *p = strtok(u, ", "); p; p = strtok(NULL, ", ")) for (int r = 0; r < N_RUNAS; r++) if (!_stricmp(p, nome_runa[r])) fabrica[r] = c;
    }
    for (int r = 0; r < N_RUNAS; r++) if (antiga[r] != fabrica[r])
        novo[r] = antiga[r] == 0 ? SEMPRE : antiga[r] == 1 ? (novo[r] == OTIMA ? OTIMA : BOA) : antiga[r] == 2 ? NORMAL : antiga[r] == 3 ? INDESEJADA : BANIDA;
    memset(tam, 0, sizeof tam);
    for (int i = 0; i < n; i++) lista[novo[ordem[i]]][tam[novo[ordem[i]]]++] = ordem[i]; // a sua ordem continua
    return 1;
}
static void carregar_listas(int do_ini) { // do_ini = 0: as listas de fábrica
    int posta[N_RUNAS] = {0};
    char t[1024];
    if (do_ini && migrar_listas()) return;
    memset(tam, 0, sizeof tam);
    for (int c = 0; c < N_CATEGORIAS; c++) {
        if (do_ini) GetPrivateProfileStringA("runas", chave[c], padrao[c], t, sizeof t, ini); else strcpy(t, padrao[c]);
        por_na_lista(t, c, posta);
    }
    for (int r = 0; r < N_RUNAS; r++) if (!posta[r]) lista[NORMAL][tam[NORMAL]++] = r;
}
static void carregar(void) { ONDE(130);
    char t[1024];
    carregar_listas(1);
    painel_pct = GetPrivateProfileIntA("janela", "escala", 100, ini); if (painel_pct < 90 || painel_pct > 150) painel_pct = 100;
    transp = GetPrivateProfileIntA("janela", "transparencia", 0, ini); if (transp < 0 || transp > 40) transp = 0;
    regras.reroll_ate = GetPrivateProfileIntA("regras", "reroll_ate", 5, ini);
    regras.grande_de = GetPrivateProfileIntA("regras", "grande_de", 7, ini);
    GetPrivateProfileStringA("regras", "idioma", "en", t, sizeof t, ini); ingles = _stricmp(t, "pt") != 0; // inglês é o padrão; só o que está salvo como pt muda
    watcher = GetPrivateProfileIntA("regras", "watcher", 100, ini);
    if (watcher < 30) watcher = 30;
    modo_rota = GetPrivateProfileIntA("rota", "modo", 1, ini) == ROTA_RUSH ? ROTA_RUSH : ROTA_OPTIMAL;
    max_exp = GetPrivateProfileIntA("rota", "explosivos", 15, ini); if (max_exp < 1) max_exp = 15; if (max_exp > MAX_EXP) max_exp = MAX_EXP;
    alc_pct = GetPrivateProfileIntA("rota", "alcance", 100, ini); if (alc_pct < 50 || alc_pct > 250) alc_pct = 100;
    area_pct = GetPrivateProfileIntA("rota", "area", 100, ini); if (area_pct < 50 || area_pct > 250) area_pct = 100;
    GetPrivateProfileStringA("precos", "filtro", "1", t, sizeof t, ini);
    filtro = strtof(t, NULL);
    GetPrivateProfileStringA("precos", "moeda", "div", t, sizeof t, ini);
    moeda = !_stricmp(t, "ex") ? EXALTED : !_stricmp(t, "chaos") ? CHAOS : DIVINE;
    GetPrivateProfileStringA("precos", "liga", "Conquerors of Wraeclast", liga, sizeof liga, ini);
    strcpy(arq_precos, "precos.txt"); // na pasta de dados
    carregar_precos();
    aplicar_filtro();
    usa_liquid = GetPrivateProfileIntA("regras", "liquid", 0, ini);
    usar_mapa = GetPrivateProfileIntA("regras", "mapa", 1, ini);
    com_icone = GetPrivateProfileIntA("regras", "icones", 0, ini);
    usar_rumores = GetPrivateProfileIntA("regras", "rumores", 1, ini);
    dir_rel = GetPrivateProfileIntA("janela", "direita", 0, ini) / 10000.f;
    topo_rel = (int)GetPrivateProfileIntA("janela", "topo", 0, ini) / 10000.f;
    tamanho = GetPrivateProfileIntA("janela", "tamanho", INTEIRO, ini);
    if (tamanho < INTEIRO || tamanho > MINIMO) tamanho = INTEIRO;
    ritmo_mapa = GetPrivateProfileIntA("regras", "ritmo_mapa", 100, ini);
    if (ritmo_mapa < 45) ritmo_mapa = 45;
    aplicar_listas();
}
static void mover(int r, int para, int pos) {
    int c = regras.categoria[r], i = 0;
    while (lista[c][i] != r) i++;
    memmove(&lista[c][i], &lista[c][i + 1], (--tam[c] - i) * sizeof(int));
    if (pos > tam[para]) pos = tam[para];
    memmove(&lista[para][pos + 1], &lista[para][pos], (tam[para]++ - pos) * sizeof(int));
    lista[para][pos] = r;
    aplicar_listas();
    salvar();
}

// ---------- o que já propaga ----------
static void propagando(uint8_t *p, int menos) { // menos = remnant do painel aberto: a escolha dele ainda pode mudar
    memset(p, 0, N_RUNAS);
    for (int i = 0; i < n_escolhas; i++)
        for (int k = 0; i != menos && k < escolha[i].n; k++) if (escolha[i].ouro[k] && !escolha[i].tirada[k] && escolha[i].runa[k] >= 0) p[escolha[i].runa[k]] = 1;
}
static int mesma(const Escolha *e, int n, const int *runa) { return !e->manual && e->n == n && !memcmp(e->runa, runa, n * sizeof(int)); }
static int achar(int n, const int *runa) { for (int i = 0; i < n_escolhas; i++) if (mesma(&escolha[i], n, runa)) return i; return -1; }
static int contem(int n, const int *runa, int m, const int *parte) {
    for (int d = 0; d + m <= n; d++) if (!memcmp(runa + d, parte, m * sizeof(int))) return 1;
    return 0;
}
static void apagar(int i) {
    mudancas++;
    escolha[i] = escolha[--n_escolhas];
    if (atual == i) atual = -1; else if (atual == n_escolhas) atual = i;
}
// Anota um remnant escolhido. no_lugar_de = escolha antiga do mesmo remnant, ou -1. Devolve o índice.
static int anotar(int n, const int *runa, const int *ouro, int no_lugar_de) {
    // Marca feita à mão some quando um remnant de verdade traz a mesma runa; senão ela pareceria repetida.
    for (int m = n_escolhas - 1; m >= 0; m--)
        for (int k = 0; k < n; k++)
            if (escolha[m].manual && ouro[k] && escolha[m].runa[0] == runa[k]) {
                if (no_lugar_de == n_escolhas - 1) no_lugar_de = m; // apagar() traz a última para o lugar desta
                apagar(m);
                break;
            }
    int i = achar(n, runa);
    static Painel lista; lista.n = 0;
    if (no_lugar_de >= 0 && no_lugar_de != i) { // trocou de linha: as opções continuam as mesmas. Num reroll as runas novas não estão na lista
        const Painel *a = &escolha[no_lugar_de].lista;
        for (int q = 0; q < a->n; q++) if (a->l[q].n == n && !memcmp(a->l[q].runa, runa, n * sizeof(int))) { lista = *a; break; }
    }
    if (i >= 0) {
        for (int k = 0; k < n; k++) if (escolha[i].ouro[k] != ouro[k]) { escolha[i].ouro[k] = ouro[k]; mudancas++; }
        if (no_lugar_de >= 0 && no_lugar_de != i) { apagar(no_lugar_de); i = achar(n, runa); }
        return i;
    }
    i = no_lugar_de >= 0 ? no_lugar_de : n_escolhas < 64 ? n_escolhas++ : 63;
    mudancas++;
    escolha[i] = (Escolha){.n = n, .lista = lista};
    memcpy(escolha[i].runa, runa, n * sizeof(int));
    memcpy(escolha[i].ouro, ouro, n * sizeof(int));
    return i;
}
static void alternar(int r) { // correção à mão
    uint8_t p[N_RUNAS];
    propagando(p, -1);
    int voltou = 0; mudancas++;
    for (int i = n_escolhas - 1; i >= 0; i--)
        for (int k = 0; k < escolha[i].n; k++)
            if (escolha[i].ouro[k] && escolha[i].runa[k] == r) {
                if (escolha[i].manual) { apagar(i); break; }
                escolha[i].tirada[k] = p[r]; voltou = 1;
            }
    if (!p[r] && !voltou && n_escolhas < 64) escolha[n_escolhas++] = (Escolha){.n = 1, .manual = 1, .runa = {r}, .ouro = {1}};
}
static void zerar(void) { n_escolhas = 0; mudancas++; linha_escolhida = atual = -1; }

// ---------- avaliação ----------
static uint32_t assinatura(const Painel *p) {
    uint32_t h = 2166136261u;
    for (int i = 0; i < p->n; i++)
        for (int k = 0; k < p->l[i].n; k++) h = (h ^ (uint32_t)(p->l[i].runa[k] + 2 + 64 * p->l[i].ouro[k])) * 16777619u;
    return h ? h : 1;
}
static int linha_pedida(int i); static int falta_trocar(int i); static int mudou_no_jogo(int i); static int pedindo[MAX_MAPA]; static void repintar_rota(void); static int na_rota(int e); static int rota_antes(int i, uint8_t *p); static int livre_na_rota(void); static int livre_id; // livre_id = o altar sem escolha do painel aberto (id da Seguida), 0 = não é um
static int com_rota; // o último contexto() seguiu a ordem da rota?
static int contexto(uint8_t *p, int e) { // o que já vale quando este remnant estourar. Devolve o lugar dele na rota, ou -1: aí conta a ilha toda
    int i = e >= 0 ? na_rota(e) : livre_na_rota();
    if ((com_rota = i >= 0)) rota_antes(i, p); else propagando(p, e);
    return i;
}
static int linha_da_rota(const Painel *q, int i); static int fora_da_rota(int i);
static void passam_os_outros(int i, uint8_t *p);
static Conselho julgar(const Painel *q, int e, float *v, int *est) { // e = a escolha que já está neste remnant, ou -1
    uint8_t p[N_RUNAS]; int r = contexto(p, e), l;
    for (int i = 0; i < q->n; i++) v[i] = valor_receita(achar_receita(q->l[i].runa, q->l[i].n), &est[i]);
    // Se todos os remnants da ilha têm 5 runas ou mais, o reroll nunca cai para um pequeno: vale insistir também nos de 6.
    int vistos = 0, menor = 99; Regras g = regras;
    for (int i = 0; i < n_escolhas; i++) if (!escolha[i].manual) { vistos++; if (escolha[i].n < menor) menor = escolha[i].n; }
    if (vistos >= 3 && menor >= 5 && g.reroll_ate < 6) g.reroll_ate = 6;
    g.sem_rota = r < 0; if (r >= 0) g.depois = depois_na_rota(&rota_feita.p, &rota_feita.r, r);
    Conselho c = decidir(q, &g, p, v);
    if (r >= 0 && (l = linha_da_rota(q, r)) >= 0) { c.linha = l; c.v = veredito(&c, &g); } // a rota pesou também o que esta linha dá aos próximos
    if (r < 0 && e >= 0) for (int i = 0; i < q->n; i++) // a que já está gravada só perde por diferença que se note
        if (mesma(&escolha[e], q->l[i].n, q->l[i].runa) && c.faixa[i] == c.faixa[c.linha] && abs(c.nota[c.linha] - c.nota[i]) < 100 * NINHARIA && c.faixa[i] != RECOMPENSA) c.linha = i;
    if (r >= 0 && c.linha >= 0 && !fora_da_rota(r)) { // com a rota, o lugar nela decide; recompensa do filtro para cima fica sempre
        uint8_t outros[N_RUNAS]; int n = rota_feita.r.nrem, o = rota_feita.r.ordem[r]; passam_os_outros(r, outros);
        if (pede_reroll(q, &g, c.casas, o, n, p, outros)) c.v = REROLL; else if (c.v == REROLL) c.v = NEUTRO;
    }
    for (int i = 0; i < q->n; i++) if (c.v == REROLL && c.faixa[i] >= TEM_SEMPRE) c.v = NEUTRO; // alguma linha do filtro ou com nível 6 novo: não pede reroll
    if (c.v == REROLL && ((e >= 0 && escolha[e].trava == TRAVADA) || (r >= 0 && fora_da_rota(r)))) c.v = NEUTRO; // só se ainda dá
    return c;
}
static void avaliar(void) { conselho = julgar(&painel, atual, vale, vale_est); }
static int vale_reroll(int e) { // com o painel fechado, pelas opções vistas quando você o abriu
    float v[MAX_LINHAS]; int est[MAX_LINHAS]; const Escolha *a = &escolha[e];
    return !a->manual && a->trava == LIVRE && a->lista.n && julgar(&a->lista, e, v, est).v == REROLL;
}
// Contorno da etiqueta: verde = tem reroll, laranja = vale usar (liq), nada = travado ou não sei.
static COLORREF aro_reroll(const Barra *b) {
    int e = b->n ? achar(b->n, b->runa) : -1;
    return e < 0 || escolha[e].trava != LIVRE ? 0 : b->liq > 0 ? LARANJA : VERDE;
}

// ---------- barras na tela ----------
// Cada barra visível é seguida de perto (watcher). A mais próxima de onde a barra estava há um instante é o mesmo
// remnant; se as runas mudaram, foi reroll: a escolha antiga sai e a nova entra. Sumiu = só saiu da tela, fica anotada.
enum { MAX_BARRAS = 8 };
typedef struct { Barra firme, lida; int vezes, com, sem, chute, id; unsigned foto; DWORD quando, chute_quando; Painel lista; } Seguida; // lista = as opções dele, vistas no painel enquanto não tem escolha; firme.n 0 = ainda não confirmada; com, sem = leituras com e sem o ícone do Liquid, nestas runas
static Seguida seguida[MAX_BARRAS]; static int n_seguidas;

static int iguais(const Barra *a, const Barra *b) { return a->n == b->n && !memcmp(a->runa, b->runa, a->n * sizeof(int)); }
static float meio(const Barra *b) { return b->x + (b->casas - 1) * foto_h * .0263f; } // do altar inteiro: não muda quando a barra cresce ou encolhe
// O altar que tinha as runas de f agora mostra só a fixa: desfizeram a escolha ou deram reroll? Se a runa que sobrou é uma das de f
// e não está no lugar dela, é a mesma barra meio tapada.
static int desfeita(const Barra *f, const Barra *b) { return !contem(f->n, f->runa, 1, b->runa) || (b->casas == f->casas && b->fixa < f->n && f->runa[b->fixa] == b->runa[0]); }
static int tirar_do_mapa(const Barra *f); static void escolheu(Seguida *s, int e); static void perdeu_lista(Seguida *s);

static void ler_seguida(Seguida *s, const Barra *b, DWORD agora) {
#ifdef VIGIA
    if (qd.px && s->foto == qd.numero) return; // cada foto do vigia conta uma vez por barra
    s->foto = qd.px ? qd.numero : 0;
#endif
    s->vezes = iguais(&s->lida, b) && !memcmp(s->lida.ouro, b->ouro, b->n * sizeof(int)) ? s->vezes + 1 : 1;
    if (s->vezes == 1) s->com = s->sem = 0;
    s->lida = *b; s->quando = agora;
    if (b->liq > 0) { s->com = 1; s->sem = 0; if (!usa_liquid) { usa_liquid = 1; WritePrivateProfileStringA("regras", "liquid", "1", ini); } } else if (!b->liq) s->sem++;
    int e_ = s->vezes < 2 ? -1 : achar(b->n, b->runa), t_ = usa_liquid && s->sem >= (s->com ? 30 : 8) ? TRAVADA : s->com ? LIVRE : SEI_LA; // ver o ícone uma vez basta; a falta dele tem de se repetir, porque algo pode cobri-lo
    if (e_ >= 0 && t_ && escolha[e_].trava != t_) { escolha[e_].trava = t_; mudancas++; }
    if (s->vezes < 2) return; // só vale com duas leituras iguais seguidas
    Barra *f = &s->firme;
    if (b->n == 1) { // sem escolha: nada a anotar, e a que ele tinha sai
        if (f->n > 1) {
            if (!desfeita(f, b)) return;
            int outra = 0, e;
            for (int i = 0; i < n_seguidas; i++) outra |= &seguida[i] != s && iguais(&seguida[i].firme, f);
            if (!outra && tirar_do_mapa(f) && (e = achar(f->n, f->runa)) >= 0) apagar(e);
        }
        if (f->n > 1) s->lista.n = 0; else if (s->lista.n && f->runa[0] != b->runa[0]) perdeu_lista(s);
        *f = *b;
        return;
    }
    if (iguais(f, b) && b->casas > f->casas) f->casas = b->casas;
    if (iguais(f, b) && !memcmp(f->ouro, b->ouro, b->n * sizeof(int)) && achar(b->n, b->runa) >= 0) return;
    if (f->n > b->n && contem(f->n, f->runa, b->n, b->runa)) return; // a mesma barra, meio tapada
    int velho = -1;
    if (f->n > 1 && !iguais(f, b)) {
        int outra = 0; // outro remnant na tela com as mesmas runas antigas? Então elas continuam valendo
        for (int i = 0; i < n_seguidas; i++) outra |= &seguida[i] != s && iguais(&seguida[i].firme, f);
        if (!outra) velho = achar(f->n, f->runa);
    } else if (!f->n)
        for (int e = 0; e < n_escolhas && velho < 0; e++) {
            if (escolha[e].manual || escolha[e].n == b->n) continue;
            if (contem(b->n, b->runa, escolha[e].n, escolha[e].runa)) velho = e; // antes ela estava meio tapada
            else if (contem(escolha[e].n, escolha[e].runa, b->n, b->runa)) { // agora ela está meio tapada
                f->n = escolha[e].n;
                memcpy(f->runa, escolha[e].runa, sizeof f->runa); memcpy(f->ouro, escolha[e].ouro, sizeof f->ouro);
                return;
            }
        }
    int e = anotar(b->n, b->runa, b->ouro, velho);
    *f = *b;
    escolheu(s, e);
}

static void acompanhar(const Barra *b, int n, int completa) {
    static int ids;
    DWORD agora = GetTickCount();
    int dono[MAX_BARRAS], usada[MAX_BARRAS] = {0};
    float longe = foto_h * .085f; // quanto a câmera pode andar entre duas leituras
    for (int i = 0; i < n; i++) dono[i] = -1;
    for (int passo = 0; passo < 2; passo++) // primeiro quem tem as mesmas runas; depois, por proximidade
        for (;;) {
            int mi = -1, ms = -1; float menor = longe * (passo ? 1 : 2.5f);
            for (int i = 0; i < n; i++)
                for (int s = 0; s < n_seguidas; s++) {
                    if (dono[i] >= 0 || usada[s] || (!passo && !iguais(&b[i], &seguida[s].lida))) continue;
                    float d = hypotf(meio(&b[i]) - meio(&seguida[s].lida), (float)(b[i].y - seguida[s].lida.y));
                    if (d < menor) { menor = d; mi = i; ms = s; }
                }
            if (mi < 0) break;
            dono[mi] = ms; usada[ms] = 1;
        }
    for (int i = 0; i < n; i++) if (dono[i] >= 0) ler_seguida(&seguida[dono[i]], &b[i], agora);
    for (int s = n_seguidas - 1; s >= 0; s--) if (agora - seguida[s].quando > 900) seguida[s] = seguida[--n_seguidas];
    for (int i = 0; completa && i < n && n_seguidas < MAX_BARRAS; i++) if (dono[i] < 0) {
        seguida[n_seguidas] = (Seguida){.id = ++ids};
        ler_seguida(&seguida[n_seguidas++], &b[i], agora);
    }
}

static int fotografar_parte(int x, int y, int w, int h);
static void seguir(void) { ONDE(320); // só um recorte em volta de cada barra conhecida
    Barra todas[MAX_BARRAS]; int n = 0;
    RECT c; GetClientRect(jogo, &c);
    if (!foto_h || c.bottom != foto_h || foto_w < c.right) return;
    for (int s = 0; s < n_seguidas; s++) {
        const Barra *l = &seguida[s].lida;
        int coberta = 0;
        for (int i = 0; i < n; i++) coberta |= iguais(&todas[i], l) && abs(todas[i].y - l->y) < foto_h / 12 && fabsf(meio(&todas[i]) - meio(l)) < foto_h / 12;
        if (coberta) continue;
        int larg = (int)(foto_h * .36f), alt = (int)(foto_h * .115f); // cabe uma barra de 10 runas e a folga da câmera
        int x = (int)meio(l) - larg, y = l->y - alt, x2 = x + 2 * larg, y2 = l->y + alt;
        if (x < 0) x = 0;
        if (y < 0) y = 0;
        if (x2 > c.right) x2 = c.right;
        if (y2 > foto_h) y2 = foto_h;
        if (x2 - x < 64 || y2 - y < 64 || !fotografar_parte(x, y, x2 - x, y2 - y)) continue;
        Imagem im = {foto_px + (size_t)y * foto_passo + x * 4, x2 - x, y2 - y, foto_passo};
        Barra b[MAX_BARRAS];
        int k = ler_barras(&im, foto_h, b, MAX_BARRAS);
        for (int i = 0; i < k && n < MAX_BARRAS; i++) {
            b[i].x += x; b[i].y += y;
            int ja = 0;
            for (int j = 0; j < n; j++) ja |= abs(todas[j].y - b[i].y) < 8 && abs(todas[j].x - b[i].x) < 8;
            if (!ja) todas[n++] = b[i];
        }
    }
    acompanhar(todas, n, 0);
}

// ---------- mapa por cima da tela ----------
// Os ícones de remnant formam um desenho fixo que anda junto com a câmera. Guardo o desenho (x, y) e só procuro o
// deslocamento atual. Cada barra lida diz qual ícone é o dela (no_mapa), e a etiqueta fica nele.
typedef struct { float x, y; int visto; Barra info; float erro; Painel op; int id; } NoMapa; // op = as opções do altar ainda sem escolha, se você já abriu o painel; id = de qual Seguida vieram; info.n 0 = ainda não vi as runas; erro = a que distância a barra apontou, na melhor vez
static NoMapa mapa[MAX_MAPA]; static int n_mapa, mapa_aberto;
static float des_x, des_y; static DWORD mapa_quando;

// Onde um ícone azul não é do mapa: o minimapa do canto, os globos (a borda do escudo parece um remnant), as habilidades e os buffs.
// Um desses, aprendido como parte do mapa, seguraria o desenho na tela com o mapa fechado.
static int no_minimapa(float x, float y, int larg) {
    float h = (float)foto_h;
    return (x > larg - h * .21f && y < h * .265f) || (y > h * .8f && x < h * .22f) || (y > h * .8f && x > larg - h * .22f) || (y > h * .86f && (x < h * .48f || x > larg - h * .63f)) || (y < h * .075f && x < h * .42f);
}

// Descobre o deslocamento que faz mais ícones caírem no lugar certo. Exige 3, ou 1 se for perto do anterior.
static LARGE_INTEGER medido;
static float vel_x, vel_y;
static double segundos(LARGE_INTEGER de);
static int encaixar_mapa(const Ponto *p, int n) {
    int melhor = 0; float mx = 0, my = 0, dist = 1e9f, folga = foto_h / 360.f;
    int recente = GetTickCount() - mapa_quando < 1500;
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n_mapa; j++) {
            float dx = p[i].x - mapa[j].x, dy = p[i].y - mapa[j].y, sx = 0, sy = 0; int c = 0;
            for (int a = 0; a < n; a++)
                for (int b = 0; b < n_mapa; b++) {
                    float ex = p[a].x - mapa[b].x, ey = p[a].y - mapa[b].y;
                    if (fabsf(ex - dx) <= folga && fabsf(ey - dy) <= folga) { c++; sx += ex; sy += ey; break; }
                }
            float d = hypotf(dx - des_x, dy - des_y);
            if (c < 3 && !(recente && d < foto_h / 27.f)) continue;
            if (c > melhor || (c == melhor && d < dist)) { melhor = c; dist = d; mx = sx / c; my = sy / c; }
        }
    if (!melhor) return 0;
    enc_x = mx; enc_y = my;
    if (!mapa_aberto || hypotf(mx - des_x, my - des_y) > 1.5f) { des_x = mx; des_y = my; medido = foto_hora; }
    mapa_quando = GetTickCount();
    return melhor;
}
static void soltar_contorno(void) { free(contorno.votos); free(contorno.vistos); free(contorno.azul); memset(&contorno, 0, sizeof contorno); }
static void esquecer_rota(void) { // ilha nova, ou o desenho dos ícones recomeçou: as posições antigas não servem mais
    contorno.quadros = 0; det_ok = falta_det = 0; det_visto[0] = eu_visto[0] = -9999; rota_feita.ok = rota_ligada = 0; postos.n = 0; // a contagem continua valendo: os ícones voltam na próxima foto
    if (!tem_log) memoria_zerar(&postos); // sem o Client.txt não sei se é outra ilha
    if (contorno.votos && calculando) contorno_iniciar(&contorno); // a conta da rota ainda lê
    else soltar_contorno(); // devolve 8 MB; a próxima foto do mapa pede de novo
    free(tinta); tinta = NULL;
    recado[0] = 0; // era da rota que acabou
}
static int minhas_janelas(int (*f)[4], int larg) { // onde a foto mostra a mim mesmo, em px; e o minimapa
    int n = 0; POINT o = {0, 0}; ClientToScreen(jogo, &o);
    for (int j = -2; j < MAX_MAPA; j++) {
        HWND h = j == -2 ? tela : j == -1 ? avisos : etiqueta[j]; RECT r;
        if (!h || !IsWindowVisible(h) || !GetWindowRect(h, &r)) continue;
        f[n][0] = r.left - o.x - 1; f[n][1] = r.top - o.y - 1; f[n][2] = r.right - o.x + 2; f[n++][3] = r.bottom - o.y + 2;
    }
    f[n][0] = (int)(larg - foto_h * .21f); f[n][1] = 0; f[n][2] = 99999; f[n++][3] = (int)(foto_h * .265f);
    return n;
}
// Uma foto do mapa aberto: soma o contorno da ilha e procura o detonador. Sem pedido de rota, só guarda o
// contorno de cada pedaço novo do mapa, numa foto que já foi tirada para as runas. O detonador é guardado assim que aparece, até trocar de ilha.
static void aprender_ilha(const Imagem *im) { ONDE(430);
    static DWORD det_vez; static unsigned faixa; static float ux, uy; float s = foto_h / 1080.f; int pedido = quer_rota || medir_ate;
    if (!contorno.votos && !contorno_iniciar(&contorno)) { soltar_contorno(); return; } // faltou memória para um dos três: tenta na próxima
    if (quer_rota && (int)(quer_ate - GetTickCount()) > 11880) return; // as etiquetas acabaram de sumir: espera sair da tela
    int novo = (quer_rota && fotos_pedido < 2) || contorno.quadros < (pedido ? 3 : 1) || hypotf(enc_x - ux, enc_y - uy) > (pedido ? 6 : 120) * s;
    if (novo) {
        fotos_pedido++;
        int fora[MAX_MAPA + 3][4], n = minhas_janelas(fora, im->w);
        for (int i = 0; i < n; i++) for (int k = 0; k < 4; k++) fora[i][k] = (int)(fora[i][k] / s);
        ux = enc_x; uy = enc_y;
        contorno_aprender(&contorno, im, (float)foto_h, enc_x, enc_y, fora, n, tinta);
    }
    float x = 0, y = 0;
    if (det_ok == 1 || (det_ok && (!pedido || calculando)) || (!pedido && GetTickCount() - det_vez < 200)) return;
    // Explorando, a procura não pode pesar: olha um oitavo da tela por foto e, se já o viu uma vez, só em volta de onde ele deve estar.
    float de = 0, ate = (float)foto_h;
    if (!pedido) {
        float alvo = det_visto[1] * s + enc_y + 4 * s;
        if (++faixa & 1 && det_visto[0] > -9999) { de = alvo - 6 * s; ate = alvo + 7 * s; } else { de = foto_h / 8.f * (faixa / 2 % 8); ate = de + foto_h / 8.f; }
    }
    det_vez = GetTickCount();
    if (achar_detonador(im, (float)foto_h, de, ate, &x, &y)) { // vale quando aparece duas vezes no mesmo ponto do mapa; sem pedido, só depois de o mapa andar: o cenário não anda junto
        x = (x - enc_x) / s; y = (y - enc_y) / s;
        if (hypotf(x - det_visto[0], y - det_visto[1]) >= 3) { det_visto[0] = x; det_visto[1] = y; det_enc[0] = enc_x; det_enc[1] = enc_y; }
        else if (pedido || hypotf(enc_x - det_enc[0], enc_y - det_enc[1]) > 10 * s) { det_ok = 1; det_u[0] = x; det_u[1] = y; if (falta_det) { recado[0] = 0; mudancas++; } quer_aqui = falta_det = det_meio = 0; }
    }
    if (quer_aqui && achar_eu(im, (float)foto_h, &x, &y)) { // "Estou no detonador": o meu X, parado em duas fotos
        x = (x - enc_x) / s; y = (y - enc_y) / s;
        if (hypotf(x - eu_visto[0], y - eu_visto[1]) < 1.5f) { det_ok = 2; det_u[0] = x; det_u[1] = y; quer_aqui = falta_det = det_meio = 0; }
        eu_visto[0] = x; eu_visto[1] = y;
    } else if (quer_aqui && (int)(quer_ate - GetTickCount()) < 8000) { // 4 s sem ver o X (algo por cima): o mapa abre com você no meio, mais o arrasto que eu tiver visto
        det_ok = 2; det_meio = 1; det_u[0] = (im->w / 2.f + arr_x - enc_x) / s; det_u[1] = (foto_h * .4815f + arr_y - enc_y) / s; quer_aqui = falta_det = 0;
    }
}
// O mapa abre com o jogador no meio da tela, mas as setas arrastam o desenho. arr_x, arr_y = quanto ele está fora do meio, pelo X laranja.
// O X pode estar debaixo de uma etiqueta ou fora da tela: aí arr_visto = 0 e fica o último valor.
static void ver_arrasto(const Imagem *im) { // na mesma foto dos ícones
    static DWORD vez; float s = foto_h / 1080.f, cx = im->w / 2.f, cy = foto_h * .4815f, x, y; arr_visto = 0;
    for (int k = 0; k < 3 && !arr_visto; k++) { // onde estava, no meio, e só então a tela toda
        float ax = k ? 0 : arr_x, ay = k ? 0 : arr_y, r = 12 * s;
        int perto[4] = {(int)(cx + ax - r), (int)(cy + ay - r), (int)(cx + ax + r), (int)(cy + ay + r)};
        if (k == 2 && GetTickCount() - vez < 400) return;
        if (k == 2) vez = GetTickCount();
        if (!achar_eu_em(im, (float)foto_h, k < 2 ? perto : NULL, &x, &y)) continue;
        arr_visto = 1; arr_x = x - cx; arr_y = y - cy; arr_des[0] = des_x; arr_des[1] = des_y;
        if (hypotf(arr_x, arr_y) < 3 * s) arr_x = arr_y = 0;
    }
}
static void ler_mapa(const Imagem *im) { ONDE(410); // tela inteira: aprende ícones novos
    // Leva a posição para o instante da foto; comparar com outro instante daria um tranco na etiqueta.
    float dt = (float)(segundos(medido) - segundos(foto_hora));
    if (mapa_aberto && dt > 0 && dt < .5f) { des_x += vel_x * dt; des_y += vel_y * dt; medido = foto_hora; }
    Ponto p[MAX_MAPA]; int n = 0, k = achar_icones(im, foto_h, p, MAX_MAPA);
    for (int i = 0; i < k; i++) if (!no_minimapa(p[i].x, p[i].y, im->w)) p[n++] = p[i];
    mapa_aberto = n && n_mapa && encaixar_mapa(p, n);
    if (!mapa_aberto && n >= 3) { // primeiro mapa, ou o guardado veio de outra tela (carregamento, árvore...): sem etiqueta nele, recomeça
        int j = 0;
        while (j < n_mapa && !mapa[j].info.n && !mapa[j].op.n) j++;
        if (j == n_mapa) { n_mapa = 0; des_x = des_y = vel_x = vel_y = enc_x = enc_y = 0; esquecer_rota(); medido = foto_hora; mapa_quando = GetTickCount(); mapa_aberto = 1; }
    }
    if (!mapa_aberto) { vel_x = vel_y = arr_x = arr_y = 0; return; } // ao reabrir, o mapa volta para o meio
    for (int j = 0; j < n_mapa; j++) mapa[j].visto = 0;
    for (int i = 0; i < n; i++) {
        int j = 0;
        while (j < n_mapa && hypotf(p[i].x - des_x - mapa[j].x, p[i].y - des_y - mapa[j].y) > foto_h / 135.f) j++;
        if (j == MAX_MAPA) { // cheio: troca um que não aparece mais e nunca teve runas
            for (j = 0; j < MAX_MAPA && (mapa[j].visto || mapa[j].info.n || mapa[j].op.n); j++) ;
            if (j == MAX_MAPA) continue;
            mapa[j] = (NoMapa){.x = p[i].x - des_x, .y = p[i].y - des_y};
        }
        if (j == n_mapa) mapa[n_mapa++] = (NoMapa){.x = p[i].x - des_x, .y = p[i].y - des_y};
        mapa[j].visto = 1;
    }
    if (n_seguidas) ver_arrasto(im);
    if (na_ilha) aprender_ilha(im);
}
// Guarda a ordem dos explosivos: a contagem em toda foto inteira; os ícones, que custam mais, quando ela muda ou ainda falta algum.
static void lembrar_explosivos(const Imagem *im) {
    static int vez, tentou; int seta = 0, antes = postos.restam, restam = ler_contagem(im, (float)foto_h, &seta), k; float e[MAX_EXP][2], s = foto_h / 1080.f;
    exp_mudou |= calculando && restam >= 0 && restam != conta_rota; // já na primeira leitura diferente: desfazer e repor pode deixar uma foto só no meio
    if (restam < 0 || !memoria_contar(&postos, restam, seta)) return;
    if (restam != antes) tentou = 0;
    if (!mapa_aberto || (k = postos_ja(&postos)) < 1) return;
    if (!quer_rota && restam == antes && (postos.n == k || tentou >= 8 || ++vez % 3)) return; // algum coberto: desiste até a contagem mudar ou você pedir a rota
    tentou++;
    int n = achar_explosivos(im, (float)foto_h, e, MAX_EXP);
    for (int i = 0; i < n; i++) { e[i][0] = (e[i][0] - enc_x) / s; e[i][1] = (e[i][1] - enc_y) / s; }
    memoria_icones(&postos, (const float (*)[2])e, n);
}
static int fotografar(int w); static int fotografar_parte(int x, int y, int w, int h);
static double segundos(LARGE_INTEGER de) {
    static LARGE_INTEGER f; LARGE_INTEGER t;
    if (!f.QuadPart) QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    return (double)(t.QuadPart - de.QuadPart) / f.QuadPart;
}
static int ler_mapa_ja(int larg) { // a tela inteira; devolve 1 se o mapa está andando
    float ax = des_x, ay = des_y; LARGE_INTEGER am = medido;
    int w = fotografar(larg);
    if (w) {
        Imagem im = {foto_px, w, foto_h, foto_passo};
        vel_x = vel_y = 0;
        ler_mapa(&im); // não achou = mapa fechado, e as etiquetas saem na hora
        float d = (float)(segundos(am) - segundos(foto_hora));
        if (mapa_aberto && d > .004f && d < .3f) { vel_x = (des_x - ax) / d; vel_y = (des_y - ay) / d; }
    }
    int andando = mapa_aberto && hypotf(vel_x, vel_y) > foto_h / 270.f;
    if (!andando) vel_x = vel_y = 0;
    return andando;
}
// Segue o mapa olhando só um quadradinho em volta de um ícone conhecido, e estima a velocidade: entre uma medida e
// outra a etiqueta anda junto, em vez de correr atrás. Devolve 1 se o mapa está andando.
static int seguir_mapa(int larg) { ONDE(420);
    static int guia = -1;
    float dt = (float)segundos(medido), px_ = des_x, py_ = des_y;
    if (dt < .5f) { px_ += vel_x * dt; py_ += vel_y * dt; } // onde o mapa deve estar agora
    int m = foto_h / 45, achou = 0, tentou = 0;
    // Primeiro o mesmo ícone da última vez; se falhar, os outros. Os sem etiqueta vêm antes: nada meu os cobre.
    for (int volta = -1; volta < 2 && !achou; volta++)
        for (int k = volta < 0 ? guia : 0; k >= 0 && k < n_mapa && !achou && tentou < 3; k = volta < 0 ? n_mapa : k + 1) {
            int x = (int)(mapa[k].x + px_) - m, y = (int)(mapa[k].y + py_) - m, l = 2 * m;
            if (!mapa[k].visto || (volta >= 0 && (mapa[k].info.n > 0) != volta) || x < 0 || y < 0 || x + l > larg || y + l > foto_h || (aberto && x < painel.x0 + painel.lado * 16) || no_minimapa((float)x + m, (float)y + m, larg)) continue;
            tentou++;
            LARGE_INTEGER t; QueryPerformanceCounter(&t);
            if (!fotografar_parte(x, y, l, l)) continue;
            Imagem im = {foto_px + (size_t)y * foto_passo + x * 4, l, l, foto_passo};
            Ponto q;
            if (!achar_icones(&im, foto_h, &q, 1)) continue;
            float nx = q.x + x - mapa[k].x, ny = q.y + y - mapa[k].y;
            if (dt > .004f && dt < .5f && mapa_aberto) {
                float a = dt > .08f ? 1 : .3f; // suaviza: a posição vem em pixels inteiros
                vel_x += a * ((nx - des_x) / dt - vel_x); vel_y += a * ((ny - des_y) / dt - vel_y);
            } else vel_x = vel_y = 0;
            des_x = nx; des_y = ny; medido = t; guia = k; achou = 1;
        }
    if (!achou) { // dash, rolamento ou mapa fechado: olha a tela inteira já. O desenho dos ícones acha o mapa a qualquer distância.
#ifdef VIGIA
        if (qd.dup) { // o vigia está ligado: a foto da placa de vídeo num passo só espera menos que o BitBlt e não pede um bitmap de 8 MB
            int espera = qd.pedido, andando = -1;
            if (quadro_pedir(jogo) && quadro_ler() == 1) { andando = ler_mapa_ja(larg); quadro_fechar(); }
            if (espera && qd.dup) quadro_pedir(jogo); // a foto que o vigia ia ler
            if (andando >= 0) return andando;
        }
#endif
        return ler_mapa_ja(larg);
    }
    mapa_quando = GetTickCount();
    int andando = mapa_aberto && hypotf(vel_x, vel_y) > foto_h / 270.f;
    if (!andando) vel_x = vel_y = 0;
    return andando;
}
static Barra pintada[MAX_MAPA]; // o que o desenho da rota já escreveu em cima de cada remnant
static COLORREF aro_pintado[MAX_MAPA]; static int marca[MAX_MAPA]; static int gravada(const Barra *b, const Opcao *o);
static int tirar_do_mapa(const Barra *f) { // esta escolha foi desfeita. 0 = há dois altares com ela, e não sei qual: fica como está
    int k = -1;
    for (int j = 0; j < n_mapa; j++) if (iguais(&mapa[j].info, f)) { if (k >= 0) return 0; k = j; }
    if (k >= 0) { mapa[k].info.n = mapa[k].op.n = 0; if (pintada[k].n) repintar_rota(); } // as opções também: pode ter sido um reroll
    return 1;
}
static int icone_da_barra(const Barra *b, int larg, float ax, float ay, float *menor) { // o ícone mais perto de onde a barra aponta, até *menor
    Ponto q = no_mapa(meio(b), b->y, larg, foto_h); int perto = -1;
    for (int j = 0; j < n_mapa; j++) {
        float d = hypotf(mapa[j].x + des_x - q.x - ax, mapa[j].y + des_y - q.y - ay);
        if (d < *menor) { *menor = d; perto = j; }
    }
    return perto;
}
// Um ícone coberto em parte (baú no mapa) não passa na procura normal. Se uma barra aponta um lugar sem ícone nenhum,
// olho ali por meio ícone. Sem nada à vista não invento: com o mapa arrastado sem eu ver, o lugar estaria errado.
static void achar_cobertos(const Imagem *im) { ONDE(450);
    if (!mapa_aberto) return;
    int certo = arr_visto && hypotf(des_x - arr_des[0], des_y - arr_des[1]) < foto_h / 360.f, nf = -1, fora[MAX_MAPA + 3][4];
    for (int s = 0; s < n_seguidas && n_mapa < MAX_MAPA; s++) {
        const Barra *b = &seguida[s].lida;
        if (!iguais(&seguida[s].firme, b) || (b->n < 2 && !(b->n == 1 && seguida[s].lista.n))) continue;
        int voltas = !certo && (arr_x || arr_y) ? 2 : 1, ja = 0; // como em ligar_mapa: pelo arrasto visto ou pelo meio
        for (int k = 0; k < voltas; k++) { float menor = foto_h / 60.f; ja |= icone_da_barra(b, im->w, k ? 0 : arr_x, k ? 0 : arr_y, &menor) >= 0; }
        for (int k = 0; k < voltas && !ja; k++) {
            Ponto q = no_mapa(meio(b), b->y, im->w, foto_h), o = {0, 0};
            q.x += k ? 0 : arr_x; q.y += k ? 0 : arr_y;
            if (!achar_meio_icone(im, (float)foto_h, q.x, q.y, foto_h / 180.f, &o) || no_minimapa(o.x, o.y, im->w)) continue;
            int tapado = 0; // as runas das barras e as minhas janelas também têm desenho azul
            for (int j = 0; j < n_seguidas; j++) { const Barra *c = &seguida[j].lida; tapado |= o.x > c->x - foto_h * .04f && o.x < c->x + c->casas * foto_h * .0526f && fabsf(o.y - c->y) < foto_h * .022f; }
            if (nf < 0) nf = minhas_janelas(fora, im->w);
            for (int j = 0; j < nf; j++) tapado |= o.x >= fora[j][0] && o.x < fora[j][2] && o.y >= fora[j][1] && o.y < fora[j][3];
            if (!tapado) { mapa[n_mapa++] = (NoMapa){.x = o.x - des_x, .y = o.y - des_y}; ja = 1; }
        }
    }
}
// ---------- opções dos altares ainda sem escolha ----------
static int na_lista(const Painel *t, int n, const int *runa) { int k = 0; while (k < t->n && (t->l[k].n != n || memcmp(t->l[k].runa, runa, n * sizeof(int)))) k++; return k; }
static int legivel(const Linha *l) { for (int z = 0; z < l->n; z++) if (l->runa[z] < 0) return 0; return l->n > 0; }
// O painel p mostra a lista t rolada? *d = linha de t em que p começa. As linhas de um altar ficam sempre na mesma ordem; num reroll, a ordem não bate.
static int encaixe(const Painel *t, const Painel *p, int *d) {
    int melhor = 0;
    for (int e = 1 - p->n; e < t->n; e++) {
        int bate = 0, nao = 0;
        for (int q = 0; q < p->n; q++) if (q + e >= 0 && q + e < t->n && legivel(&p->l[q]) && legivel(&t->l[q + e])) {
            if (p->l[q].n == t->l[q + e].n && !memcmp(p->l[q].runa, t->l[q + e].runa, p->l[q].n * sizeof(int))) bate++; else nao++;
        }
        if (bate > melhor && nao * 3 <= bate) { melhor = bate; *d = e; }
    }
    return melhor >= (t->n < 2 || p->n < 2 ? 1 : 2);
}
static int juntar(Painel *t, const Painel *p) { // soma o que o painel mostra às opções guardadas; se são outras, ficam só as novas. 1 = mudou
    static Painel r; int d = 0, antes = t->n;
    if (!p->n) return 0;
    if (!t->n || !encaixe(t, p, &d)) { *t = *p; return 1; }
    int de = d < 0 ? d : 0, ate = t->n > d + p->n ? t->n : d + p->n;
    for (r.n = 0; r.n < MAX_LINHAS && de + r.n < ate; r.n++) {
        int i = de + r.n, novo = i >= d && i < d + p->n, velho = i >= 0 && i < t->n;
        r.l[r.n] = novo && (!velho || legivel(&p->l[i - d])) ? p->l[i - d] : t->l[i];
    }
    *t = r;
    return t->n != antes;
}
static int combina(const Barra *b, const Painel *p) { // as opções são deste altar sem escolha? A runa fixa dele está em todas as linhas, na mesma casa
    int bate = 0, cabe = 1;
    for (int i = 0; i < p->n; i++) { const Linha *l = &p->l[i]; cabe &= l->n <= b->casas; bate += b->fixa < l->n && l->runa[b->fixa] == b->runa[0]; }
    return cabe && bate * 4 >= p->n * 3; // uma linha pode ser lida errado
}
static void passar_lista(const Painel *t, int e) { // o altar escolheu a linha que está na escolha e: as opções vão com ela, também as ilegíveis, que guardam a numeração
    if (e < 0 || !t->n || na_lista(t, escolha[e].n, escolha[e].runa) == t->n) return; // meio tapada, ou deu reroll
    int d; if (!escolha[e].lista.n || encaixe(&escolha[e].lista, t, &d)) juntar(&escolha[e].lista, t);
}
static int pedida[MAX_MAPA]; // o desenho da rota diz "escolha: linha N" neste
static Barra so_runas(const Barra *f) { Barra b = *f; b.x = b.y = b.liq = b.casas = b.fixa = 0; return b; }
static void escolheu(Seguida *s, int e) {
    if (na_lista(&s->lista, escolha[e].n, escolha[e].runa) == s->lista.n) return;
    passar_lista(&s->lista, e); s->lista.n = 0; mudancas++;
    for (int j = 0; j < n_mapa; j++) if (mapa[j].id == s->id && mapa[j].op.n && !mapa[j].info.n) { mapa[j].info = so_runas(&s->firme); mapa[j].op.n = 0; if (pedida[j]) repintar_rota(); }
}
static void perdeu_lista(Seguida *s) { // a runa fixa mudou: com o painel aberto é reroll; andando, a barra seguida passou a ser a de outro altar
    s->lista.n = 0;
    for (int j = 0; j < n_mapa; j++) if (mapa[j].id == s->id) { if (aberto) mapa[j].op.n = 0; mapa[j].id = 0; }
}
static int ligar_livre(Seguida *s, int larg, int certo) { // prende as opções dele ao ícone. 1 = mudou
    const Barra *b = &s->lida; float menor = foto_h / (certo ? 60.f : 180.f); int perto, outro = -1, d;
    if (!combina(b, &s->lista)) return 0; // a barra seguida já é outra
    for (int i = 0; !aberto && i < n_seguidas; i++) if (&seguida[i] != s && iguais(&seguida[i].lida, b)) return 0; // andando, duas com a mesma runa fixa podem se confundir
    perto = icone_da_barra(b, larg, arr_x, arr_y, &menor);
    if (perto < 0 && !certo && (arr_x || arr_y)) perto = icone_da_barra(b, larg, 0, 0, &menor);
    if (certo || perto < 0) s->chute = 0;
    else if (mapa[perto].id != s->id || !mapa[perto].op.n) { // sem ver o X: as mesmas regras do altar já escolhido
        if (s->chute != perto + 1) { s->chute = perto + 1; s->chute_quando = GetTickCount(); }
        if (GetTickCount() - s->chute_quando < 300) return 0;
    }
    if (perto < 0) return 0;
    if (!certo) menor += foto_h / 60.f;
    NoMapa *m = &mapa[perto];
    for (int j = 0; j < n_mapa; j++) if (j != perto && mapa[j].op.n && !mapa[j].info.n && (mapa[j].id == s->id || (hypotf(mapa[j].x - m->x, mapa[j].y - m->y) < foto_h / 18.f && encaixe(&mapa[j].op, &s->lista, &d)))) outro = j;
    if (outro >= 0 && mapa[outro].erro <= menor) return mapa[outro].id == s->id ? juntar(&mapa[outro].op, &s->lista) : 0; // um altar tem um ícone só: fica o que a barra acertou mais de perto
    if (m->info.n) { // este ícone tinha escolha. Se ela está entre estas opções, foi desfeita; senão, não dá para saber de quem são
        if (!certo || na_lista(&s->lista, m->info.n, m->info.runa) == s->lista.n) return 0;
        m->info.n = m->op.n = 0; if (pintada[perto].n) repintar_rota();
    } else if (m->op.n && m->id != s->id && m->erro < menor && !encaixe(&m->op, &s->lista, &d)) return 0; // já é de outro altar, que apontou melhor
    if (outro >= 0) mapa[outro].op.n = 0;
    if (!m->op.n || m->id != s->id || menor < m->erro) m->erro = menor;
    int novo = !m->op.n; m->id = s->id;
    return juntar(&m->op, &s->lista) | novo;
}
static void ligar_mapa(int larg) { ONDE(440); // qual ícone é o de cada barra na tela
    if (!mapa_aberto) return;
    static unsigned visto; int novos = 0, certo = arr_visto && hypotf(des_x - arr_des[0], des_y - arr_des[1]) < foto_h / 360.f; // andou depois da foto do X: posso ser eu andando ou o mapa arrastado
    for (int s = 0; s < n_seguidas; s++) {
        const Barra *f = &seguida[s].firme; int *chute = &seguida[s].chute;
        if (f->n == 1 && seguida[s].lista.n && iguais(f, &seguida[s].lida)) novos |= ligar_livre(&seguida[s], larg, certo);
        if (f->n < 2 || !iguais(f, &seguida[s].lida)) continue;
        float menor = foto_h / (certo ? 60.f : 180.f); int perto = icone_da_barra(&seguida[s].lida, larg, arr_x, arr_y, &menor);
        if (perto < 0 && !certo && (arr_x || arr_y)) perto = icone_da_barra(&seguida[s].lida, larg, 0, 0, &menor); // pode ter voltado ao meio
        if (certo || perto < 0) *chute = 0;
        else if (!iguais(&mapa[perto].info, f)) { // sem ver o X: só com encaixe justo, que dure, e se nenhum outro ícone já é deste altar
            int ja = 0; for (int j = 0; j < n_mapa; j++) ja |= iguais(&mapa[j].info, f);
            if (*chute != perto + 1) { *chute = perto + 1; seguida[s].chute_quando = GetTickCount(); }
            if (ja || GetTickCount() - seguida[s].chute_quando < 300) continue;
        }
        if (perto < 0) continue;
        if (!certo) menor += foto_h / 60.f; // vale menos que qualquer ligação feita vendo o X
        else for (int j = 0; j < n_mapa; j++) if (j != perto && mapa[j].erro >= foto_h / 60.f && iguais(&mapa[j].info, f)) mapa[j].info.n = 0; // aquela foi sem ver o X
        // Um remnant tem um ícone só. Andando, a barra pode apontar por um instante para o vizinho: fica o que ela acertou mais de perto.
        int outro = -1;
        for (int j = 0; j < n_mapa; j++) if (j != perto && iguais(&mapa[j].info, f) && hypotf(mapa[j].x - mapa[perto].x, mapa[j].y - mapa[perto].y) < foto_h / 18.f) outro = j;
        if (outro >= 0 && mapa[outro].erro <= menor) continue;
        if (outro >= 0) mapa[outro].info.n = 0;
        if (!iguais(&mapa[perto].info, f) || menor < mapa[perto].erro) mapa[perto].erro = menor;
        novos |= !iguais(&mapa[perto].info, f);
        mapa[perto].info = so_runas(f);
        if (na_lista(&mapa[perto].op, f->n, f->runa) < mapa[perto].op.n) { passar_lista(&mapa[perto].op, achar(f->n, f->runa)); mapa[perto].op.n = 0; }
    }
    // No mapa, liq = vale dar reroll. Refaz a conta só quando algo mudou.
    int mudou = 0;
    for (int j = 0; j < n_mapa; j++) if (mapa[j].info.n) {
        int e = achar(mapa[j].info.n, mapa[j].info.runa);
        if (novos || visto != mudancas) marca[j] = e >= 0 && vale_reroll(e);
        mudou |= pedida[j] || (pintada[j].n && (pintada[j].liq != marca[j] || !iguais(&pintada[j], &mapa[j].info))); mapa[j].info.liq = marca[j];
        mudou |= pintada[j].n && aro_pintado[j] != aro_reroll(&mapa[j].info);
    }
    for (int i = 0; rota_ligada && i < rota_feita.p.nr; i++) mudou |= pedindo[rota_feita.idx[i]] != (falta_trocar(i) ? linha_pedida(i) : 0); // travou ou destravou: o rótulo some ou volta sozinho
    if (rota_ligada && (novos || visto != mudancas)) for (int i = 0; i < rota_feita.p.nr; i++) { // trocou para outra coisa que não a pedida, ou deu reroll
        const Barra *b = &mapa[rota_feita.idx[i]].info; const Pedido *p = &rota_feita.p;
        if (p->era[i] >= 0) { // travou antes da troca pedida: a conta com ela já não vale
            int e = b->n ? achar(b->n, b->runa) : -1; rota_velha |= b->n && !gravada(b, &p->op[i][p->usa[i]]) && (!gravada(b, &p->op[i][p->era[i]]) || (e >= 0 && escolha[e].trava == TRAVADA)); continue; }
        const Painel *t = &mapa[rota_feita.idx[i]].op; const Opcao *o = &p->op[i][p->usa[i]]; int k = 0, sao = 0, lidas = 0; // estava sem escolha
        if (b->n) { while (k < p->nop[i] && !gravada(b, &p->op[i][k])) k++; rota_velha |= k < p->nop[i] ? k != p->usa[i] && !gravada(b, o) : !contem(o->n, o->runa, b->n, b->runa); } // um pedaço da pedida é ela meio tapada
        else for (int q = 0; q < t->n; q++) if (legivel(&t->l[q])) { lidas++; for (k = 0; k < p->nop[i]; k++) if (p->op[i][k].n == t->l[q].n && !memcmp(p->op[i][k].runa, t->l[q].runa, t->l[q].n * sizeof(int))) { sao++; break; } }
        rota_velha |= sao * 2 < lidas; // reroll: as opções são outras
    }
    visto = mudancas;
    if (mudou) repintar_rota();
}

// O painel aberto é de um remnant cuja barra está na tela? Então ele já foi escolhido, e esta é a linha.
// Vale a barra, e não o clique: ela mostra o que está de fato gravado. Antes do Liquid Verisium dá para trocar de linha.
static void ligar_a(int e, int i) { // este painel é da escolha e, que está na linha i
    atual = e; linha_escolhida = i;
    Painel *t = &escolha[e].lista;
    if (palpite && !t->n) return; // sem lista para conferir: não mistura as opções de um altar com as de outro
    static uint32_t lida; uint32_t s = assinatura(&painel); if (s != lida) { lida = s; return; } // só mexe na lista com duas leituras iguais: uma errada, sozinha, não conta
    int r = na_rota(e), antes = r >= 0 ? linha_pedida(r) : 0;
    juntar(t, &painel); // rolando a lista, vai somando. O que o painel mostra agora corrige o que foi lido errado: senão a rota pediria uma linha que não existe
    if (r < 0 || linha_pedida(r) == antes) return;
    if (!linha_pedida(r) && falta_trocar(r)) rota_velha = 1;
    repintar_rota();
}
static void dourar(int n, const int *ouro) { // o que o remnant mostra dourado é dourado em todas as linhas
    for (int k = 0; k < n; k++) if (ouro[k]) for (int q = 0; q < painel.n; q++) if (k < painel.l[q].n) painel.l[q].ouro[k] = 1;
}
static float longe_de_mim(const Barra *b) { RECT c; GetClientRect(jogo, &c); return hypotf(meio(b) - c.right / 2.f, b->y - c.bottom * .4815f); }
static Seguida *livre_do_painel; // o altar sem escolha do painel aberto
static float sem_escolha(void) { // a que distância está um altar sem escolha que combina com este painel
    float menor = 1e9f, segundo = 1e9f; livre_do_painel = NULL;
    for (int j = 0; j < n_seguidas; j++) {
        const Barra *b = &seguida[j].lida; float d = longe_de_mim(b);
        if (b->n != 1 || seguida[j].firme.n != 1 || !combina(b, &painel)) continue;
        if (d < menor) { segundo = menor; menor = d; livre_do_painel = &seguida[j]; } else segundo = fminf(segundo, d);
    }
    if (menor > foto_h * .45f || segundo - menor < foto_h * .15f) livre_do_painel = NULL; // longe demais, ou dois possíveis: não guarda as opções de nenhum
    if (livre_do_painel && mapa_aberto) { // a barra do altar aberto pode estar atrás do painel: com outro sem escolha mais perto de mim no mapa que o desta barra, não dá para saber de quem é
        RECT c; GetClientRect(jogo, &c); const Barra *b = &livre_do_painel->lida; Ponto q = no_mapa(meio(b), b->y, c.right, foto_h); float x = c.right / 2.f, y = c.bottom * .4815f, dele = hypotf(q.x - x, q.y - y);
        float perto_dele = foto_h / 60.f; int meu = icone_da_barra(b, c.right, arr_x, arr_y, &perto_dele);
        for (int j = 0; j < n_mapa; j++) { float u = mapa[j].x + des_x - arr_x, v = mapa[j].y + des_y - arr_y; if (!mapa[j].info.n && j != meu && hypotf(u - x, v - y) < dele - foto_h / 360.f) livre_do_painel = NULL; }
    }
    return menor;
}
static int livre_na_rota(void) { // o lugar na lista da rota do altar sem escolha que está com o painel aberto, ou -1
    if (livre_id && rota_ligada && rota_feita.ok) for (int i = 0; i < rota_feita.p.nr; i++) { const NoMapa *m = &mapa[rota_feita.idx[i]]; if (rota_feita.p.era[i] < 0 && !m->info.n && m->op.n && m->id == livre_id) return i; }
    return -1;
}
static void ligar_painel(void) { ONDE(330);
    linha_escolhida = atual = -1; palpite = livre_id = 0;
    float livre = sem_escolha();
    for (int parte = 0; parte < 2; parte++) // primeiro barra igual à linha; depois barra meio tapada, com 3 runas ou mais
        for (int i = 0; i < painel.n; i++)
            for (int j = 0; j < n_seguidas; j++) {
                const Linha *l = &painel.l[i]; const Barra *b = seguida[j].firme.n ? &seguida[j].firme : &seguida[j].lida;
                if (parte ? b->n < 3 || b->n >= l->n || !contem(l->n, l->runa, b->n, b->runa) : b->n != l->n || memcmp(b->runa, l->runa, b->n * sizeof(int))) continue;
                if (longe_de_mim(&seguida[j].lida) > livre) continue; // o painel é do que está ao seu lado
                if (!legivel(l)) continue; // com runa não reconhecida, não anota
                if (!parte) dourar(b->n, b->ouro);
                ligar_a(anotar(l->n, l->runa, l->ouro, parte ? achar(b->n, b->runa) : -1), i);
                return;
            }
    if (livre_do_painel) { juntar(&livre_do_painel->lista, &painel); livre_id = livre_do_painel->id; }
    if (livre < 1e9f) return; // ainda não escolheu
    // A barra dele ficou atrás do painel. Se já o vi antes, a lista diz qual é; entre dois possíveis, o mais perto do jogador, que precisa estar ao lado para abrir.
    int e_ = -1, i_ = -1, iguais_ = 0; float melhor = 1e9f; RECT c; GetClientRect(jogo, &c);
    for (int e = 0; e < n_escolhas; e++) for (int i = 0; !escolha[e].manual && i < painel.n; i++) {
        const Escolha *a = &escolha[e]; float d = 1e6f; int bate = 0, lidas = 0;
        if (!mesma(a, painel.l[i].n, painel.l[i].runa)) continue;
        for (int q = 0; q < painel.n; q++) { int ruim = 0; for (int z = 0; z < painel.l[q].n; z++) ruim |= painel.l[q].runa[z] < 0; lidas += !ruim; bate += na_lista(&a->lista, painel.l[q].n, painel.l[q].runa) < a->lista.n; }
        if (a->lista.n && bate * 4 < lidas * 3) continue; // as opções dele são outras; uma linha pode ser lida errado
        for (int j = 0; mapa_aberto && j < n_mapa; j++) if (mapa[j].info.n && mesma(a, mapa[j].info.n, mapa[j].info.runa)) d = hypotf(mapa[j].x + des_x - c.right / 2.f - arr_x, mapa[j].y + des_y - c.bottom * .4815f - arr_y);
        if (d < melhor) { melhor = d; e_ = e; i_ = i; iguais_ = 0; } else if (d == melhor) iguais_ = 1;
        break;
    }
    if (e_ >= 0 && !iguais_) { palpite = 1; dourar(escolha[e_].n, escolha[e_].ouro); ligar_a(e_, i_); }
}

// ---------- foto do jogo ----------
static void soltar_foto(void) {
    if (foto) { SelectObject(foto_dc, foto_nada); DeleteObject(foto); }
    foto = NULL; dib_px = NULL; dib_w = dib_h = 0;
}
static void soltar_foto_parada(void) { if (foto && dib_w * dib_h > 65536 && GetTickCount() - dib_uso > 5000) soltar_foto(); } // com a foto da placa de vídeo o bitmap grande (8 MB) não serve para nada
static int caber(int w, int h) { // o bitmap só cresce até o que cada foto pede
    if (!foto || w > dib_w || h > dib_h) {
        if (w < dib_w) w = dib_w;
        if (h < dib_h) h = dib_h;
        soltar_foto();
        if (!foto_dc) foto_dc = CreateCompatibleDC(NULL);
        BITMAPINFO b = {.bmiHeader = {sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB, 0, 0, 0, 0, 0}};
        foto = CreateDIBSection(foto_dc, &b, DIB_RGB_COLORS, (void **)&dib_px, NULL, 0);
        if (!foto) return 0;
        foto_nada = SelectObject(foto_dc, foto); dib_w = w; dib_h = h; dib_uso = GetTickCount();
    }
    if (w * h > dib_w * dib_h / 2) dib_uso = GetTickCount();
    return 1;
}
static int fotografar(int w) { ONDE(210);
    RECT r; POINT o = {0, 0};
    GetClientRect(jogo, &r); ClientToScreen(jogo, &o);
    if (r.bottom < 600) return 0;
    if (w > r.right) w = r.right;
    if (r.bottom != foto_h) { painel.lado = 0; aberto = 0; foto_w = 0; foto_h = r.bottom; soltar_foto(); n_mapa = mapa_aberto = 0; esquecer_rota(); } // o que está em px é da resolução antiga
    if (w > foto_w) foto_w = w;
#ifdef VIGIA
    Imagem q;
    if (quadro_do_jogo(jogo, &q) && q.h == foto_h && q.w >= w) { // a foto da placa de vídeo já está aberta
        foto_px = (uint8_t *)q.px; foto_passo = q.passo; foto_hora = qd.hora;
        return w;
    }
#endif
    if (!caber(w, foto_h)) { reg_erro(10, "screen capture: no memory for the image"); foto_w = 0; return 0; }
    foto_px = dib_px; foto_passo = dib_w * 4;
    HDC d = GetDC(NULL);
    QueryPerformanceCounter(&foto_hora);
    BOOL ok = BitBlt(foto_dc, 0, 0, w, foto_h, d, o.x, o.y, SRCCOPY);
    ReleaseDC(NULL, d);
    GdiFlush();
    if (!ok) reg_erro(10, "screen capture failed");
    return ok ? w : 0;
}
static int fotografar_parte(int x, int y, int w, int h) { ONDE(220); // foto_px fica como se fosse a foto inteira, mas só este pedaço vale
#ifdef VIGIA
    Imagem q;
    if (quadro_do_jogo(jogo, &q) && x >= 0 && y >= 0 && x + w <= q.w && y + h <= q.h) { foto_px = (uint8_t *)q.px; foto_passo = q.passo; return 1; }
#endif
    if (!caber(w, h)) return 0;
    foto_passo = dib_w * 4; foto_px = dib_px - (ptrdiff_t)y * foto_passo - x * 4;
    POINT o = {0, 0}; ClientToScreen(jogo, &o);
    HDC d = GetDC(NULL);
    BOOL ok = BitBlt(foto_dc, 0, 0, w, h, d, o.x + x, o.y + y, SRCCOPY);
    ReleaseDC(NULL, d);
    GdiFlush();
    return ok;
}
static void guardar_tamanho(void) {
    char t[64], h[16];
    snprintf(h, sizeof h, "%d", foto_h);
    snprintf(t, sizeof t, "%d %d", (int)(painel.lado * 1000), (int)(painel.x0 * 1000));
    WritePrivateProfileStringA("tamanho", h, t, ini);
}
static void lembrar_tamanho(void) {
    char t[64], h[16]; int l, x;
    snprintf(h, sizeof h, "%d", foto_h);
    GetPrivateProfileStringA("tamanho", h, "", t, sizeof t, ini);
    float a = foto_h * 50.f / 1440; // ini editado ou corrompido: fora do que procurar() mede, lia fora da foto
    if (sscanf(t, "%d %d", &l, &x) == 2 && l > 650 * a && l < 1350 * a && x >= 0) { painel.lado = l / 1000.f; painel.x0 = x / 1000.f; }
}

static void mostrar_etiquetas(void); static int medir_sozinho(const Imagem *im); static void ler_lista(const Imagem *im);
static int quer_completa, quer_ja; // pedir a tela inteira; ler de novo já, sem esperar o próximo tique
static unsigned vez; static int so_painel; // so_painel = o vigia viu o painel abrir: a tela inteira fica para a próxima vez
static void olhar(void) { ONDE(310); // uma leitura
    static uint32_t anterior; static int confirmado;
    RECT c; GetClientRect(jogo, &c);
    // A tela inteira só serve para achar barras novas, então vai uma vez a cada três; as conhecidas são do watcher.
    int completa = !so_painel && (na_ilha || !tem_log) && (vez++ % 3 == 0 || quer_completa), faixa = (int)(c.bottom * .75f);
    int estreito = painel.lado && !aberto && !completa && c.bottom == foto_h; // painel fechado: bastam as primeiras casas
    int w = fotografar(completa ? c.right : estreito ? (int)(painel.x0 + painel.lado * 4) : faixa);
    if (!w) return;
    if (completa) quer_completa = 0;
    if (!painel.lado) lembrar_tamanho();
    Imagem im = {foto_px, w, foto_h, foto_passo}, esq = im;
    if (completa) { Barra b[MAX_BARRAS]; int n = ler_barras(&im, foto_h, b, MAX_BARRAS); acompanhar(b, n, 1); if (com_mapa()) mostrar_etiquetas(); if (com_mapa() || na_ilha) { ler_mapa(&im); if (na_ilha) lembrar_explosivos(&im); achar_cobertos(&im); ligar_mapa(w); if (na_ilha && !quer_rota) { ler_lista(&im); medir_sozinho(&im); } } if (com_mapa()) mostrar_etiquetas(); }
    if (esq.w > faixa) esq.w = faixa;
    Painel antes = painel;
    int procurar_tamanho = !painel.lado;
    if (painel.lado) {
        Imagem estreita = esq; // fechado: basta a faixa das primeiras casas
        int e = (int)(painel.x0 + painel.lado * 4);
        if (!aberto && e < esq.w) estreita.w = e;
        if (ler(&estreita, foto_h, 0, &painel)) {
            if (!aberto) {
                if (estreito) { // abriu: a faixa estreita corta as linhas
                    if (!(w = fotografar(faixa))) return; // a foto de antes pode já ter sido solta
                    esq = im = (Imagem){foto_px, w, foto_h, foto_passo};
                }
                ler(&esq, foto_h, 0, &painel);
            }
        }
        else if (!aberto && !estreito && ++falhas % 5 == 0) { // de vez em quando procura de novo; quase sempre no mesmo tamanho
            procurar_tamanho = 1;
            if (falhas % 40) escala_busca = (int)((antes.lado * 1440 / (foto_h * 50.f) - .76f) / .025f + .5f);
        }
    }
    if (procurar_tamanho) {
        Painel novo = {0};
        for (int i = 0; i < (na_ilha && !confirmado ? 4 : 1) && !novo.n; i++) { ler(&esq, foto_h, escala_busca, &novo); escala_busca = (escala_busca + 1) % ESCALAS; }
        if (novo.n) painel = novo;
    }
    if (!painel.n) { aberto = 0; anterior = 0; linha_escolhida = atual = -1; return; }
    unificar_ouro(&painel);
    if (aberto) completar(&painel, &antes);
    if (fabsf(antes.lado - painel.lado) > .3f) guardar_tamanho();
    uint32_t s = assinatura(&painel);
    if (!aberto) { // vale quando a leitura se repete
        if (s == anterior) {
            aberto = confirmado = 1; falhas = 0;
            ligar_painel();
            if (linha_escolhida < 0) quer_completa = quer_ja = 1; // a barra dele pode ainda não ter sido vista
        } else quer_ja = 1;
        anterior = s;
    }
    if (aberto) { ligar_painel(); avaliar(); }
}

// ---------- área atual ----------
static void usar_atlas(void);
static int atlas_vale(void);
static void ler_area(void) { ONDE(710);
    static HWND conhecido; static wchar_t arq[MAX_PATH]; static LONGLONG pos = -1; static char instancia[160];
    if (jogo != conhecido) {
        conhecido = NULL; tem_log = 0; pos = -1; // só guardo a janela depois de achar o Client.txt: se falhar, tento de novo
        DWORD pid = 0, n = MAX_PATH;
        GetWindowThreadProcessId(jogo, &pid);
        HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid); // só o caminho do programa
        if (!p) { reg_erro(20, "cannot find the game folder"); return; }
        BOOL ok = QueryFullProcessImageNameW(p, 0, arq, &n);
        CloseHandle(p);
        wchar_t *b = ok ? wcsrchr(arq, L'\\') : NULL;
        if (!b || b - arq > MAX_PATH - 20) return;
        wcscpy(b, L"\\logs\\Client.txt");
        tem_log = GetFileAttributesW(arq) != INVALID_FILE_ATTRIBUTES;
        if (tem_log) conhecido = jogo; else reg_erro(20, "Client.txt not found");
    }
    if (!tem_log) return;
    HANDLE f = CreateFileW(arq, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    LARGE_INTEGER t; GetFileSizeEx(f, &t);
    enum { BLOCO = 1 << 18 };
    if (pos < 0 || pos > t.QuadPart || t.QuadPart - pos > BLOCO) pos = t.QuadPart > BLOCO ? t.QuadPart - BLOCO : 0;
    if (pos < t.QuadPart) {
        char *b = malloc(BLOCO + 1); DWORD n = 0;
        SetFilePointerEx(f, (LARGE_INTEGER){.QuadPart = pos}, NULL, FILE_BEGIN);
        if (b && ReadFile(f, b, (DWORD)(t.QuadPart - pos), &n, NULL) && n) {
            b[n] = 0;
            for (DWORD i = 0; i < n; i++) if (!b[i]) b[i] = ' ';
            char *fim = strrchr(b, '\n'), *ult = NULL; // linha pela metade fica para a próxima
            if (fim) {
                *fim = 0; pos += fim - b + 1;
                for (char *q = b; (q = strstr(q, "Generating level ")); q++) { // só a linha do próprio jogo: num chat o 1º "]" é seguido do nome
                    char *ini_ = q; while (ini_ > b && ini_[-1] != '\n') ini_--;
                    if (q - ini_ >= 2 && q[-1] == ' ' && strchr(ini_, ']') == q - 2) ult = q;
                }
            }
            int nivel; char area[96]; unsigned long long semente;
            if (ult && sscanf(ult, "Generating level %d area \"%95[^\"]\" with seed %llu", &nivel, area, &semente) == 3) {
                char nova[160];
                snprintf(nova, sizeof nova, "%s/%llu", area, semente);
                int refugio = strstr(area, "Hideout") || strstr(area, "_town") || strstr(area, "Kingsmarch");
                int caverna = !strncmp(area, "ExpeditionSubArea", 17); // faz parte da ilha
                na_ilha = !strncmp(area, "Expedition", 10); no_refugio = refugio != 0;
                if (!refugio && !caverna && strcmp(nova, instancia)) { strcpy(instancia, nova); detonado = armado = apagadas = 0; zerar(); n_seguidas = n_mapa = mapa_aberto = 0; esquecer_rota(); memoria_zerar(&postos); usar_atlas(); } // área nova; voltar pelo portal não zera
            }
        }
        free(b);
    }
    CloseHandle(f);
}

// ---------- desenho ----------
static void bloco(HDC dc, RECT r, const wchar_t *texto, COLORREF fundo, COLORREF letra, UINT alinhar) {
    SetBkColor(dc, fundo);
    ExtTextOutW(dc, 0, 0, ETO_OPAQUE, &r, NULL, 0, NULL);
    SetTextColor(dc, letra);
    HFONT menor = NULL; HGDIOBJ f = NULL; LOGFONTW l; SIZE z; // não coube (telas pequenas): letra um pouco menor
    while (*texto && GetTextExtentPoint32W(dc, texto, (int)wcslen(texto), &z) && z.cx > r.right - r.left && GetObjectW(GetCurrentObject(dc, OBJ_FONT), sizeof l, &l) && l.lfHeight < -9) {
        l.lfHeight++; HFONT n = CreateFontIndirectW(&l); if (!n) break; HGDIOBJ a = SelectObject(dc, n);
        if (menor) DeleteObject(menor); else f = a;
        menor = n;
    }
    DrawTextW(dc, texto, -1, &r, alinhar | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    if (menor) { SelectObject(dc, f); DeleteObject(menor); }
}
static COLORREF mistura(COLORREF a, COLORREF b, int p) { // p% de a, o resto de b
    return RGB((GetRValue(a) * p + GetRValue(b) * (100 - p)) / 100, (GetGValue(a) * p + GetGValue(b) * (100 - p)) / 100, (GetBValue(a) * p + GetBValue(b) * (100 - p)) / 100);
}
#include "rumores_tela.h"

static const wchar_t *nome(int r) { static wchar_t n[4][24]; static int i; i = (i + 1) & 3; mbstowcs(n[i], nome_runa[r], 24); return n[i]; }

enum { RUNAS = 1, OPCOES, GUIA }; // config; GUIA = o guia de primeiro uso
enum { LARG = 340, LARG_CONF = 640, TOPO = 32, AVISO = 58, CHIP_A = 22, RUNA_A = 23 };
static int largura(void) { return config == RUNAS ? LARG_CONF : LARG; }
#define VERSAO L"1.2.0" // o número da versão fica só aqui
// Atualização pelo GitHub: procura ao abrir e pelo botão; baixar e trocar o exe, só pelo clique em Atualizar.
#include "atualizar.h"
enum { SEM_ATUALIZACAO, NA_MAIS_NOVA, HA_VERSAO_NOVA, NAO_VERIFICOU };
static int atualizacao = SEM_ATUALIZACAO; static wchar_t versao_nova[24];
enum { M_VERSAO = WM_APP + 3, M_BAIXOU };
static int atu_ocupado, atu_falhou, atu_desistiu; static Release atu_release; static HANDLE unico; // unico = só um programa aberto
static wchar_t atu_exe[MAX_PATH], atu_novo[MAX_PATH], atu_velho[MAX_PATH];
static int aba; // aba aberta nas Opções
enum { ABA_MAPA, ABA_PRECOS, ABA_ROTA, ABA_PROGRAMA };
static int refugio(void) { return no_refugio && !na_ilha && IsWindow(jogo); } // painel curto: preços e próximo mapa
static int n_chips(int *r) {
    uint8_t p[N_RUNAS]; int n = 0;
    if (refugio()) return 0;
    propagando(p, -1);
    for (int c = 0; c < N_CATEGORIAS; c++) for (int i = 0; i < tam[c]; i++) if (p[lista[c][i]]) r[n++] = lista[c][i];
    return n;
}
static RECT caixa(float x, float y, float w, float h) { return (RECT){px(x), px(y), px(x + w), px(y + h)}; }
// O painel tem o seu próprio tamanho (Opções, Programa); etiquetas, avisos e rumores seguem só o do jogo.
static int pp(float v) { return (int)(v * esc_p + .5f); }
static RECT cp(float x, float y, float w, float h) { return (RECT){pp(x), pp(y), pp(x + w), pp(y + h)}; }
static RECT chip[N_RUNAS]; // onde está cada runa do "Já propagam"
static int arrumar_chips(const int *r, int n) { // cada uma com a largura do nome; devolve quantas fileiras
    static int antes[N_RUNAS], n_antes = -1, larg, fileiras; static float escala;
    if (n == n_antes && larg == largura() && escala == esc_p && !memcmp(antes, r, n * sizeof *r)) return fileiras;
    memcpy(antes, r, n * sizeof *r); n_antes = n; larg = largura(); escala = esc_p; fileiras = n > 0;
    HDC dc = CreateCompatibleDC(NULL); HGDIOBJ f = SelectObject(dc, fonte_p); int x = pp(8), y = TOPO + AVISO + 20;
    for (int i = 0; i < n; i++) {
        const wchar_t *t = nome(r[i]); SIZE z; GetTextExtentPoint32W(dc, t, (int)wcslen(t), &z);
        int w = z.cx + pp(17);
        if (x + w > pp(larg - 8)) { x = pp(8); y += CHIP_A + 4; fileiras++; }
        chip[i] = (RECT){x, pp(y), x + w, pp(y + CHIP_A)}; x += w + pp(4);
    }
    SelectObject(dc, f); DeleteDC(dc);
    return fileiras;
}
static int parado(void) { return !config && !na_ilha && (tem_log || !IsWindow(jogo)) && !n_escolhas && !aberto; } // fora da ilha e sem nada lido: só o próximo passo
static int tem_rota(void) { return na_ilha && config != OPCOES && config != GUIA && tamanho != MINIMO; } // a barra de rota está na tela
static int rota_a_trocar(void);
static int aviso_rota(void) { return medir_ate || calculando || quer_rota || *recado || (rota_ligada && (rota_velha || rota_feita.restam > MAX_EXP || rota_a_trocar())); }
static int faixa_versao(void) { return atualizacao == HA_VERSAO_NOVA && refugio() ? 30 : 0; } // aviso de versão nova no Refúgio
static int base_rota(void) { if (tamanho != INTEIRO) return TOPO; if (refugio()) return TOPO + 82 + faixa_versao(); if (parado()) return TOPO + AVISO; int r[N_RUNAS], n = n_chips(r); return TOPO + AVISO + 20 + arrumar_chips(r, n) * (CHIP_A + 4) + 6; }
static int base_config(void) { // onde começam as listas de runas
    if (tamanho == INTEIRO) return base_rota() + (na_ilha ? 76 + 30 * falta_det : 0); // na ilha: a linha do Gerar rota
    return TOPO + (tamanho == ESSENCIAL && na_ilha ? 32 + (aviso_rota() ? 20 : 0) + 30 * falta_det : 0);
}
static RECT botao_rota(int i) { // gerar, apagar
    if (tamanho == ESSENCIAL) return i ? cp(130, TOPO, 66, 26) : cp(8, TOPO, 118, 26); // sobra lugar para o resumo
    return i ? cp(LARG - 106, base_rota(), 98, 26) : cp(8, base_rota(), LARG - 118, 26);
}
static RECT botao_det(void) { return cp(8, tamanho == ESSENCIAL ? TOPO + 30 + (aviso_rota() ? 20 : 0) : base_rota() + 74, LARG - 16, 26); } // só aparece quando a rota falhou por não ver o detonador
enum { COL_L = (LARG_CONF - 16 - 5 * 6) / 6 };
static RECT runa_config(int c, int i) { return cp(8 + c * (COL_L + 6), base_config() + 60 + i * (RUNA_A + 2), COL_L, RUNA_A); }
enum { GUIA_A = TOPO + 228 };
static RECT botao_guia(void) { return cp(10, GUIA_A - 34, LARG - 20, 26); }
static int altura(void) {
    if (!config) return tamanho == INTEIRO ? base_config() - 2 : base_config();
    if (config == OPCOES) return (int[]){254, 240, 290, 272}[aba] + (aba == ABA_PROGRAMA && atualizacao ? 48 : 0);
    if (config == GUIA) return GUIA_A;
    int m = 0;
    for (int c = 0; c < N_CATEGORIAS; c++) if (tam[c] > m) m = tam[c];
    return base_config() + 60 + (m + 1) * (RUNA_A + 2) + 36;
}
static RECT botao(int i) { static const int w[] = {22, 54, 42}, d[] = {28, 146, 191}; return cp(largura() - d[i], 5, w[i], 22); } // X, Opções, Runas
static RECT botao_tamanho(int i) { return cp(largura() - 88 + i * 19, 5, 18, 22); } // inteiro, essencial, mínimo
static RECT botao_zerar(void) { return cp(largura() - 100, TOPO + AVISO - 2, 92, 20); } // ao lado do "Já propagam"
static RECT botao_aba(int i) { return cp(8 + i * 82, TOPO + 2, 78, 26); }
static RECT botao_idioma(int i) { return cp(10 + i * 162, 92, 158, 24); } // português, inglês
static RECT botao_versao(void) { return cp(172, 130, 158, 24); } // procurar ou instalar atualização
static RECT botao_pasta(void) { return cp(10, atualizacao ? 204 : 156, 158, 24); } // abrir a pasta de dados
static RECT botao_relatorio(void) { return cp(172, atualizacao ? 204 : 156, 158, 24); } // copiar o registro de erros
static ULONGLONG copiado_ate;
static RECT botao_restaurar(void) { return cp(LARG_CONF - 188, altura() - 32, 180, 24); } // Runas
static RECT botao_ajuste(int i, int mais) { // tamanho e transparência do painel
    if (aba != ABA_PROGRAMA) return (RECT){0};
    return cp(mais ? 306 : 202, (atualizacao ? 256 : 208) + i * 28, 24, 24);
}
static RECT botao_faixa(void) { return cp(largura() - 108, TOPO + 4, 98, 24); } // Atualizar, na faixa do Refúgio
static RECT botao_preco(void) { return cp(largura() - 108, TOPO + 4 + faixa_versao(), 98, 24); }
static RECT botao_opcao(int i) { // atualizar preços, medir
    return aba == ABA_PRECOS && !i ? cp(212, 166, 118, 24) : aba == ABA_ROTA && i ? cp(232, 240, 98, 24) : (RECT){0};
}
// Opções com todas as escolhas lado a lado, a de agora acesa.
enum { E_ETIQUETAS, E_RUNAS, E_RUMORES, E_MOEDA, E_ROTA, N_ESCOLHER };
static const struct { int aba, y, w, n; const wchar_t *t[2][3]; } escolher[N_ESCOLHER] = {
    [E_ETIQUETAS] = {ABA_MAPA, 70, 78, 2, {{L"Desligado", L"Ligado"}, {L"Off", L"On"}}},
    [E_RUNAS] = {ABA_MAPA, 128, 78, 2, {{L"Abreviação", L"Ícone"}, {L"Short name", L"Icon"}}},
    [E_RUMORES] = {ABA_MAPA, 186, 78, 2, {{L"Desligado", L"Ligado"}, {L"Off", L"On"}}},
    [E_MOEDA] = {ABA_PRECOS, 70, 60, N_MOEDAS, {{[DIVINE] = L"Divine", [EXALTED] = L"Exalted", [CHAOS] = L"Chaos"}, {[DIVINE] = L"Divine", [EXALTED] = L"Exalted", [CHAOS] = L"Chaos"}}},
    [E_ROTA] = {ABA_ROTA, 70, 90, 2, {{L"Optimal", L"Reward rush"}, {L"Optimal", L"Reward rush"}}},
};
static RECT botao_escolher(int e, int k) { return escolher[e].aba == aba ? cp(330 - escolher[e].w * (escolher[e].n - k), escolher[e].y, escolher[e].w, 24) : (RECT){0}; }
static int escolhido(int e) { return e == E_ETIQUETAS ? usar_mapa : e == E_RUNAS ? com_icone : e == E_RUMORES ? usar_rumores : e == E_MOEDA ? (int)moeda : modo_rota - ROTA_OPTIMAL; }

// "Rage + Rebirth": o que a linha passa a propagar. As que já propagam vão depois de " | ", com "já propaga, não acumula".
// Nível 6 (Opulent) sem ouro não passa adiante, mas vale no próprio Vestígio se ainda não propaga (ja_aqui): "Rage, Opulent vale aqui".
static void douradas(const Linha *l, const uint8_t *ja, const uint8_t *ja_aqui, wchar_t *s) { // "Rage + Rebirth | Oath já propaga, não acumula"
    int novas = 0, velhas = 0;
    s[0] = 0;
    for (int passo = 0; passo < 2; passo++) {
        for (int k = 0; passo && k < l->n; k++) { // entre as novas e as velhas
            int r = l->runa[k], ja_dita = 0;
            if (l->ouro[k] || r < 0 || regras.categoria[r] != SEMPRE || ja_aqui[r]) continue;
            for (int j = 0; j < l->n; j++) ja_dita |= l->runa[j] == r && (l->ouro[j] || j < k);
            if (ja_dita) continue;
            if (s[0]) wcscat(s, L", ");
            wcscat(s, nome(r)); wcscat(s, T(L" vale aqui", L" counts here"));
        }
        for (int k = 0; k < l->n; k++) {
            int r = l->runa[k];
            if (!l->ouro[k] || r < 0 || ja[r] != passo) continue;
            int *n = passo ? &velhas : &novas;
            wcscat(s, *n ? L" + " : passo && s[0] ? L" | " : L"");
            wcscat(s, nome(r));
            if (!passo && ja[r]) wcscat(s, T(L" (já propaga)", L" (already propagating)")); // Opulent repetida
            ++*n;
        }
    }
    if (velhas) wcscat(s, !com_rota ? velhas > 1 ? T(L" repetem outro Vestígio", L" repeat another Remnant") : T(L" repete outro Vestígio", L" repeats another Remnant") : velhas > 1 ? T(L" já propagam, não acumulam", L" already propagate, no stacking") : T(L" já propaga, não acumula", L" already propagates, no stacking"));
    if (!s[0]) wcscpy(s, T(L"não propaga", L"does not propagate"));
}
static int remnants_lidos(void);
static COLORREF texto_conselho(wchar_t *a, wchar_t *b) {
    uint8_t p[N_RUNAS]; int busca = -1, l = conselho.linha;
    propagando(p, -1);
    for (int c = 0; c <= BOA && busca < 0; c++) for (int i = 0; i < tam[c] && busca < 0; i++) if (!p[lista[c][i]]) busca = lista[c][i];
    if (!aberto || l < 0) {
        int n = 0;
        for (int i = 0; i < n_escolhas; i++) n += !escolha[i].manual;
        if (!IsWindow(jogo) && !n_escolhas) { wcscpy(a, T(L"Abra o Path of Exile 2", L"Open Path of Exile 2")); wcscpy(b, T(L"O programa acha o jogo sozinho", L"The program finds the game by itself")); return cor[NORMAL]; }
        if (!na_ilha && tem_log && !n_escolhas) { wcscpy(a, T(L"Entre em uma Expedição", L"Enter an Expedition")); wcscpy(b, T(L"Os conselhos aparecem na ilha", L"Advice shows up on the island")); return BRANCO; }
        if (!n_escolhas && !remnants_lidos()) { wcscpy(a, T(L"Passe pelos Vestígios", L"Walk past the Remnants")); wcscpy(b, T(L"Com o mapa aberto, para eles serem lidos", L"With the map open, so they can be read")); return cor[NORMAL]; }
        swprintf(a, 96, n == 1 ? T(L"%d Vestígio escolhido", L"%d Remnant chosen") : T(L"%d Vestígios escolhidos", L"%d Remnants chosen"), n);
        if (busca >= 0) swprintf(b, 400, T(L"Procure: %ls", L"Look for: %ls"), nome(busca)); else wcscpy(b, T(L"Você já tem todas as boas", L"You already have every good one"));
        return BRANCO;
    }
    wchar_t o[400], e[400];
    contexto(p, atual);
    douradas(&painel.l[l], p, p, o);
    wchar_t *corte = wcsstr(o, L" | "); // no menu cabem só as novas; o detalhe vai ao lado da linha
    if (corte) *corte = 0;
    if (conselho.faixa[l] == NADA_NOVO) wcscpy(o, T(L"nada novo", L"nothing new"));
    int ban = conselho.banida[l], j = linha_escolhida;
    wchar_t premio[120] = L"", v_[32]; int k_ = j >= 0 && j < painel.n ? j : l;
    if (conselho.faixa[k_] == RECOMPENSA) {
        const Receita *q = &receita[achar_receita(painel.l[k_].runa, painel.l[k_].n)];
        escrever_valor(v_, 32, vale[k_], vale_est[k_]);
        swprintf(premio, 120, L"%dx %hs, %ls", q->qtd, q->nome, v_);
    }
    if (j >= 0 && j < painel.n) {
        static const uint8_t nenhuma[N_RUNAS];
        douradas(&painel.l[j], nenhuma, p, e); // aqui interessa tudo o que ele propaga
        int trava = atual >= 0 && escolha[atual].trava == TRAVADA, presa = trava && !palpite; wchar_t perde[32];
        if (conselho.v == REROLL) {
            wcscpy(a, T(L"VALE REROLL", L"WORTH A REROLL")); swprintf(b, 400, T(L"%d runas, sem runa boa nova", L"%d runes, no new good rune"), conselho.casas); return LARANJA;
        }
        if (!trava && l != j) { // ainda dá para trocar de graça
            if (vale[l] > 0) escrever_valor(perde, 32, vale[l], vale_est[l]); else wcscpy(perde, L"?");
            swprintf(a, 160, T(L"TROQUE para a linha %d", L"SWAP to line %d"), l + 1); swprintf(b, 400, L"%ls (%ls)", o, perde); return VERDE;
        }
        swprintf(a, 160, T(L"Já escolhido: %ls", L"Already chosen: %ls"), e);
        if (conselho.v == GRANDE || conselho.casas >= regras.grande_de) { swprintf(b, 400, T(L"Grande (%d runas): deixe para o final", L"Big (%d runes): leave it for last"), conselho.casas); return VERDE; }
        if (*premio) { swprintf(b, 400, T(L"%ls. Mantenha", L"%ls. Keep it"), premio); return VERDE; }
        if (conselho.faixa[j] >= SEMPRE_REPETIDA) { wcscpy(b, T(L"Bom. Pode manter", L"Good. You can keep it")); return VERDE; }
        wcscpy(b, presa ? T(L"Travado: já levou Verísio Líquido", L"Locked: Liquid Verisium already used") : T(L"Nada bom de novo, mas pode manter", L"Nothing new worth having, but you can keep it"));
        return cor[NORMAL];
    }

    switch (conselho.v) {
    case PEGAR: swprintf(a, 160, T(L"PEGUE a linha %d", L"TAKE line %d"), l + 1); wcscpy(b, *premio ? premio : o); break;
    case GRANDE: swprintf(a, 160, T(L"GRANDE (%d runas): linha %d", L"BIG (%d runes): line %d"), conselho.casas, l + 1); wcscpy(b, T(L"Deixe para o final, sem reroll", L"Leave it for last, no reroll")); break;
    case REROLL: wcscpy(a, T(L"VALE REROLL", L"WORTH A REROLL")); swprintf(b, 400, T(L"Melhor opção: linha %d, %ls", L"Best option: line %d, %ls"), l + 1, o); return LARANJA;
    default: swprintf(a, 160, T(L"Melhor opção: linha %d", L"Best option: line %d"), l + 1); swprintf(b, 400, T(L"%ls. Nada bom de novo.", L"%ls. Nothing good and new."), o); return cor[NORMAL];
    }
    if (ban >= 0) { swprintf(e, 400, *premio ? T(L"%ls. Cuidado: %ls", L"%ls. Careful: %ls") : T(L"%lsCuidado: %ls também propaga", L"%lsCareful: %ls propagates too"), premio, nome(ban)); wcscpy(b, e); }
    return VERDE;
}

static int solta_c = -1, solta_i; static DWORD confirmar_ate; // arrastar e "Restaurar padrão"
// Em que lista e posição a runa arrastada cairia com o mouse em p. 0 = em nenhuma.
static int onde_solta(POINT p, int *c, int *i) {
    int topo = runa_config(0, 0).top;
    *c = (p.x - pp(8)) / pp(COL_L + 6); *i = p.y < topo ? 0 : (p.y - topo) / pp(RUNA_A + 2);
    return p.x >= 0 && *c >= 0 && *c < N_CATEGORIAS && p.y > pp(base_config());
}
static void chip_na_tela(HDC dc, RECT q, int r) { // no painel: fundo escuro, letra na cor da runa e faixa na cor da sua lista
    RECT f = q; f.right = q.left += pp(3);
    bloco(dc, f, L"", cor[regras.categoria[r]], 0, 0);
    bloco(dc, q, nome(r), APAGADA, mistura(natural(r), RGB(255, 255, 255), 70), DT_CENTER);
}
// Nas listas. Cor = a da runa no jogo; faixa cinza ou vermelha na lateral = nível 2 ou 1.
static void runa_na_tela(HDC dc, RECT q, int r, int acesa) {
    bloco(dc, q, nome(r), acesa ? natural(r) : r == pega ? RGB(80, 80, 92) : APAGADA, acesa ? 0 : natural(r), DT_CENTER);
    int c = regras.categoria[r];
    if (c >= INDESEJADA) { q.right = q.left + pp(5); bloco(dc, q, L"", cor[c], 0, 0); }
}

static const int passo_y[4] = {104, 148, 176, 204}; // filtro (aba Preços); explosivos, alcance, raio (aba Rota)
static RECT botao_passo(int i, int mais) { if (aba != (i ? ABA_ROTA : ABA_PRECOS)) return (RECT){0}; return cp(mais ? 306 : 202, passo_y[i], 24, 24); }
static void mudar_passo(int i, int mais) {
    int *v = i == 1 ? &max_exp : i == 2 ? &alc_pct : &area_pct, d = i == 1 ? 1 : 5, a = i == 1 ? 1 : 50, b = i == 1 ? MAX_EXP : 250;
    *v += mais ? d : -d; *v = *v < a ? a : *v > b ? b : *v;
}
static void mudar_filtro(int mais) { // anda para o próximo valor redondo da moeda
    static const float v[N_MOEDAS][10] = {{.1f, .25f, .5f, .75f, 1, 1.5f, 2, 3, 5, 10}, {10, 25, 50, 100, 150, 200, 300, 500, 1000, 3000}, {1, 5, 10, 15, 20, 30, 50, 75, 100, 200}};
    if (mais) { for (int i = 0; i < 10; i++) if (v[moeda][i] > filtro * 1.001f) { filtro = v[moeda][i]; return; } }
    else for (int i = 9; i >= 0; i--) if (v[moeda][i] < filtro * .999f) { filtro = v[moeda][i]; return; }
}
static void filtro_mudou(void) { aplicar_filtro(); repintar_rota(); if (aberto) avaliar(); mudancas++; mostrar_etiquetas(); InvalidateRect(avisos, NULL, FALSE); salvar(); }
enum { M_ROTA = WM_APP + 2 };
static void pesos(Pedido *p) { p->chaos_div = regras.chaos_div; for (int r = 0; r < N_RUNAS; r++) { p->peso[r] = peso_runa(&regras, r); p->chaos[r] = CHAOS_NIVEL[regras.categoria[r]]; } }
static DWORD WINAPI tarefa_rota(void *u) { ONDE(510); // `contorno` pode ganhar votos enquanto isto lê: um ponto a mais ou a menos não muda o chão
    Resultado *q = u; Chao c; float sem[MAX_REM + 1][2] = {{q->det[0], q->det[1]}};
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST);
    for (int i = 0; i < q->p.nr; i++) { sem[i + 1][0] = q->p.r[i].x; sem[i + 1][1] = q->p.r[i].y; }
    if (chao_montar(&contorno, sem, q->p.nr + 1, &c)) { int r = calcular_rota(&q->p, &c, &q->r); q->ok = r > 0; q->sem_memoria = r < 0; chao_soltar(&c); }
    PostMessageW(tela, M_ROTA, 0, (LPARAM)q);
    return 0;
}
static int remnants_lidos(void) { int n = 0; for (int j = 0; j < n_mapa; j++) n += mapa[j].info.n || mapa[j].op.n; return n; }
static int faltam_ler(void) { return n_mapa - remnants_lidos(); } // ícones de que não sei nem a escolha nem as opções
static int coberto(float x, float y) { // um explosivo já posto pega o que está em (x, y)?
    for (int j = 0; j < postos.n; j++) if (dist_chao(postos.e[j].x, postos.e[j].y, x, y) <= RAIO_BASE * area_pct / 100) return 1;
    return 0;
}
// De onde a rota parte e com quantos explosivos: o número em cima do botão do jogo. Com algum já posto, continua do último; sem saber qual foi, não calcula.
enum { EXP_LER = 1, EXP_VER, EXP_MEIO, EXP_ORDEM };
static int partida(const Imagem *im, Resultado *q) { // 0 = ainda não dá, e falta_exp diz por quê
    Pedido *p = &q->p; int seta = 0, restam = ler_contagem(im, (float)foto_h, &seta), k = postos_ja(&postos), u;
    falta_exp = 0; q->restam = restam; q->seta = seta;
    if (restam < 0 && k < 1 && postos.restam < 0) { // nunca li o botão: vale o número das Opções, se não há nenhum posto
        if (ha_exp < 0) { float e[1][2]; ha_exp = achar_explosivos(im, (float)foto_h, e, 1); }
        if (!ha_exp) return 1;
    }
    if (restam < 0 || postos.restam != restam || postos.duvida >= 0) { falta_exp = EXP_LER; return 0; }
    if (!seta) { p->max_exp = max_exp = restam > MAX_EXP ? MAX_EXP : restam; return 1; }
    if (k < 1) { falta_exp = EXP_MEIO; return 0; }
    u = ultimo_posto(&postos, p->det_x, p->det_y, CORDA_BASE * alc_pct / 100);
    if (u < 0) { falta_exp = u == -2 ? EXP_ORDEM : EXP_VER; return 0; }
    p->det_x = postos.e[u].x; p->det_y = postos.e[u].y; p->max_exp = restam > MAX_EXP ? MAX_EXP : restam; q->postos = k;
    for (int i = 0; i < p->nr; i++) if (coberto(p->r[i].x, p->r[i].y)) p->ja |= 1 << i;
    return 1;
}
static uint64_t runas_douradas(const NoMapa *m) { // sem escolha ainda: as douradas de qualquer linha dele
    uint64_t d = 0;
    for (int k = 0; k < m->info.n; k++) if (m->info.ouro[k] && m->info.runa[k] >= 0) d |= 1ull << m->info.runa[k];
    for (int q = 0; !m->info.n && q < m->op.n; q++) for (int k = 0; k < m->op.l[q].n; k++) if (m->op.l[q].ouro[k] && m->op.l[q].runa[k] >= 0) d |= 1ull << m->op.l[q].runa[k];
    return d;
}
// Com mais que MAX_REM: 2 = já pego que leva runa dourada aos outros (o mínimo deles), 1 = a pegar, 0 = já pego que só entra se sobrar vaga.
static void vagas_rota(int *classe, float s) {
    uint64_t falta = 0;
    for (int j = 0; j < n_mapa; j++) {
        classe[j] = n_mapa <= MAX_REM || !coberto(mapa[j].x / s, mapa[j].y / s);
        if (!classe[j]) falta |= runas_douradas(&mapa[j]);
    }
    for (int com = 1; com >= 0; com--) for (;;) { // primeiro os de linha já escolhida
        int m = -1, mais = 0;
        for (int j = 0; j < n_mapa; j++) if (!classe[j] && !!mapa[j].info.n == com) { int c = __builtin_popcountll(runas_douradas(&mapa[j]) & falta); if (c > mais) { mais = c; m = j; } }
        if (m < 0) break;
        classe[m] = 2; falta &= ~runas_douradas(&mapa[m]);
    }
}
static void falta_rota(wchar_t *q);
static void pedir_rota(const Imagem *im) { ONDE(520); // só depois do botão; espera até ter visto o que falta
    if (!quer_rota || !det_ok || contorno.quadros < 2 || fotos_pedido < 2 || !remnants_lidos() || calculando) return;
    Resultado *q = calloc(1, sizeof *q); Pedido *p = q ? &q->p : NULL; float s = foto_h / 1080.f;
    if (!q) return;
    int usado[MAX_MAPA] = {0}, classe[MAX_MAPA];
    vagas_rota(classe, s);
    for (p->nr = 0; p->nr < MAX_REM;) { // se houver mais que o limite, ficam os ainda por pegar, de recompensa mais cara e depois os maiores
        int m = -1, e, mc = -1; float mv = -1;
        for (int j = 0; j < n_mapa; j++) if (!usado[j]) {
            const Barra *b = &mapa[j].info; const Painel *t = &mapa[j].op; float v = b->n ? valor_receita(achar_receita(b->runa, b->n), &e) : 0, k = (v > 0 ? v * 100 : 0) + b->n;
            for (int q = 0; !b->n && q < t->n; q++) if (legivel(&t->l[q])) { v = valor_receita(achar_receita(t->l[q].runa, t->l[q].n), &e); k = fmaxf(k, (v > 0 ? v * 100 : 0) + t->l[q].n); } // sem escolha: pela melhor linha
            if (k > 0 && (classe[j] > mc || (classe[j] == mc && k > mv))) { mc = classe[j]; mv = k; m = j; }
        }
        if (m < 0) break;
        usado[m] = 1; q->idx[p->nr] = m;
        { // as linhas entre as quais ainda dá para escolher: só com o ícone do Liquid, e se você já abriu o painel. Sem escolha, todas
            const Barra *b = &mapa[m].info; int i = p->nr, e = achar(b->n, b->runa), est; const Painel *t = !b->n ? &mapa[m].op : e >= 0 && (escolha[e].trava == LIVRE || (!usa_liquid && escolha[e].trava != TRAVADA)) ? &escolha[e].lista : NULL;
            p->era[i] = -1;
            for (int k = 0; t && k < t->n; k++) {
                if (!legivel(&t->l[k])) continue;
                Opcao *o = &p->op[i][p->nop[i]]; o->linha = k + 1; o->n = t->l[k].n; memcpy(o->runa, t->l[k].runa, sizeof o->runa); memcpy(o->ouro, t->l[k].ouro, sizeof o->ouro);
                o->valor = fmaxf(0, valor_receita(achar_receita(o->runa, o->n), &est));
                if (o->n == b->n && !memcmp(o->runa, b->runa, b->n * sizeof(int))) p->era[i] = p->nop[i];
                p->nop[i]++;
            }
            if (b->n && p->era[i] < 0) { // a gravada não está na lista: não mexe neste
                Opcao *o = &p->op[i][0]; p->nop[i] = o->linha = 1; p->era[i] = 0; o->n = b->n; memcpy(o->runa, b->runa, sizeof o->runa); memcpy(o->ouro, b->ouro, sizeof o->ouro);
                o->valor = fmaxf(0, valor_receita(achar_receita(b->runa, b->n), &est));
            }
        }
        p->r[p->nr].x = mapa[m].x / s; p->r[p->nr].y = mapa[m].y / s;
        usar(p, p->nr, p->era[p->nr] < 0 ? 0 : p->era[p->nr]); p->nr++; // sem escolha: a conta decide
    }
    q->det[0] = p->det_x = det_u[0]; q->det[1] = p->det_y = det_u[1]; p->max_exp = max_exp; p->rush = modo_rota == ROTA_RUSH; p->filtro = regras.div_min;
    p->alcance = CORDA_BASE * .985f * alc_pct / 100; p->raio = RAIO_BASE * .95f * area_pct / 100; // folga para colocar à mão
    q->s = s; pesos(p);
    if (!partida(im, q)) {
        free(q);
        if (falta_exp == EXP_MEIO || falta_exp == EXP_ORDEM) { quer_rota = 0; falta_rota(recado); mostrar_etiquetas(); } // esperar não resolve
        return;
    }
    calculando = 1; conta_rota = q->restam; exp_mudou = 0;
    q->budget = p->max_exp;
    HANDLE t = CreateThread(NULL, 0, tarefa_rota, q, 0, NULL);
    if (t) CloseHandle(t); else { calculando = 0; free(q); }
}
// Valor curto para o mapa: "1,2 div", "37 ch"; dourado a partir do filtro, apagado abaixo de um décimo dele. "?" = recompensa aleatória ou sem preço.
static float valor_remnant(const Barra *b, int *est) { return valor_receita(achar_receita(b->runa, b->n), est); }
static void valor_curto(Pedaco *p, const Barra *b) {
    static const wchar_t *un[N_MOEDAS] = {[DIVINE] = L" div", [EXALTED] = L" ex", [CHAOS] = L" ch"};
    int est; float v = valor_remnant(b, &est), u = v * taxa(DIVINE) / taxa(moeda);
    p->c = v > 0 && regras.div_min > 0 && v >= regras.div_min ? cor[SEMPRE] : v > 0 ? v < regras.div_min * .1f ? RGB(185, 185, 192) : BRANCO : FRACO;
    if (v <= 0) { wcscpy(p->t, b->liq ? L"? reroll" : L"?"); if (b->liq) p->c = LARANJA; return; }
    if (u < .01f) swprintf(p->t, 12, L"<0.01%ls", un[moeda]);
    else swprintf(p->t, 12, u >= 9.95f ? L"%ls%.0f%ls" : u >= .995f ? L"%ls%.1f%ls" : L"%ls%.2f%ls", est ? L"~" : L"", u, un[moeda]); // sempre a moeda escolhida, com as mesmas casas do painel
    for (wchar_t *q = p->t; *q && !ingles; q++) if (*q == L'.') *q = L',';
    if (b->liq) { wcscat(p->t, L" reroll"); p->c = LARANJA; }
}
static int gravada(const Barra *b, const Opcao *o) { return b->n == o->n && !memcmp(b->runa, o->runa, b->n * sizeof(int)); }
static int na_rota(int e) {
    if (!rota_ligada || !rota_feita.ok) return -1;
    int r = -1; float menor = 1e9f; RECT c = {0};
    if (aberto && mapa_aberto) GetClientRect(jogo, &c);
    for (int i = 0; i < rota_feita.p.nr; i++) { // dois com a mesma escolha: o painel aberto é do que está ao seu lado
        const NoMapa *m = &mapa[rota_feita.idx[i]];
        if (!m->info.n || !mesma(&escolha[e], m->info.n, m->info.runa)) continue;
        float d = hypotf(m->x + des_x - c.right / 2.f - arr_x, m->y + des_y - c.bottom * .4815f - arr_y);
        if (r < 0 || (aberto && mapa_aberto && d < menor)) { menor = d; r = i; }
    }
    return r;
}
// Em que linha da lista vista no painel está a que a rota pede. 0 = a lista mudou e ela não está mais lá.
static int linha_pedida(int i) {
    const Pedido *p = &rota_feita.p; const Opcao *o = &p->op[i][p->usa[i]]; const NoMapa *m = &mapa[rota_feita.idx[i]];
    int e = m->info.n ? achar(m->info.n, m->info.runa) : -1;
    const Painel *t = !m->info.n ? &m->op : e >= 0 ? &escolha[e].lista : NULL;
    if (!t || !t->n) return mudou_no_jogo(i) ? 0 : o->linha; // sem as opções de agora, o número antigo não vale
    int k = na_lista(t, o->n, o->runa);
    return k < t->n ? k + 1 : 0;
}
static int fora_da_rota(int i) { return !rota_feita.r.ordem[i] && !(rota_feita.p.ja >> i & 1); }
static int rota_antes(int i, uint8_t *p) { // só o que estoura antes dele
    const Resultado *f = &rota_feita; int o = f->p.ja >> i & 1 ? 0 : f->r.ordem[i] ? f->r.ordem[i] : 99, n = 0;
    memset(p, 0, N_RUNAS);
    for (int j = 0; j < f->p.nr; j++) if (j != i && ((f->p.ja >> j & 1) || (f->r.ordem[j] && f->r.ordem[j] < o))) { n++; for (int k = 0; k < f->p.r[j].n; k++) if (f->p.r[j].ouro[k] && f->p.r[j].runa[k] >= 0) p[f->p.r[j].runa[k]] = 1; }
    return n;
}
static int travado(int i) { const Barra *b = &mapa[rota_feita.idx[i]].info; int e = achar(b->n, b->runa); return e >= 0 && escolha[e].trava == TRAVADA; }
// Dois com a mesma runa: fica o travado, senão o maior, senão o que estoura antes, que é o que mais pesa na rota. Os do fim não
// contam: a runa deles não chega a ninguém. Marca em p o que os que ficam na frente do i já passam.
static void passam_os_outros(int i, uint8_t *p) {
    const Pedido *q = &rota_feita.p; const int *o = rota_feita.r.ordem; int n = rota_feita.r.nrem, t = travado(i);
    memset(p, 0, N_RUNAS);
    for (int j = 0; j < q->nr; j++) {
        if (j == i || (!o[j] && !(q->ja >> j & 1)) || o[j] > n - (n + 2) / 3) continue;
        int tj = travado(j), a = q->r[j].n, b = q->r[i].n;
        if (tj != t ? tj : a != b ? a > b : o[j] < o[i]) for (int k = 0; k < a; k++) if (q->r[j].ouro[k] && q->r[j].runa[k] >= 0) p[q->r[j].runa[k]] = 1;
    }
}
static int linha_da_rota(const Painel *q, int i) {
    const Pedido *p = &rota_feita.p; const Opcao *o = &p->op[i][p->usa[i]];
    for (int k = 0; (p->nop[i] > 1 || p->era[i] < 0) && k < q->n; k++) if (q->l[k].n == o->n && !memcmp(q->l[k].runa, o->runa, o->n * sizeof(int))) return k;
    return -1;
}
static int mudou_no_jogo(int i) { const Pedido *p = &rota_feita.p; const Barra *b = &mapa[rota_feita.idx[i]].info; return b->n && (p->era[i] < 0 || !gravada(b, &p->op[i][p->era[i]])); } // a escolha já não é a de quando a rota foi feita
static int falta_trocar(int i) { // altar travado não recebe pedido. Se a escolha mudou (um reroll trava), só pede de novo vendo o ícone do Liquid
    const Pedido *p = &rota_feita.p; const Barra *b = &mapa[rota_feita.idx[i]].info;
    if (p->usa[i] == p->era[i] || fora_da_rota(i) || gravada(b, &p->op[i][p->usa[i]])) return 0;
    int e = b->n ? achar(b->n, b->runa) : -1, trava = e >= 0 ? escolha[e].trava : SEI_LA;
    return !b->n || (trava != TRAVADA && (!usa_liquid || trava == LIVRE || !mudou_no_jogo(i)));
}
static void falta_rota(wchar_t *q) { // o que ainda não deu para ver
    static const wchar_t *exp[2][5] = {{L"", L"Não li quantos explosivos restam", L"Mostre no mapa todos os explosivos já postos", L"Não vi os explosivos do começo: desfaça todos", L"Não sei qual explosivo foi o último: desfaça"},
        {L"", L"Can't read how many explosives are left", L"Show every placed explosive on the map", L"Missed the first explosives: undo them all", L"Can't tell the last explosive: undo some"}};
    if (falta_exp && remnants_lidos() && mapa_aberto) { wcscpy(q, exp[!!ingles][falta_exp]); return; }
    wcscpy(q, !remnants_lidos() ? T(L"Passe pelos Vestígios com o mapa aberto", L"Walk past the Remnants with the map open") : !mapa_aberto || contorno.quadros < 2 ? T(L"Abra o mapa", L"Open the map") : quer_aqui ? T(L"Procurando você no mapa: fique parado", L"Looking for you on the map: stand still") :
        quer_rota ? T(L"Procurando o detonador no mapa", L"Looking for the Detonator on the map") : T(L"Não vi o detonador: encoste nele e clique", L"Detonator not seen: stand at it and click"));
}
static void repintar_rota(void) { // o desenho é uma foto: refaz quando mudam a moeda, o filtro ou as etiquetas
    float ic[MAX_MAPA][2]; static Rotulo rot[MAX_MAPA]; const Resultado *q = &rota_feita;
    if (!rota_ligada || !q->ok) return;
    if (!tinta && !(tinta = calloc(TAM_BITS, 1))) { rota_ligada = 0; wcscpy(recado, T(L"Faltou memória no PC para calcular", L"The PC ran out of memory for this")); return; }
    memset(rot, 0, sizeof rot); memset(pintada, 0, sizeof pintada); memset(pedida, 0, sizeof pedida); memset(pedindo, 0, sizeof pedindo);
    for (int j = 0; j < n_mapa; j++) {
        const Barra *b = &mapa[j].info; ic[j][0] = mapa[j].x / q->s; ic[j][1] = mapa[j].y / q->s;
        if (b->n) { valor_curto(&rot[j].valor, b); rot[j].valor.cheio = rot[j].valor.c == cor[SEMPRE]; pintada[j] = *b; rot[j].aro = aro_pintado[j] = aro_reroll(b); }
        for (int i = 0; i < q->p.nr; i++) if (q->idx[i] == j && falta_trocar(i) && linha_pedida(i)) {
            swprintf(rot[j].valor.t, 24, b->n ? T(L"troque: linha %d", L"swap: line %d") : T(L"escolha: linha %d", L"pick: line %d"), linha_pedida(i)); rot[j].valor.c = VERDE; rot[j].valor.cheio = 0; pedida[j] = !b->n; pedindo[j] = linha_pedida(i);
        }
        if (usar_mapa && b->n) { // as abreviações saem de graça aqui, mas só se você quer vê-las
            swprintf(rot[j].r[0].t, 12, L"%d", b->n); rot[j].r[0].cheio = b->n >= regras.grande_de; rot[j].r[0].c = rot[j].r[0].cheio ? VERDE_FUNDO : BRANCO; rot[j].nr = 1;
            for (int k = 0; k < b->n; k++) if (b->ouro[k]) { Pedaco *p = &rot[j].r[rot[j].nr++]; swprintf(p->t, 12, L"%.3ls", nome(b->runa[k])); p->c = natural(b->runa[k]); }
        }
    }
    pintar_rota(janela_rota, q, ic, rot, n_mapa, &rota_x, &rota_y, tinta);
}
// Você pôs ou desfez explosivo durante a conta? A última foto pode ser de antes: olha o botão mais uma vez.
static int explosivos_mudaram(const Resultado *q) {
    RECT c; int l, seta = 0, restam = -1;
    if (IsWindow(jogo) && GetForegroundWindow() == jogo && GetClientRect(jogo, &c) && (l = fotografar(c.right)) != 0) { Imagem im = {foto_px, l, foto_h, foto_passo}; restam = ler_contagem(&im, (float)foto_h, &seta); }
    return exp_mudou || (restam >= 0 && (restam != q->restam || !seta != !q->seta));
}
static void receber_rota(Resultado *q) { ONDE(530);
    calculando = 0;
    if (quer_rota && explosivos_mudaram(q)) { quer_rota = 0; wcscpy(recado, T(L"Os explosivos mudaram: gere de novo", L"Explosives changed: generate again")); mostrar_etiquetas(); InvalidateRect(tela, NULL, FALSE); }
    else if (det_ok && q->det[0] == det_u[0] && q->det[1] == det_u[1] && quer_rota) { // senão a ilha mudou no meio da conta
        rota_feita = *q; quer_rota = rota_velha = 0; rota_ligada = q->ok; recado[0] = 0;
        if (!q->ok) wcscpy(recado, q->sem_memoria ? T(L"Faltou memória no PC para calcular", L"The PC ran out of memory for this") : q->p.ja == (1 << q->p.nr) - 1 ? T(L"Os explosivos já postos pegam todos os lidos", L"The explosives placed already hit every one read") : T(L"Não achei rota com esses explosivos", L"No route found with these explosives"));
        else if (det_ok == 2 && det_meio) wcscpy(recado, T(L"X coberto: usei o meio. Confira a rota", L"X hidden: used the center, check route"));
        repintar_rota(); mostrar_etiquetas(); InvalidateRect(tela, NULL, FALSE);
        mudancas++; if (aberto) { avaliar(); InvalidateRect(avisos, NULL, FALSE); } // o painel passa a seguir a ordem da rota
    }
    free(q);
}
static void apagar_rota(void) {
    quer_rota = rota_ligada = 0; rota_feita.ok = 0; recado[0] = 0;
    free(tinta); tinta = NULL;
    mostrar_etiquetas(); mudancas++; if (aberto) avaliar();
}
static int rota_a_trocar(void) { // linhas que a rota pede para mudar e você ainda não mudou
    int n = 0; for (int i = 0; i < rota_feita.p.nr; i++) n += falta_trocar(i) != 0;
    return n;
}
static void texto_rota(wchar_t *q) { // a linha embaixo do botão
    int lidos = remnants_lidos(), faltam = faltam_ler(); const Rota *r = &rota_feita.r;
    if (medir_ate) wcscpy(q, T(L"Medindo: veja em Opções, Rota", L"Measuring: see Options, Route"));
    else if (calculando) wcscpy(q, T(L"Calculando...", L"Calculating..."));
    else if (quer_rota) falta_rota(q);
    else if (*recado) wcscpy(q, recado);
    else if (!rota_ligada && (corda_lida || area_lida || alc_pct != 100 || area_pct != 100)) swprintf(q, 96, T(L"%d lidos, alcance %d%%, raio %d%%", L"%d read, range %d%%, radius %d%%"), lidos, alc_pct, area_pct);
    else if (!rota_ligada && lidos && faltam) swprintf(q, 96, T(L"%ls: %d de %d Vestígios lidos no mapa", L"%ls: %d of %d Remnants read on the map"), modo_rota == ROTA_RUSH ? L"Reward rush" : L"Optimal", lidos, n_mapa);
    else if (!rota_ligada) swprintf(q, 96, lidos == 1 ? T(L"%ls: %d Vestígio lido no mapa", L"%ls: %d Remnant read on the map") : T(L"%ls: %d Vestígios lidos no mapa", L"%ls: %d Remnants read on the map"), modo_rota == ROTA_RUSH ? L"Reward rush" : L"Optimal", lidos);
    else if (rota_velha) wcscpy(q, T(L"Rota antiga: gere de novo", L"Old route: generate again"));
    else {
        int n = 0, tr = 0, es = 0; wchar_t t[48] = L""; for (int i = 0; i < rota_feita.p.nr; i++) { n += r->ordem[i] > 0; if (falta_trocar(i)) { if (mapa[rota_feita.idx[i]].info.n) tr++; else es++; } }
        if (es) swprintf(t, 24, es > 1 ? T(L", %d escolhas", L", %d picks") : T(L", %d escolha", L", %d pick"), es);
        if (tr) swprintf(t + wcslen(t), 24, tr > 1 ? T(L", %d trocas", L", %d swaps") : T(L", %d troca", L", %d swap"), tr);
        const wchar_t *ex = *t ? L"expl." : T(L"explosivos", L"explosives"); // com linhas a mudar, o nome inteiro não cabe na caixa
        if (rota_feita.restam > MAX_EXP) swprintf(q, 96, T(L"Planejei só %d de %d %ls%ls", L"Planned only %d of %d %ls%ls"), MAX_EXP, rota_feita.restam, ex, t);
        else if (rota_feita.postos) swprintf(q, 96, T(L"%ls+%d Vestígios, %d/%d %ls%ls", L"%ls+%d Remnants, %d/%d %ls%ls"), es && tr ? L"" : T(L"Continua: ", L"Continues: "), n, r->ne, rota_feita.budget, ex, t);
        else swprintf(q, 96, T(L"%d/%d Vestígios, %d/%d %ls%ls", L"%d/%d Remnants, %d/%d %ls%ls"), n, lidos, r->ne, rota_feita.budget, ex, t);
    }
}
static int soma_valor(wchar_t *v, int *sem_preco) { // quanto vale a rota (ou o que foi lido), com o que já foi pego; devolve quantos entraram
    float t = 0; int sem = 0, est = 0, n = 0; const Resultado *f = &rota_feita;
    if (rota_ligada) for (int i = 0; i < f->p.nr; i++) { if (!f->r.ordem[i] && !(f->p.ja >> i & 1)) continue; n++; t += f->p.r[i].valor; sem += f->p.r[i].valor <= 0; }
    else for (int j = 0; j < n_mapa; j++) if (mapa[j].info.n) { float x = valor_remnant(&mapa[j].info, &est); n++; if (x > 0) t += x; else sem++; }
    if (!n) return 0;
    est = precos.divine <= 0;
    if (t > 0) escrever_valor(v, 32, t, est); else wcscpy(v, L"?");
    *sem_preco = sem;
    return n;
}
static void texto_valor(wchar_t *q) {
    wchar_t v[32]; int sem;
    if (!soma_valor(v, &sem)) { q[0] = 0; return; }
    int c = swprintf(q, 96, rota_ligada ? T(L"Valor da rota: %ls", L"Route value: %ls") : T(L"Valor dos lidos: %ls", L"Value read: %ls"), v);
    if (sem && c > 0) swprintf(q + c, 96 - c, T(L"  + %d sem preço (?)", L"  + %d with no price (?)"), sem);
}
static void texto_resumo(wchar_t *q) { // tamanhos Essencial e Mínimo: "8/8 · valor"
    int lidos = remnants_lidos(), n = lidos, de = n_mapa > lidos ? n_mapa : lidos, sem = 0; wchar_t v[32] = L"";
    q[0] = 0;
    if (rota_ligada) { n = 0; for (int i = 0; i < rota_feita.p.nr; i++) n += rota_feita.r.ordem[i] > 0; de = lidos; }
    else if (!lidos) return;
    int c = rota_ligada && rota_feita.postos ? swprintf(q, 64, L"+%d", n) : swprintf(q, 64, L"%d/%d", n, de);
    if (c > 0 && soma_valor(v, &sem)) swprintf(q + c, 64 - c, sem ? L" \x00B7 %ls +?" : L" \x00B7 %ls", v);
}
// Mede a explosão e a corda pelo círculo verde que o jogo desenha com o explosivo na mão. Só roda depois do botão, por 20 s.
static float med_raio, med_corda; static wchar_t med_texto[96];
static int medir_foto(const Imagem *im, float *raio, float *corda) { // raio e corda em u; corda 0 = não dá para saber. Devolve quantos doze avos do círculo viu
    int fora[MAX_MAPA + 3][4], n = minhas_janelas(fora, im->w), arcos; float x, y, s = foto_h / 1080.f; *corda = 0;
    if ((arcos = medir_circulo(im, (float)foto_h, fora, n, &x, &y, raio)) < 6 || !mapa_aberto || det_ok != 1) return arcos; // marcado à mão não é exato para medir
    int azul = 0, nz = 0; // a seta de desfazer, ao lado da contagem, acende quando já há explosivo posto: a corda sairia dele
    for (int j = (int)(925 * s); j < 950 * s; j++) for (int i = (int)(im->w - 606 * s); i < im->w - 578 * s; i++) { const uint8_t *q = im->px + (size_t)j * im->passo + i * 4; azul += q[0] - q[2]; nz++; }
    if (azul > 20 * nz) { *corda = -1; return arcos; }
    POINT p; GetCursorPos(&p); ScreenToClient(jogo, &p);
    float X, Y; tela_chao((float)p.x, (float)p.y, (float)im->w, (float)foto_h, &X, &Y);
    if (hypotf(X - x, Y - y) < 6) { *corda = -2; return arcos; } // o círculo ainda segue o cursor
    *corda = hypotf(x - (det_u[0] * s + enc_x - im->w / 2.f) / s, y - ((det_u[1] * s + enc_y) / s - 520) / K_CHAO); // jogador = meio do mapa
    return arcos;
}
static void medir(void) { ONDE(360);
    RECT c; GetClientRect(jogo, &c); int w = fotografar(c.right);
    if (!w) return;
    Imagem im = {foto_px, w, foto_h, foto_passo}; float r, a;
    ler_mapa(&im);
    if (medir_foto(&im, &r, &a) < 6) return;
    if (fabsf(r - med_raio) > .01f * r) { med_raio = r; return; } // vale quando se repete
    area_pct = (int)(r / RAIO_BASE * 100 + .5f); rota_velha = 1;
    area_pct = area_pct < 50 ? 50 : area_pct > 250 ? 250 : area_pct;
    if (a <= 0) { wcscpy(med_texto, a < -1 ? T(L"Raio medido. Aponte mais longe do detonador", L"Radius measured. Aim farther from the Detonator") : a < 0 ? T(L"Raio medido. Para o alcance, tire os explosivos", L"Radius measured. For range, remove the explosives") : T(L"Raio medido. Abra o mapa com o detonador à vista", L"Radius measured. Open the map with the Detonator in view")); return; }
    if (fabsf(a - med_corda) > 1) { med_corda = a; return; }
    alc_pct = (int)(a / CORDA_DET * 100 + .5f);
    alc_pct = alc_pct < 50 ? 50 : alc_pct > 250 ? 250 : alc_pct;
    swprintf(med_texto, 96, T(L"Medido: alcance %d%%, raio %d%%", L"Measured: range %d%%, radius %d%%"), alc_pct, area_pct);
    medir_ate = 0; salvar();
}
// Cada mapa pode ter mais corda ou mais área. Se o explosivo está na mão numa foto que já ia ser tirada, mede sozinho.
// Só aceita o que se repete; a corda só sobe, porque uma parede encurta o que se vê. Diferença de 1% é erro de medida.
// Devolve 1 se viu o círculo e ainda falta confirmar.
static int por_cento(float u, float base) { int c = (int)(u / base * 100 + .5f); return c >= 50 && c <= 250 ? c : 0; }
static int no_meio(const Imagem *im) { // o X laranja sou eu; fora do meio da tela, o mapa foi arrastado e a conta sairia errada
    float s = foto_h / 1080.f; int n = 0;
    for (int j = -4; j <= 4; j++) for (int i = -5; i <= 5; i++) { const uint8_t *q = im->px + (size_t)(int)((519.5f + j) * s) * im->passo + (int)(im->w / 2 + i * s) * 4; n += q[2] > 150 && q[2] - q[0] > 90 && q[2] - q[1] > 30; }
    return n > 8;
}
// Ordem de confiança: a lista de dentro do mapa (2), a janela do atlas ao abrir (1), o círculo (0). Grand Expedition não aceita
// tablet, então o que o atlas mostra é tudo o que há: com ele lido, mesmo sem afixo nenhum, o círculo não mexe em nada.
static int atlas_corda, atlas_area; static DWORD atlas_quando;
static void afixo_mudou(void) { if (rota_ligada) { rota_velha = 1; swprintf(recado, 96, T(L"Alcance %d%%, raio %d%%: gere de novo", L"Range %d%%, radius %d%%: generate again"), alc_pct, area_pct); } }
static void ler_lista(const Imagem *im) {
    int c, r;
    if (corda_lida == 2 && area_lida == 2) return;
    ler_afixos(im, (float)foto_h, &c, &r);
    if (c && corda_lida < 2) { corda_lida = 2; if (alc_pct != 100 + c) { alc_pct = 100 + c; afixo_mudou(); } }
    if (r && area_lida < 2) { area_lida = 2; if (area_pct != 100 + r) { area_pct = 100 + r; afixo_mudou(); } }
}
static int tem_circulo(const Imagem *im) { // olha um pixel a cada 16: o círculo inteiro tem milhares de pixels verdes
    int n = 0, fora[MAX_MAPA + 3][4], nf = minhas_janelas(fora, im->w); // o meu botão também é verde
    for (int y = 0; y < im->h; y += 4) for (int x = 0; x < im->w; x += 4) { const uint8_t *q = im->px + (size_t)y * im->passo + x * 4; int v = q[1] >= 171 && q[1] - q[0] >= 71 && q[1] - q[2] >= 71; for (int i = 0; i < nf && v; i++) v = !(x >= fora[i][0] && x < fora[i][2] && y >= fora[i][1] && y < fora[i][3]); n += v; }
    return n > 60;
}
static void olhar_atlas(void) { ONDE(350); // no refúgio: guarda os afixos do último mapa cuja janela de abrir apareceu
    RECT c; GetClientRect(jogo, &c); int x, w, a, r;
    if (!foto_h || foto_h != c.bottom) return; // olhar() acabou de fotografar; se não deu, fica para a próxima
    w = foto_h / 9; x = c.right / 2 - w / 2;
    if (!fotografar_parte(x, 0, w, foto_h / 20)) return;
    Imagem im = {foto_px, c.right, foto_h, foto_passo};
    if (!atlas_aberto(&im, (float)foto_h) || !fotografar(c.right)) return; // primeiro só o título
    im.px = foto_px; im.passo = foto_passo;
    if (!ler_atlas(&im, (float)foto_h, &a, &r)) return;
    atlas_corda = a; atlas_area = r; atlas_quando = GetTickCount() | 1;
}
static void usar_atlas(void) { // ilha nova
    int vale = na_ilha && atlas_vale();
    corda_lida = area_lida = vale; atlas_quando = 0;
    alc_pct = 100 + (vale ? atlas_corda : 0); area_pct = 100 + (vale ? atlas_area : 0);
}
static int medir_sozinho(const Imagem *im) { ONDE(360);
    static float r0, a0; float r, a;
    if (medir_ate || !mapa_aberto || !tem_circulo(im) || medir_foto(im, &r, &a) < 8) { r0 = a0 = 0; return 0; }
    int ar = fabsf(r - r0) < .01f * r && !area_lida ? por_cento(r, RAIO_BASE) : 0, co = a > 0 && fabsf(a - a0) < 1 && !corda_lida && no_meio(im) ? por_cento(a, CORDA_DET) : 0, falta = r0 <= 0 || (a > 0 && a0 <= 0), mudou = 0;
    r0 = r; a0 = a;
    if (ar && abs(ar - area_pct) > 1) { area_pct = ar; mudou = 1; }
    if (co > alc_pct + 1) { alc_pct = co; mudou = 1; }
    if (mudou) afixo_mudou();
    return falta;
}
// Nem o botão nem a busca automática funcionam com o jogador num mapa: só no refúgio, na cidade ou com o jogo fechado.
static int pode_atualizar(void) { return !baixando && (no_refugio || !IsWindow(jogo)) && time(NULL) - precos.quando >= ESPERA; }
// Como os preços: nunca com o jogador num mapa.
static int pode_trocar(void) { return (no_refugio && !na_ilha) || !IsWindow(jogo); }
static DWORD WINAPI tarefa_versao(void *h) { ONDE(820);
    char atual[16]; snprintf(atual, sizeof atual, "%ls", VERSAO);
    Release *r = malloc(sizeof *r); int q = r ? atu_procurar(atual, r) : -1;
    if (q != 1) { free(r); r = NULL; }
    if (!PostMessageW((HWND)h, M_VERSAO, (WPARAM)q, (LPARAM)r)) free(r);
    return 0;
}
static DWORD WINAPI tarefa_baixar(void *h) { ONDE(830);
    Release r = atu_release;
    PostMessageW((HWND)h, M_BAIXOU, (WPARAM)atu_baixar(&r, atu_novo), 0);
    return 0;
}
static int em_segundo_plano(LPTHREAD_START_ROUTINE f, HWND h) {
    HANDLE t = CreateThread(NULL, 0, f, h, 0, NULL);
    if (t) CloseHandle(t);
    return t != NULL;
}
static void procurar_versao(HWND h) { if (!atu_ocupado && em_segundo_plano(tarefa_versao, h)) atu_ocupado = 1; }
static void atualizar_programa(HWND h) {
    if (atu_ocupado || atualizacao != HA_VERSAO_NOVA || !pode_trocar()) return;
    atu_falhou = atu_desistiu = 0;
    if (em_segundo_plano(tarefa_baixar, h)) atu_ocupado = 2; else atu_falhou = 1;
}
static void nomes_da_troca(void) { // o download vai para a pasta de dados; o exe anterior só pode ser renomeado dentro do mesmo disco
    GetModuleFileNameW(NULL, atu_exe, MAX_PATH);
    juntar_nome(atu_novo, pasta_dados, L"\\ExpeditionOverlay-novo.exe");
    juntar_nome(atu_velho, pasta_exe, L"ExpeditionOverlay-velho.exe");
}
// O download conferiu: troca o exe e abre o novo. Se o jogador já saiu do Refúgio ou algo falhar, fica tudo como estava.
static void instalar_versao(HWND h, int baixou) { ONDE(840);
    atu_ocupado = 0;
    if (!baixou) { atu_falhou = 1; reg_erro(50, "update download failed"); return; }
    if (atu_desistiu || !pode_trocar() || !_wcsicmp(atu_exe, atu_novo) || !_wcsicmp(atu_exe, atu_velho)) { DeleteFileW(atu_novo); return; }
    salvar();
    if (unico) CloseHandle(unico); // senão o novo acha que já há um aberto
    unico = NULL;
    reg_fechar(); // a versão nova abre antes de esta sair
    if (atu_trocar(atu_exe, atu_novo, atu_velho)) { DestroyWindow(h); return; }
    reg_reabrir(); reg_erro(50, "update could not replace the program");
    unico = CreateMutexW(NULL, FALSE, L"ExpeditionOverlay");
    DeleteFileW(atu_novo); atu_falhou = 1;
}
static void texto_preco(wchar_t *q) {
    long long min = (time(NULL) - precos.quando) / 60;
    if (baixando) wcscpy(q, T(L"Buscando...", L"Fetching..."));
    else if (!precos.quando) wcscpy(q, falhou ? T(L"Não deu para buscar. Usando referência (~)", L"Could not fetch. Using reference (~)") : T(L"Usando valores de referência (~)", L"Using reference values (~)"));
    else if (min < 1 && !falhou) swprintf(q, 96, T(L"Agora mesmo. 1 div = %.0f ex", L"Just now. 1 div = %.0f ex"), precos.divine);
    else if (falhou) swprintf(q, 96, min < 120 ? T(L"Não deu para buscar. Preços de %lld min atrás", L"Could not fetch. Prices from %lld min ago") : T(L"Não deu para buscar. Preços de %lld h atrás", L"Could not fetch. Prices from %lld h ago"), min < 120 ? min : min / 60);
    else swprintf(q, 96, min < 120 ? T(L"%lsHá %lld min. 1 div = %.0f ex", L"%ls%lld min ago. 1 div = %.0f ex") : T(L"%lsHá %lld h. 1 div = %.0f ex", L"%ls%lld h ago. 1 div = %.0f ex"), L"", min < 120 ? min : min / 60, precos.divine);
}
static int atlas_vale(void) { return atlas_quando && GetTickCount() - atlas_quando < 15 * 60000; }
static void desenhar_refugio(HDC dc) {
    wchar_t q[96]; int L = largura(), f = faixa_versao(), pode = pode_atualizar(), falta = (int)((ESPERA - (time(NULL) - precos.quando) + 59) / 60);
    if (f) {
        swprintf(q, 96, T(L"Versão %ls disponível", L"Version %ls available"), versao_nova);
        bloco(dc, cp(10, TOPO + 4, L - 124, 24), atu_falhou ? T(L"Não atualizou. Tente de novo", L"Update failed. Try again") : q, FUNDO, LARANJA, DT_LEFT);
        bloco(dc, botao_faixa(), atu_ocupado == 2 ? L"..." : T(L"Atualizar", L"Update"), atu_ocupado ? APAGADA : VERDE, atu_ocupado ? FRACO : 0, DT_CENTER);
    }
    bloco(dc, cp(10, TOPO + 4 + f, L - 124, 24), T(L"Preços das recompensas", L"Reward prices"), FUNDO, BRANCO, DT_LEFT);
    if (pode) wcscpy(q, T(L"Atualizar", L"Refresh")); else if (baixando || falta <= 0) wcscpy(q, L"..."); else swprintf(q, 96, falta < 60 ? T(L"Em %d min", L"In %d min") : T(L"Em %d h %02d", L"In %d h %02d"), falta < 60 ? falta : falta / 60, falta % 60);
    bloco(dc, botao_preco(), q, pode ? cor[NORMAL] : APAGADA, pode ? 0 : FRACO, DT_CENTER);
    texto_preco(q); bloco(dc, cp(10, TOPO + 29 + f, L - 20, 18), q, FUNDO, falhou || time(NULL) - precos.quando > VALIDADE ? LARANJA : FRACO, DT_LEFT); // laranja: já vale atualizar
    int tem = atlas_vale();
    if (!tem) wcscpy(q, T(L"Próximo mapa: abra a janela dele no Atlas", L"Next map: open its window on the Atlas"));
    else if (!atlas_corda && !atlas_area) wcscpy(q, T(L"Próximo mapa: lido, sem alcance nem raio extra", L"Next map: read, no extra range or radius"));
    else swprintf(q, 96, T(L"Próximo mapa: alcance %d%%, raio %d%%", L"Next map: range %d%%, radius %d%%"), 100 + atlas_corda, 100 + atlas_area);
    bloco(dc, cp(10, TOPO + 53 + f, L - 20, 20), q, FUNDO, !tem ? FRACO : atlas_corda || atlas_area ? VERDE : BRANCO, DT_LEFT);
}
static void desenhar_escolher(HDC dc, int e, int vale_) { // vale_ = 0: a opção não faz efeito agora
    HBRUSH b = CreateSolidBrush(RGB(70, 70, 82));
    for (int k = 0; k < escolher[e].n; k++) {
        int sim = k == escolhido(e);
        RECT m = botao_escolher(e, k);
        bloco(dc, m, escolher[e].t[!!ingles][k], sim ? vale_ ? cor[NORMAL] : RGB(80, 80, 92) : APAGADA, sim && vale_ ? 0 : vale_ ? BRANCO : FRACO, DT_CENTER);
        if (!sim) FrameRect(dc, &m, b);
    }
    DeleteObject(b);
}
static void desenhar_guia(HDC dc) {
    static const wchar_t *ajuste[5][2][2] = { // o que ajustar no jogo, e o valor
        {{L"Map Zoom", L"0%"}, {L"Map Zoom", L"0%"}}, {{L"Map Transparency", L"100%"}, {L"Map Transparency", L"100%"}},
        {{L"Landscape Transparency", L"0%"}, {L"Landscape Transparency", L"0%"}},
        {{L"Idioma do jogo", L"English"}, {L"Game language", L"English"}}, {{L"Modo de tela", L"Windowed Fullscreen"}, {L"Display mode", L"Windowed Fullscreen"}}};
    SelectObject(dc, fonte_grande_p);
    bloco(dc, cp(10, TOPO + 4, LARG - 20, 26), T(L"Antes de começar", L"Before you start"), FUNDO, BRANCO, DT_LEFT);
    SelectObject(dc, fonte_p);
    bloco(dc, cp(10, TOPO + 34, LARG - 20, 18), T(L"Ajuste uma vez no Path of Exile 2:", L"Set this once in Path of Exile 2:"), FUNDO, FRACO, DT_LEFT);
    for (int i = 0; i < 5; i++) {
        RECT l = cp(10, TOPO + 56 + i * 24, LARG - 20, 22);
        bloco(dc, l, L"", APAGADA, BRANCO, 0);
        bloco(dc, cp(18, TOPO + 56 + i * 24, 164, 22), ajuste[i][!!ingles][0], APAGADA, BRANCO, DT_LEFT);
        bloco(dc, cp(184, TOPO + 56 + i * 24, LARG - 202, 22), ajuste[i][!!ingles][1], APAGADA, cor[SEMPRE], DT_RIGHT);
    }
    bloco(dc, cp(10, TOPO + 176, LARG - 20, 16), T(L"Sem isso a leitura da tela falha.", L"Without this, screen reading fails."), FUNDO, FRACO, DT_LEFT);
    bloco(dc, botao_guia(), T(L"Entendi", L"Got it"), VERDE, 0, DT_CENTER);
}
static void desenhar_opcoes(HDC dc) {
    static const wchar_t *nomes[2][4] = {{L"Mapa", L"Preços", L"Rota", L"Programa"}, {L"Map", L"Prices", L"Route", L"Program"}};
    int L = largura(); wchar_t q[96];
#define ROTULO(y, w, t, c) bloco(dc, cp(10, y, w, 24), t, FUNDO, c, DT_LEFT)
#define DICA(y, t, c) bloco(dc, cp(10, y, L - 20, 18), t, FUNDO, c, DT_LEFT)
    for (int i = 0; i < 4; i++) bloco(dc, botao_aba(i), nomes[!!ingles][i], i == aba ? cor[NORMAL] : APAGADA, i == aba ? 0 : BRANCO, DT_CENTER);
    if (atualizacao == HA_VERSAO_NOVA) bloco(dc, cp(8 + ABA_PROGRAMA * 82 + 70, TOPO + 4, 6, 6), L"", LARANJA, 0, 0);
    for (int i = 0; i < 4; i++) for (int k = 0; k < 2; k++) if (aba == (i ? ABA_ROTA : ABA_PRECOS)) bloco(dc, botao_passo(i, k), k ? L"+" : L"\x2212", APAGADA, BRANCO, DT_CENTER);
    if (aba == ABA_MAPA) {
        ROTULO(70, 160, T(L"Etiquetas no mapa", L"Map labels"), BRANCO);
        desenhar_escolher(dc, E_ETIQUETAS, 1);
        DICA(96, T(L"Atenção: consome muita CPU e pode baixar o FPS", L"Warning: heavy on CPU, may lower your FPS"), LARANJA);
        ROTULO(128, 160, T(L"Runas na etiqueta", L"Runes on the label"), usar_mapa ? BRANCO : FRACO);
        desenhar_escolher(dc, E_RUNAS, usar_mapa);
        DICA(156, com_icone ? T(L"Mostra o desenho da runa", L"Shows the rune icon") : T(L"Mostra três letras: Rag, Reb, Opu", L"Shows three letters: Rag, Reb, Opu"), FRACO);
        ROTULO(186, 160, T(L"Rumores no Atlas", L"Atlas rumours"), BRANCO);
        desenhar_escolher(dc, E_RUMORES, 1);
        DICA(214, T(L"Nota de cada frase. Notas: exphelper.net", L"Grades each line. Grades: exphelper.net"), FRACO);
        DICA(232, T(L"Lista: rumores.txt, na pasta de dados", L"List: rumores.txt, in the data folder"), FRACO);
    } else if (aba == ABA_PRECOS) {
        int pode = pode_atualizar();
        ROTULO(70, 138, T(L"Mostrar valores em", L"Show values in"), BRANCO);
        desenhar_escolher(dc, E_MOEDA, 1);
        ROTULO(passo_y[0], 188, T(L"Filtro: a partir de", L"Filter: from"), BRANCO);
        escrever_valor(q, 96, filtro * taxa(moeda) / taxa(DIVINE), 0); // sem o .999 de div_min
        bloco(dc, cp(228, passo_y[0], 76, 24), q, FUNDO, cor[SEMPRE], DT_CENTER);
        DICA(130, T(L"Recompensa desse valor ou mais passa na frente", L"Rewards worth this or more come first"), FRACO);
        DICA(146, T(L"(nível 6 pode passar, até 25% menos)", L"(tier 6 may win, up to 25% less)"), FRACO);
        ROTULO(166, 198, T(L"Preços das recompensas", L"Reward prices"), BRANCO);
        bloco(dc, botao_opcao(0), T(L"Atualizar preços", L"Refresh prices"), pode ? cor[NORMAL] : APAGADA, pode ? 0 : FRACO, DT_CENTER);
        texto_preco(q); DICA(194, q, falhou ? LARANJA : FRACO);
        DICA(214, T(L"Botão: só no Refúgio ou com jogo fechado", L"Button: only in Hideout or game closed"), FRACO);
    } else if (aba == ABA_ROTA) {
        const wchar_t *np[4] = {0, T(L"Explosivos", L"Explosives"), T(L"Alcance de posicionamento", L"Explosive Placement Range"), T(L"Raio do explosivo", L"Explosive Radius")};
        const int vp[4] = {0, max_exp, alc_pct, area_pct};
        ROTULO(70, 138, T(L"Tipo de rota", L"Route type"), BRANCO);
        desenhar_escolher(dc, E_ROTA, 1);
        DICA(96, modo_rota == ROTA_OPTIMAL ? T(L"Melhor total", L"Best total") : T(L"As recompensas mais caras primeiro", L"Most valuable rewards first"), FRACO);
        DICA(126, T(L"Lido do jogo. Mude só se estiver errado:", L"Read from the game. Change only if wrong:"), cor[NORMAL]);
        for (int i = 1; i < 4; i++) {
            ROTULO(passo_y[i], 188, np[i], BRANCO);
            swprintf(q, 96, i == 1 ? L"%d" : L"%d%%", vp[i]); bloco(dc, cp(228, passo_y[i], 76, 24), q, FUNDO, BRANCO, DT_CENTER);
        }
        ROTULO(240, 216, T(L"Medir alcance e raio pelo jogo", L"Measure range and radius"), BRANCO);
        bloco(dc, botao_opcao(1), medir_ate ? T(L"Medindo...", L"Measuring...") : T(L"Medir", L"Measure"), medir_ate ? VERDE : na_ilha ? cor[NORMAL] : APAGADA, medir_ate || na_ilha ? 0 : FRACO, DT_CENTER);
        DICA(266, *med_texto ? med_texto : T(L"Antes do 1º explosivo, com o mapa aberto", L"Before the 1st explosive, with the map open"), medir_ate ? LARANJA : FRACO);
    } else {
        DICA(70, T(L"Idioma", L"Language"), BRANCO);
        for (int i = 0; i < 2; i++) bloco(dc, botao_idioma(i), i ? T(L"Inglês", L"English") : T(L"Português Brasil", L"Brazilian Portuguese"), i == ingles ? cor[NORMAL] : APAGADA, i == ingles ? 0 : BRANCO, DT_CENTER);
        swprintf(q, 96, T(L"Versão %ls", L"Version %ls"), VERSAO); ROTULO(130, 158, q, BRANCO);
        if (atualizacao == HA_VERSAO_NOVA) {
            int pode = !atu_ocupado && pode_trocar();
            bloco(dc, botao_versao(), atu_ocupado == 2 ? T(L"Baixando...", L"Downloading...") : T(L"Atualizar programa", L"Update program"), pode ? VERDE : APAGADA, pode ? 0 : FRACO, DT_CENTER);
            swprintf(q, 96, T(L"Versão %ls disponível", L"Version %ls available"), versao_nova); DICA(158, q, LARANJA);
            if (atu_falhou) DICA(180, T(L"Não atualizou. Tente de novo", L"Update failed. Try again"), LARANJA);
            else if (!pode_trocar()) DICA(180, T(L"Só atualiza no Refúgio ou com o jogo fechado", L"Updates only in Hideout or with game closed"), FRACO);
        } else if (atualizacao != SEM_ATUALIZACAO) {
            bloco(dc, botao_versao(), atu_ocupado ? L"..." : T(L"Procurar atualizações", L"Check for updates"), APAGADA, atu_ocupado ? FRACO : BRANCO, DT_CENTER);
            if (atualizacao == NA_MAIS_NOVA) DICA(158, T(L"Você está na versão mais nova", L"You have the latest version"), VERDE);
            else DICA(158, T(L"Não consegui verificar agora", L"Could not check right now"), FRACO);
            DICA(180, T(L"Também procura sozinho toda vez que abre", L"Also checks by itself every time it opens"), FRACO);
        }
        bloco(dc, botao_pasta(), T(L"Abrir pasta de dados", L"Open data folder"), APAGADA, BRANCO, DT_CENTER);
        bloco(dc, botao_relatorio(), GetTickCount64() < copiado_ate ? T(L"Copiado!", L"Copied!") : T(L"Copiar relatório", L"Copy error report"), GetTickCount64() < copiado_ate ? VERDE : APAGADA, GetTickCount64() < copiado_ate ? 0 : BRANCO, DT_CENTER);
        DICA(atualizacao ? 232 : 184, T(L"O antivírus pode fechar ou apagar o programa", L"Antivirus can close or delete this app"), FRACO);
        for (int i = 0; i < 2; i++) {
            int y = (atualizacao ? 256 : 208) + i * 28;
            ROTULO(y, 188, i ? T(L"Transparência do painel", L"Panel transparency") : T(L"Tamanho do painel", L"Panel size"), BRANCO);
            swprintf(q, 96, !i && esc_p < esc * painel_pct / 100 - .001f ? T(L"%d%% (máx.)", L"%d%% (max)") : L"%d%%", i ? transp : painel_pct); bloco(dc, cp(228, y, 76, 24), q, FUNDO, BRANCO, DT_CENTER);
            for (int k = 0; k < 2; k++) bloco(dc, botao_ajuste(i, k), k ? L"+" : L"\x2212", APAGADA, BRANCO, DT_CENTER);
        }
    }
#undef ROTULO
#undef DICA
}
// Barra de cima, igual nos três tamanhos: bolinha de estado, texto, Runas, Opções, tamanhos e X.
static void desenhar_barra(HDC dc) {
    int aviso = !tem_log || falhou || atu_falhou || atualizacao == HA_VERSAO_NOVA || (na_ilha && (*recado || falta_det || (rota_ligada && rota_velha)));
    COLORREF estado = !IsWindow(jogo) ? FRACO : aviso ? LARANJA : VERDE; // cinza = esperando o jogo
    HGDIOBJ p = SelectObject(dc, GetStockObject(NULL_PEN)), f = SelectObject(dc, GetStockObject(DC_BRUSH));
    SetDCBrushColor(dc, estado);
    Ellipse(dc, pp(10), pp(12), pp(10) + pp(8) + 1, pp(12) + pp(8) + 1);
    SelectObject(dc, p); SelectObject(dc, f);
    RECT nome_ = cp(23, 5, 0, 22); nome_.right = botao(2).left - pp(1); // com menos, o nome é cortado na barra mínima em 720
    if (tamanho == MINIMO) {
        wchar_t q[96] = L""; COLORREF c = BRANCO;
        if (na_ilha && (*recado || falta_det)) { c = LARANJA; wcscpy(q, T(L"Veja a rota", L"Check the route")); }
        else if (na_ilha && rota_ligada && rota_velha) { c = LARANJA; wcscpy(q, T(L"Rota antiga", L"Old route")); }
        else if (na_ilha || !tem_log) texto_resumo(q);
        if (!*q && aviso) { // nada lido: o motivo da bolinha laranja
            c = LARANJA;
            if (atu_falhou) wcscpy(q, T(L"Não atualizou", L"Update failed"));
            else if (atualizacao == HA_VERSAO_NOVA) swprintf(q, 96, T(L"Atualize: %ls", L"Update: %ls"), versao_nova);
            else if (falhou) wcscpy(q, T(L"Sem preços novos", L"No new prices"));
            else if (IsWindow(jogo) && !tem_log) wcscpy(q, T(L"Sem Client.txt", L"No Client.txt"));
        }
        if (!*q) { c = BRANCO; wcscpy(q, L"ExpeditionOverlay"); }
        bloco(dc, nome_, q, FUNDO, c, DT_LEFT);
    }
    else bloco(dc, nome_, !IsWindow(jogo) ? T(L"Esperando o jogo", L"Waiting for game") : na_ilha ? T(L"Expedição", L"Expedition") : refugio() ? T(L"Refúgio", L"Hideout") : tem_log ? T(L"Fora da Expedição", L"No Expedition") : T(L"Sem Client.txt", L"No Client.txt"), FUNDO, na_ilha ? VERDE : FRACO, DT_LEFT);
    bloco(dc, botao(2), T(L"Runas", L"Runes"), config == RUNAS ? cor[NORMAL] : APAGADA, config == RUNAS ? 0 : BRANCO, DT_CENTER);
    bloco(dc, botao(1), T(L"Opções", L"Options"), config == OPCOES ? cor[NORMAL] : APAGADA, config == OPCOES ? 0 : BRANCO, DT_CENTER);
    for (int i = INTEIRO; i <= MINIMO; i++) { // o desenho: três, duas ou uma linha
        RECT b = botao_tamanho(i); int riscos = 3 - i;
        bloco(dc, b, L"", i == tamanho ? cor[NORMAL] : APAGADA, 0, 0);
        for (int k = 0; k < riscos; k++) {
            int y = (b.top + b.bottom) / 2 - pp(1) + (2 * k - riscos + 1) * pp(2);
            bloco(dc, (RECT){b.left + pp(4), y, b.right - pp(4), y + pp(2)}, L"", i == tamanho ? FUNDO : BRANCO, 0, 0);
        }
    }
    bloco(dc, botao(0), L"X", APAGADA, BRANCO, DT_CENTER);
}
static void desenhar(HWND h) { ONDE(610);
    PAINTSTRUCT ps; RECT t; GetClientRect(h, &t);
    HDC d = BeginPaint(h, &ps), dc = CreateCompatibleDC(d);
    HBITMAP b = CreateCompatibleBitmap(d, t.right, t.bottom), velho = SelectObject(dc, b);
    bloco(dc, t, L"", FUNDO, BRANCO, 0);
    SelectObject(dc, fonte_p);
    int L = largura();
    desenhar_barra(dc);
    wchar_t a[180], s[400];
    if (config == OPCOES) desenhar_opcoes(dc);
    else if (config == GUIA) desenhar_guia(dc);
    else if (tamanho != INTEIRO) {} // tamanhos reduzidos: só as barras (e as listas, se abertas)
    else if (refugio()) desenhar_refugio(dc);
    else {
    COLORREF c = texto_conselho(a, s), fundo = c == BRANCO ? RGB(34, 34, 40) : mistura(c, FUNDO, 20); // o conselho é um cartão na cor dele
    bloco(dc, cp(8, TOPO + 1, L - 16, 51), L"", fundo, 0, 0);
    bloco(dc, cp(8, TOPO + 1, 4, 51), L"", c == BRANCO ? FRACO : c, 0, 0);
    SelectObject(dc, fonte_grande_p);
    bloco(dc, cp(20, TOPO + 3, L - 32, 27), a, fundo, c, DT_LEFT);
    SelectObject(dc, fonte_p);
    bloco(dc, cp(20, TOPO + 29, L - 32, 19), s, fundo, RGB(205, 205, 212), DT_LEFT);
    if (!parado()) {
        int r[N_RUNAS], n = n_chips(r);
        arrumar_chips(r, n);
        bloco(dc, cp(10, TOPO + AVISO, L - 114, 18), n ? T(L"Já propagam (clique para tirar):", L"Propagating (click to remove):") : T(L"Nada propagando ainda", L"Nothing propagating yet"), FUNDO, FRACO, DT_LEFT);
        bloco(dc, botao_zerar(), T(L"Zerar ilha", L"Reset island"), APAGADA, BRANCO, DT_CENTER);
        for (int i = 0; i < n; i++) chip_na_tela(dc, chip[i], r[i]);
    }
    }
    if (tem_rota()) {
        wchar_t q[96]; int curto = tamanho == ESSENCIAL;
        int hora = !quer_rota && (rota_ligada ? rota_velha : remnants_lidos() > 0); // verde só quando é hora de clicar
        bloco(dc, botao_rota(0), quer_rota ? T(L"Gerando...", L"Generating...") : rota_ligada ? T(L"Gerar de novo", L"Generate again") : T(L"Gerar rota", L"Generate route"), hora ? VERDE : APAGADA, hora ? 0 : BRANCO, DT_CENTER);
        bloco(dc, botao_rota(1), curto ? T(L"Apagar", L"Clear") : T(L"Apagar rota", L"Clear route"), APAGADA, rota_ligada || quer_rota ? BRANCO : FRACO, DT_CENTER);
        if (!curto || aviso_rota()) {
            texto_rota(q);
            bloco(dc, cp(10, base_rota() + 30, LARG - 20, 18), q, FUNDO, *recado || quer_rota || (rota_ligada && rota_velha) ? LARANJA : FRACO, DT_LEFT);
        }
        if (curto) { texto_resumo(q); bloco(dc, cp(202, TOPO, LARG - 210, 26), q, FUNDO, rota_ligada ? cor[SEMPRE] : FRACO, DT_RIGHT); }
        else { texto_valor(q); bloco(dc, cp(10, base_rota() + 49, LARG - 20, 20), q, FUNDO, rota_ligada ? cor[SEMPRE] : FRACO, DT_LEFT); }
        if (falta_det) bloco(dc, botao_det(), T(L"Estou no detonador", L"Standing at the Detonator"), quer_rota ? APAGADA : VERDE, quer_rota ? BRANCO : 0, DT_CENTER);
    }
    if (config == RUNAS) {
        uint8_t p[N_RUNAS]; propagando(p, -1);
        int y = base_config();
        bloco(dc, cp(10, y, L - 20, 18), T(L"Arraste para mudar o nível da runa. Clique para marcar como já propagando.", L"Drag to change a rune's level. Click to mark as already propagating."), FUNDO, FRACO, DT_LEFT);
        for (int k = 0; k < N_CATEGORIAS; k++) {
            static const wchar_t *o_que[2][N_CATEGORIAS] = {{L"Pega primeiro", L"Vale muito", L"Vale bem", L"Vale pouco", L"Quase nada", L"Pesa contra"},
                {L"Top priority", L"Worth a lot", L"Worth it", L"Small bonus", L"Almost nothing", L"Counts against"}};
            bloco(dc, cp(8 + k * (COL_L + 6), y + 20, COL_L, 20), titulo[ingles][k], FUNDO, cor[k], DT_CENTER);
            bloco(dc, cp(8 + k * (COL_L + 6), y + 39, COL_L, 18), o_que[!!ingles][k], FUNDO, FRACO, DT_CENTER);
            for (int i = 0; i < tam[k]; i++) {
                int q = lista[k][i];
                runa_na_tela(dc, runa_config(k, i), q, p[q]);
            }
        }
        if (pega >= 0 && solta_c >= 0) { // onde a runa vai cair se você soltar agora
            RECT m = runa_config(solta_c, solta_i); HBRUSH h_ = CreateSolidBrush(BRANCO);
            for (int k = 0; k < pp(2); k++) { FrameRect(dc, &m, h_); InflateRect(&m, -1, -1); }
            DeleteObject(h_);
        }
        int certo = confirmar_ate && (int)(confirmar_ate - GetTickCount()) > 0;
        bloco(dc, botao_restaurar(), certo ? T(L"Confirmar? Clique de novo", L"Sure? Click again") : T(L"Restaurar padrão", L"Restore default"), certo ? LARANJA : APAGADA, certo ? 0 : BRANCO, DT_CENTER);
    }
    BitBlt(d, 0, 0, t.right, t.bottom, dc, 0, 0, SRCCOPY);
    SelectObject(dc, velho); DeleteObject(b); DeleteDC(dc);
    EndPaint(h, &ps);
}

// Um aviso nunca fica em cima de uma barra: se ela estiver no caminho, ele vai para depois dela.
static int desviar(int y1, int y2, int larg) {
    int x = 0, x0 = (int)(painel.x0 + painel.lado * 15.8f);
    for (int antes = -1; antes != x;) { // ao sair de uma barra pode cair em outra que já passou na lista
        antes = x;
        for (int j = 0; j < n_seguidas; j++) {
            const Barra *b = &seguida[j].lida;
            float a = foto_h * .038f; // b->x, b->y = canto do primeiro círculo
            int e = (int)(b->x - a * 1.4f) - x0, d = (int)(b->x + (b->casas - 1) * foto_h * .0526f + a * 2.4f) - x0;
            if (y2 > b->y - a * .3f && y1 < b->y + a * 1.3f && x < d && x + larg > e) x = d + px(4);
        }
    }
    return x;
}
static int nivel_boa(const Linha *l, const uint8_t *ja) { // a cor da linha é a do melhor nível novo: 5 roxo, 4 verde-água
    for (int k = 0; k < l->n; k++) if (l->runa[k] >= 0 && l->ouro[k] && !ja[l->runa[k]] && regras.categoria[l->runa[k]] == OTIMA) return OTIMA;
    return BOA;
}
static void desenhar_avisos(HWND h) { ONDE(620); // ao lado de cada linha do painel
    PAINTSTRUCT ps; RECT t; GetClientRect(h, &t);
    HDC dc = BeginPaint(h, &ps);
    bloco(dc, t, L"", CHAVE, 0, 0);
    SelectObject(dc, fonte);
    uint8_t ja[N_RUNAS];
    contexto(ja, atual);
    for (int i = 0; i < painel.n; i++) {
        wchar_t s[470], q[400];
        int m = i == conselho.linha, minha = i == linha_escolhida, ja_tem = linha_escolhida >= 0, trava = ja_tem && atual >= 0 && escolha[atual].trava == TRAVADA, presa = trava && !palpite;
        if (ja_tem && !minha && !m) continue; // já escolhido: só interessam a escolha e qual era a melhor
        douradas(&painel.l[i], ja, ja, q);
        wchar_t v[32] = L"";
        if (vale[i] > 0) escrever_valor(v, 32, vale[i], vale_est[i]);
        int cara = conselho.faixa[i] == RECOMPENSA; // cara: o valor vem na frente
        if (!m && !minha && !wcscmp(q, T(L"não propaga", L"does not propagate"))) wcscpy(s, *v ? v : L"\x2013"); // basta o valor
        else swprintf(s, 470, L"%ls%ls%ls%ls%ls%ls", minha ? presa ? T(L"TRAVADA: ", L"LOCKED: ") : m ? T(L"ESCOLHIDA, a melhor: ", L"CHOSEN, the best: ") : T(L"ESCOLHIDA: ", L"CHOSEN: ") : m ? presa ? T(L"A melhor era: ", L"The best was: ") : ja_tem ? conselho.v == REROLL || trava ? T(L"MELHOR: ", L"BEST: ") : T(L"TROQUE: ", L"SWAP: ") : conselho.v == PEGAR ? T(L"PEGUE: ", L"TAKE: ") : T(L"MELHOR: ", L"BEST: ") : L"", cara ? v : L"", cara ? L" | " : L"", q, !cara && *v ? L" \x00B7 " : L"", !cara ? v : L"");
        int f = conselho.faixa[i];
        COLORREF c = conselho.banida[i] >= 0 ? cor[BANIDA] : f == RECOMPENSA || f == TEM_SEMPRE || f == SEMPRE_REPETIDA ? cor[SEMPRE] : f == BOA_NOVA ? cor[nivel_boa(&painel.l[i], ja)] : f == NORMAL_NOVA ? cor[NORMAL] : FRACO;
        SIZE z; GetTextExtentPoint32W(dc, s, (int)wcslen(s), &z);
        int num = px(17), larg = num + z.cx + px(9), y = (int)(painel.l[i].y + painel.lado * .5f) - px(12), x = desviar(y, y + px(24), larg);
        int cheia = m ? minha || !presa : minha && presa, verde = conselho.v != REROLL && (ja_tem || conselho.v == PEGAR || conselho.v == GRANDE);
        wchar_t n_[4]; swprintf(n_, 4, L"%d", i + 1); // a lista do jogo não tem números
        bloco(dc, (RECT){x, y, x + num, y + px(24)}, n_, RGB(58, 58, 68), BRANCO, DT_CENTER);
        bloco(dc, (RECT){x + num, y, x + larg, y + px(24)}, s, cheia ? verde ? VERDE : LARANJA : FUNDO, cheia ? 0 : c, DT_CENTER);
    }
    EndPaint(h, &ps);
}

// "6 Rag Reb": quantas runas, e as que ele propaga (três letras na cor da runa, ou o desenho dela).
// Número em fundo verde = grande, deixe para o final. Valor em fundo dourado = passa do filtro.
static int alt_linha(void) { return px(com_icone ? 24 : 17); }
static int alt_etiqueta(void) { return alt_linha() + px(16); } // valor em cima, runas embaixo
static int texto_etiqueta(HDC dc, const Barra *b, int pinta) { // pinta = largura da janela, ou 0 para só medir; devolve a largura
    wchar_t s[8]; SIZE z; int x = px(5), topo = px(16), alt = alt_linha(), lado = alt - px(2);
    SelectObject(dc, com_icone ? fonte : fonte_mini);
    if (pinta) { RECT t = {0, 0, 4000, 200}; bloco(dc, t, L"", FUNDO, 0, 0); }
    for (int k = -1; k < b->n; k++) {
        if (k >= 0 && !b->ouro[k]) continue;
        if (k >= 0 && com_icone) {
            if (pinta) GdiAlphaBlend(dc, x, topo + px(1), lado, lado, mini_dc, 0, b->runa[k] * MINI, MINI, MINI, (BLENDFUNCTION){AC_SRC_OVER, 0, 255, AC_SRC_ALPHA});
            x += lado + px(2);
            continue;
        }
        if (k < 0) swprintf(s, 8, L"%d", b->n); else swprintf(s, 8, L"%.3ls", nome(b->runa[k]));
        int l = (int)wcslen(s);
        GetTextExtentPoint32W(dc, s, l, &z);
        if (pinta && k < 0 && b->n >= regras.grande_de) { bloco(dc, (RECT){x - px(3), topo, x + z.cx + px(3), topo + alt - px(1)}, s, VERDE_FUNDO, 0, DT_CENTER); SetBkColor(dc, FUNDO); }
        else if (pinta) { SetTextColor(dc, k >= 0 ? natural(b->runa[k]) : BRANCO); TextOutW(dc, x, topo + (alt - z.cy) / 2, s, l); }
        x += z.cx + px(5);
    }
    Pedaco p; valor_curto(&p, b); SelectObject(dc, fonte_valor);
    int l = (int)wcslen(p.t); GetTextExtentPoint32W(dc, p.t, l, &z);
    if (z.cx + px(10) > x) x = z.cx + px(10);
    if (pinta) { int cara = p.c == cor[SEMPRE]; bloco(dc, (RECT){0, 0, pinta, px(16)}, p.t, cara ? p.c : FUNDO, cara ? 0 : p.c, DT_CENTER); }
    COLORREF aro = pinta ? aro_reroll(b) : 0;
    if (aro) { HBRUSH h = CreateSolidBrush(aro); RECT r = {0, 0, pinta, alt_etiqueta()}; for (int k = 0; k < px(2); k++) { FrameRect(dc, &r, h); InflateRect(&r, -1, -1); } DeleteObject(h); }
    return x;
}
static void desenhar_etiqueta(HWND h, int j) { ONDE(630);
    PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
    SetBkMode(dc, TRANSPARENT);
    RECT t; GetClientRect(h, &t); texto_etiqueta(dc, &mapa[j].info, t.right);
    EndPaint(h, &ps);
}
static void mostrar_etiquetas(void) { ONDE(630);
    static struct { int x, y, w, on; Barra info; COLORREF aro; } antes[MAX_MAPA];
    static int modo = -1; static float escala;
    static int m_ = -1, i_ = -1; static float f_;
    int refaz = modo != com_icone || escala != esc || m_ != moeda || f_ != regras.div_min || i_ != ingles;
    i_ = ingles; m_ = moeda; f_ = regras.div_min;
    modo = com_icone; escala = esc;
    int frente = com_mapa() && mapa_aberto && IsWindow(jogo) && GetForegroundWindow() == jogo;
    POINT o = {0, 0};
    RECT c = {0};
    if (frente) { ClientToScreen(jogo, &o); GetClientRect(jogo, &c); }
    float dt = frente && (vel_x || vel_y) ? (float)segundos(medido) + .012f : 0; // + o tempo até aparecer na tela
    if (dt > .15f) dt = .15f;
    float sx = des_x + vel_x * dt, sy = des_y + vel_y * dt;
    RECT menu = {0}, cruza; if (frente && IsWindowVisible(tela)) GetWindowRect(tela, &menu); // nada por cima do menu
    HDWP lote = BeginDeferWindowPos(MAX_MAPA + 1); // todas no mesmo quadro
    for (int j = 0; j < MAX_MAPA; j++) {
        float x = mapa[j].x + sx, y = mapa[j].y + sy;
        int on = frente && usar_mapa && !quer_rota && // para fazer a rota é preciso ver o mapa que elas tapam
                  j < n_mapa && mapa[j].info.n && !(rota_ligada && rota_feita.ok && !memcmp(&pintada[j], &mapa[j].info, sizeof(Barra))) && x > 0 && y > 0 && x < c.right && y < c.bottom && !(aberto && x < painel.x0 + painel.lado * 16);
        if (on && antes[j].w) { RECT e = {o.x + (int)x - antes[j].w / 2, o.y + (int)(y - foto_h * .0095f) - alt_etiqueta(), o.x + (int)x + antes[j].w / 2, o.y + (int)y}; on = !IntersectRect(&cruza, &e, &menu); }
        if (!on) { if (antes[j].on) { ShowWindow(etiqueta[j], SW_HIDE); antes[j].on = 0; } continue; }
        int novo = refaz || antes[j].aro != aro_reroll(&mapa[j].info) || memcmp(&antes[j].info, &mapa[j].info, sizeof(Barra)) != 0;
        if (novo) {
            HDC dc = GetDC(etiqueta[j]);
            antes[j].w = texto_etiqueta(dc, &mapa[j].info, 0);
            ReleaseDC(etiqueta[j], dc);
            antes[j].info = mapa[j].info; antes[j].aro = aro_reroll(&mapa[j].info);
        }
        int X = o.x + (int)(x + .5f) - antes[j].w / 2, Y = o.y + (int)(y + .5f) - (int)(foto_h * .0095f) - alt_etiqueta();
        if (novo || !antes[j].on || X != antes[j].x || Y != antes[j].y)
            if (lote) lote = DeferWindowPos(lote, etiqueta[j], HWND_TOPMOST, X, Y, antes[j].w, alt_etiqueta(), SWP_NOACTIVATE | SWP_SHOWWINDOW);
        if (novo) InvalidateRect(etiqueta[j], NULL, FALSE);
        antes[j].x = X; antes[j].y = Y; antes[j].on = 1;
    }
    static int rota_on; int rota_ver = frente && rota_ligada && rota_feita.ok && !aberto;
    if (rota_ver && lote) { // por baixo do menu
        float e = rota_feita.s;
        lote = DeferWindowPos(lote, janela_rota, tela, o.x + (int)floorf(rota_x * e + sx + .5f), o.y + (int)floorf(rota_y * e + sy + .5f), 0, 0, SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    } else if (rota_on) ShowWindow(janela_rota, SW_HIDE);
    rota_on = rota_ver;
    if (lote) EndDeferWindowPos(lote);
}

static void criar_fontes(void) {
    HFONT *f[] = {&fonte, &fonte_grande, &fonte_mini, &fonte_valor}; static const int t[] = {12, 18, 11, 13}, p[] = {FW_SEMIBOLD, FW_BOLD, FW_BOLD, FW_BOLD};
    for (int i = 0; i < 4; i++) {
        if (*f[i]) DeleteObject(*f[i]);
        *f[i] = CreateFontW(-px(t[i]), 0, 0, 0, p[i], 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    }
    // Aumentar o painel para onde ele ainda cabe na tela do jogo (as vistas têm até uns 700 de altura).
    float cabe = alt_tela / 720.f;
    esc_p = esc * painel_pct / 100;
    if (esc_p > (cabe > esc ? cabe : esc)) esc_p = cabe > esc ? cabe : esc;
    if (esc_p < .8f) esc_p = .8f;
    if (fonte_p) { DeleteObject(fonte_p); DeleteObject(fonte_grande_p); }
    fonte_p = CreateFontW(-pp(12), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    fonte_grande_p = CreateFontW(-pp(18), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
}
static void opacidade(void) { SetLayeredWindowAttributes(tela, 0, (BYTE)(240 * (100 - transp) / 100), LWA_ALPHA); }
// Põe a janela no lugar escolhido, com o tamanho de agora, sem sair da tela do jogo (sem o jogo, do monitor).
static void posicionar(void) {
    RECT a, c; POINT o = {0, 0};
    if (IsWindow(jogo) && GetClientRect(jogo, &c) && c.bottom >= 600) {
        ClientToScreen(jogo, &o);
        a = (RECT){o.x, o.y, o.x + c.right, o.y + c.bottom};
    } else {
        MONITORINFO m = {.cbSize = sizeof m};
        GetMonitorInfoW(MonitorFromPoint(lugar_janela, MONITOR_DEFAULTTONEAREST), &m);
        a = m.rcMonitor;
    }
    int w = pp(largura()), h = pp(altura()), x = lugar_janela.x, y = lugar_janela.y;
    if (x + w > a.right) x = a.right - w;
    if (y + h > a.bottom) y = a.bottom - h;
    if (x < a.left) x = a.left;
    if (y < a.top) y = a.top;
    SetWindowPos(tela, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE);
}
// A interface acompanha a resolução do jogo: mesma proporção e mesmo lugar em qualquer tela.
static void ajustar_tela(void) {
    static RECT antes; static POINT o_antes;
    RECT c; POINT o = {0, 0};
    if (!IsWindow(jogo) || !GetClientRect(jogo, &c) || c.bottom < 600) return;
    ClientToScreen(jogo, &o);
    if (EqualRect(&c, &antes) && o.x == o_antes.x && o.y == o_antes.y) return;
    antes = c; o_antes = o;
    esc = c.bottom / 1080.f; alt_tela = c.bottom;
    if (esc < .8f) esc = .8f; // menor que isso não dá para ler
    criar_fontes();
    if (dir_rel > 0) lugar_janela = (POINT){o.x + c.right - (int)(dir_rel * c.bottom + .5f), o.y + (int)(topo_rel * c.bottom + .5f)};
    posicionar();
    InvalidateRect(tela, NULL, FALSE); InvalidateRect(avisos, NULL, FALSE);
}

static int chamado; // 1 = você pediu Mostrar; 2 = o jogo já veio para a frente
static int abrindo; // a tela de abertura está na frente: o app ainda não aparece
static void atualizar(void) {
    static uint32_t visto; static int era_visivel = -1;
    if (abrindo) return;
    HWND f = GetForegroundWindow(); int frente = IsWindow(jogo) && (f == jogo || f == tela); // arrastar o painel pode dar o foco a ele
    if (chamado && frente) chamado = 2; else if (chamado == 2) chamado = 0;
    int mostrar = !escondido() && (config || chamado == 1 || !IsWindow(jogo) || (frente && (na_ilha || no_refugio || aberto || !tem_log || chamado)));
    if (mostrar != era_visivel) { ShowWindow(tela, mostrar ? SW_SHOWNOACTIVATE : SW_HIDE); era_visivel = mostrar; }
    RECT r; GetWindowRect(tela, &r);
    if (!arrastando && (r.right - r.left != pp(largura()) || r.bottom - r.top != pp(altura()))) posicionar();
    if (mostrar) InvalidateRect(tela, NULL, FALSE);
    int ver = frente && aberto && painel.n;
    if (ver) {
        POINT o = {(int)(painel.x0 + painel.lado * 15.8f), 0};
        ClientToScreen(jogo, &o);
        uint32_t s = assinatura(&painel) ^ (uint32_t)painel.l[0].y * 31 ^ (uint32_t)conselho.linha * 977 ^ (uint32_t)n_escolhas * 7919 ^ (uint32_t)(linha_escolhida + 1) * 15485863 ^ (uint32_t)conselho.v * 611953 ^ (uint32_t)o.x << 16 ^ (uint32_t)mudancas * 2654435761u;
        for (int j = 0; j < n_seguidas; j++) s = s * 31 + (uint32_t)(seguida[j].lida.x / 4 * 8191 + seguida[j].lida.y / 4);
        SetWindowPos(avisos, HWND_TOPMOST, o.x, o.y, (int)(foto_h * 1.1f), foto_h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        if (s != visto) InvalidateRect(avisos, NULL, FALSE);
        visto = s;
    } else { ShowWindow(avisos, SW_HIDE); visto = 0; }
}

enum { T_LER = 1, T_AREA, T_SEGUIR, T_MAPA, T_JA, T_MEDIR, T_ROTA, T_RUMOR, T_VIGIA, T_FOTO, M_BANDEJA = WM_APP };

// Os rumores só são procurados fora dos mapas, com o jogo na frente.
static int quer_rumores(void) { return usar_rumores && !escondido() && IsWindow(jogo) && !na_ilha && no_refugio && GetForegroundWindow() == jogo; }
static UINT ritmo_rumor; // 0 = parado
static void ajustar_rumores(HWND h) {
    if (!quer_rumores()) { if (ritmo_rumor) KillTimer(h, T_RUMOR); ritmo_rumor = 0; ru_esconder(); if (!no_refugio || escondido()) ru_soltar(); }
    else if (!ritmo_rumor) SetTimer(h, T_RUMOR, ritmo_rumor = RU_PASSO, NULL);
}

static UINT ritmo_ler; // 0 = parado
static void ajustar_ritmo(HWND h) {
    UINT novo = escondido() ? 0 : na_ilha ? 400 : 1000; // fora da ilha olha bem menos
    if (novo == ritmo_ler) return;
    ritmo_ler = novo;
    if (novo) { SetTimer(h, T_LER, novo, NULL); return; }
    ajustar_rumores(h);
    KillTimer(h, T_LER); KillTimer(h, T_MAPA); KillTimer(h, T_SEGUIR); KillTimer(h, T_JA); KillTimer(h, T_MEDIR); KillTimer(h, T_ROTA);
    quer_rota = quer_aqui = seguindo = ligado_mapa = mapa_aberto = aberto = n_seguidas = config = 0; medir_ate = 0;
    mostrar_etiquetas();
}
// Na dúvida não esconde: só depois de ver o "0" com a seta acesa, e a seta cinza em três fotos seguidas.
static void vigiar_detonacao(HWND h) {
    RECT c; GetClientRect(jogo, &c);
    float s = foto_h / 1080.f;
    if (!na_ilha || detonado || !foto_h || foto_h != c.bottom || foto_w < c.right) return;
    if (!fotografar_parte((int)(c.right - 660 * s), (int)(920 * s), (int)(90 * s), (int)(35 * s))) return; // só o canto do botão
    Imagem im = {foto_px, c.right, foto_h, foto_passo};
    int d = ler_detonador(&im, (float)foto_h);
    if (d == 1) armado = 1; else if (d == 3) armado = 0;
    apagadas = d == 2 && armado ? apagadas + 1 : 0;
    if (apagadas < 3) return;
    detonado = 1; armado = apagadas = 0;
    ajustar_ritmo(h); atualizar();
}

// Um clique leva ao tamanho e fecha as listas. No Mínimo não há rota: a que estiver desenhada é apagada.
static void mudar_tamanho(int novo) {
    tamanho = novo; config = 0;
    if (tamanho == MINIMO) { apagar_rota(); quer_aqui = falta_det = 0; if (det_ok == 2) det_ok = 0; }
    atualizar(); // ajusta a altura antes de guardar o lugar
    salvar();
}

static void depois_de_olhar(HWND h, int era, unsigned tinha) {
    if (quer_ja) { quer_ja = 0; SetTimer(h, T_JA, 50, NULL); }
    if (com_mapa() && mapa_aberto && !ligado_mapa) SetTimer(h, T_MAPA, 15, NULL);
    if (n_seguidas && !seguindo) seguindo = SetTimer(h, T_SEGUIR, watcher, NULL) != 0;
    if (aberto || era || mudancas != tinha) atualizar();
}
#ifdef VIGIA
#include "vigia.h"
#endif

#include "abertura.h"

static void viu_guia(void) { if (config == GUIA) WritePrivateProfileStringA("regras", "guia", "1", ini); } // saiu do guia pela bandeja
enum { MB_MOSTRAR = 1, MB_RUNAS, MB_OPCOES, MB_SAIR };
static NOTIFYICONDATAW ic; // o ícone perto do relógio
static void comando_bandeja(HWND h, int c) { ONDE(920);
    if (c == MB_SAIR) { DestroyWindow(h); return; }
    if (!c) return;
    if (escondido()) { detonado = 0; ajustar_ritmo(h); }
    if (c != MB_MOSTRAR) viu_guia();
    if (c == MB_RUNAS) config = RUNAS;
    else if (c == MB_OPCOES) config = OPCOES;
    else { // Mostrar: fica à vista mesmo fora da ilha e do refúgio, até o jogo sair da frente
        if (config != GUIA) config = 0;
        chamado = 1;
        if (IsWindow(jogo)) SetForegroundWindow(jogo);
    }
    atualizar();
}
static void menu_bandeja(HWND h) { ONDE(910);
    HMENU m = CreatePopupMenu();
    if (!m) return;
    AppendMenuW(m, MF_STRING, MB_MOSTRAR, T(L"Mostrar", L"Show"));
    AppendMenuW(m, MF_STRING, MB_RUNAS, T(L"Runas", L"Runes"));
    AppendMenuW(m, MF_STRING, MB_OPCOES, T(L"Opções", L"Options"));
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING, MB_SAIR, T(L"Sair", L"Exit"));
    POINT p; GetCursorPos(&p);
    SetForegroundWindow(h); // sem isso o menu não fecha ao clicar fora
    int c = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, p.x, p.y, 0, h, NULL);
    PostMessageW(h, WM_NULL, 0, 0);
    DestroyMenu(m);
    comando_bandeja(h, c);
}

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    POINT p = {GET_X_LPARAM(l), GET_Y_LPARAM(l)};
    for (int j = 0; j < MAX_MAPA && etiqueta[j]; j++) if (h == etiqueta[j]) {
        if (m == WM_PAINT) { desenhar_etiqueta(h, j); return 0; }
        if (m == WM_NCHITTEST) return HTTRANSPARENT;
        break;
    }
    if (h == janela_rota && h) return m == WM_NCHITTEST ? HTTRANSPARENT : DefWindowProcW(h, m, w, l);
    static UINT barra_nova; if (!barra_nova) barra_nova = RegisterWindowMessageW(L"TaskbarCreated");
    if (m == barra_nova && h == tela) { Shell_NotifyIconW(NIM_ADD, &ic); return 0; } // o Explorer reiniciou: o ícone some
    switch (m) {
    case WM_PAINT: if (h == janela_rumor) { ru_desenhar(h); return 0; } h == avisos ? desenhar_avisos(h) : desenhar(h); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE; // o jogo continua com o foco
    case WM_NCHITTEST: {
        if (h == avisos || h == janela_rumor) return HTTRANSPARENT;
        RECT z = botao(2);
        ScreenToClient(h, &p);
        return p.y < pp(TOPO - 2) && p.x < z.left ? HTCAPTION : HTCLIENT;
    }
    case WM_ENTERSIZEMOVE: arrastando = 1; GetWindowRect(h, &antes_de_arrastar); return 0;
    case WM_EXITSIZEMOVE: {
        RECT r; GetWindowRect(h, &r); arrastando = 0;
        if (r.left != antes_de_arrastar.left || r.top != antes_de_arrastar.top) lugar_janela = (POINT){r.left, r.top}; // só um clique no título não muda o lugar
    }
        salvar(); if (GetForegroundWindow() == h && IsWindow(jogo)) SetForegroundWindow(jogo); return 0; // arrastar pelo título pega o foco: devolve
    case WM_TIMER:
        if (w != T_AREA && escondido()) return 0;
        if (w == T_AREA) {
            static int limpezas; if (limpezas < 10) { limpezas++; limpar_sobras(); }
            if (!IsWindow(jogo)) { jogo = FindWindowW(NULL, L"Path of Exile 2"); aberto = 0; }
            if (jogo) { ajustar_tela(); ler_area(); }
            ajustar_ritmo(h);
#ifdef VIGIA
            ajustar_vigia(h);
#endif
            soltar_foto_parada();
            if (precos_na_hora() && pode_atualizar()) baixar_precos(h);
            if (detonado && !na_ilha && !calculando) soltar_contorno(); // já não há rota a fazer
            ajustar_rumores(h);
            atualizar();
#ifdef VIGIA
        } else if (w == T_VIGIA) { vigia_pedir(h);
        } else if (w == T_FOTO) { KillTimer(h, T_FOTO); vigia_olhar(h);
#endif
        } else if (w == T_RUMOR) {
            if (!quer_rumores()) ajustar_rumores(h); // some na hora em que o jogo sai da frente
            else { UINT novo = olhar_rumores(); if (novo != ritmo_rumor) SetTimer(h, T_RUMOR, ritmo_rumor = novo, NULL); }
        } else if (w == T_MAPA) {
            static UINT passo; static unsigned vez;
            RECT c; GetClientRect(jogo, &c);
            if (!com_mapa() || !mapa_aberto || !IsWindow(jogo) || GetForegroundWindow() != jogo) { KillTimer(h, T_MAPA); ligado_mapa = 0; mostrar_etiquetas(); return 0; }
            if (!foto_h || c.bottom != foto_h || c.right > foto_w) return 0;
            if (!ligado_mapa) { ligado_mapa = 1; passo = 0; }
            // Fotografar é o que pesa no jogo: mede 10 vezes por segundo e, entre uma medida e outra, move pela velocidade.
            // Mapa fechado: não fotografa nada; a leitura completa avisa quando ele abrir.
            int andando = vel_x || vel_y, correndo = hypotf(vel_x, vel_y) > foto_h * .07f; // dash: mede em todo tique
            if (mapa_aberto && (!andando || correndo || ++vez % 3 == 0)) andando = seguir_mapa(c.right);
            mostrar_etiquetas();
            UINT novo = andando ? (UINT)ritmo_mapa / 3 : (UINT)ritmo_mapa;
            if (novo != passo) SetTimer(h, T_MAPA, passo = novo, NULL);
        } else if (w == T_ROTA) { // depois do Gerar rota: olha o mapa até ter tudo, por no máximo 12 s
            if (quer_rota && !calculando && GetForegroundWindow() == jogo) {
                RECT c; GetClientRect(jogo, &c); int l = fotografar(c.right); // o desenho antigo já saiu da tela
                if (l) { Imagem im = {foto_px, l, foto_h, foto_passo}; ler_mapa(&im); lembrar_explosivos(&im); achar_cobertos(&im); ligar_mapa(l); ler_lista(&im); int falta = medir_sozinho(&im) && (int)(quer_ate - GetTickCount()) > 9000; if (mapa_aberto && !falta) pedir_rota(&im); }
            }
            if (quer_rota && !calculando && (int)(GetTickCount() - quer_ate) > 0) {
                int aqui = quer_aqui; quer_rota = quer_aqui = 0; falta_rota(recado);
                if (det_ok == 2 && det_meio) det_ok = 0, aqui = 0; // o meio da tela não deu rota: não fica guardado
                falta_det = !det_ok && remnants_lidos() && mapa_aberto && contorno.quadros >= 2;
                if (falta_det && aqui) wcscpy(recado, T(L"Não vi o seu X no mapa: fique parado e tente", L"Your X was not seen: stand still and retry"));
                mostrar_etiquetas();
            }
            if (!quer_rota) KillTimer(h, T_ROTA);
            atualizar();
        } else if (w == T_MEDIR) {
            if (medir_ate && IsWindow(jogo) && GetForegroundWindow() == jogo) medir();
            if (medir_ate && (int)(GetTickCount() - medir_ate) > 0) { medir_ate = 0; if (med_raio <= 0) wcscpy(med_texto, T(L"Não vi o círculo verde. Tente de novo", L"Green circle not seen. Try again")); salvar(); }
            if (!medir_ate) { KillTimer(h, T_MEDIR); mostrar_etiquetas(); }
            atualizar();
        } else if (w == T_SEGUIR) {
            if (!n_seguidas || !IsWindow(jogo) || GetForegroundWindow() != jogo) { KillTimer(h, T_SEGUIR); seguindo = 0; mostrar_etiquetas(); return 0; }
#ifdef VIGIA
            if (vigiando) return 0; // as barras são seguidas na foto do vigia
#endif
            unsigned tinha = mudancas;
            RECT c; GetClientRect(jogo, &c);
            if (n_seguidas) seguir();
            if (n_mapa && com_mapa()) { ligar_mapa(c.right); mostrar_etiquetas(); }
            if (mudancas != tinha) { if (aberto) { ligar_painel(); avaliar(); } atualizar(); }
        } else if (w == T_LER || w == T_JA) {
            if (w == T_JA) KillTimer(h, T_JA);
            if (!IsWindow(jogo) || GetForegroundWindow() != jogo) return 0;
#ifdef VIGIA
            if (vigiando) { vigia_leitura(h, w == T_LER); return 0; } // na próxima foto do vigia
#endif
            int era = aberto; unsigned tinha = mudancas;
            olhar();
            if (no_refugio) olhar_atlas();
            depois_de_olhar(h, era, tinha);
            if (w == T_LER) vigiar_detonacao(h);
        }
        return 0;
    case WM_LBUTTONDOWN: {
        RECT rl, x = botao(0), o = botao(1), g = botao(2), z = botao_zerar(), o2 = botao_opcao(0), o5 = botao_opcao(1), r0 = botao_rota(0), r1 = botao_rota(1), rd = botao_det(), rp = botao_preco(), rf = botao_faixa(), rv = botao_versao(), rd_ = botao_pasta(), i0 = botao_idioma(0), i1 = botao_idioma(1); int passo_i = -1, passo_m = 0, muda = -1, para = 0;
        for (int e = 0; config == OPCOES && e < N_ESCOLHER; e++) for (int k = 0; k < escolher[e].n; k++) { RECT b = botao_escolher(e, k); if (PtInRect(&b, p) && k != escolhido(e)) { muda = e; para = k; } }
        for (int i = 0; i < 4; i++) for (int k = 0; k < 2; k++) { RECT b = botao_passo(i, k); if (config == OPCOES && PtInRect(&b, p)) { passo_i = i; passo_m = k; } }
        if (PtInRect(&x, p)) { DestroyWindow(h); return 0; }
        if (config == GUIA) { // qualquer botão que sai do guia conta como visto
            RECT e = botao_guia(), t0 = botao_tamanho(INTEIRO), t2 = botao_tamanho(MINIMO); RECT tt = {t0.left, t0.top, t2.right, t2.bottom};
            if (PtInRect(&e, p) || PtInRect(&o, p) || PtInRect(&g, p) || PtInRect(&tt, p)) WritePrivateProfileStringA("regras", "guia", "1", ini);
            if (PtInRect(&e, p)) { config = 0; atualizar(); return 0; }
        }
        RECT rr = botao_restaurar(); int confirmando = confirmar_ate && (int)(confirmar_ate - GetTickCount()) > 0; confirmar_ate = 0;
        if (config == RUNAS && PtInRect(&rr, p)) {
            if (!confirmando) confirmar_ate = (GetTickCount() + 4000) | 1;
            else { carregar_listas(0); aplicar_listas(); salvar(); mudancas++; if (aberto) avaliar(); }
            atualizar(); return 0;
        }
        for (int i = 0; config == OPCOES && i < 2; i++) for (int k = 0; k < 2; k++) {
            RECT b = botao_ajuste(i, k);
            if (!PtInRect(&b, p)) continue;
            int *v = i ? &transp : &painel_pct, a = i ? 0 : 90, z_ = i ? 40 : 150;
            *v += k ? 10 : -10; *v = *v < a ? a : *v > z_ ? z_ : *v;
            if (i) opacidade(); else criar_fontes();
            salvar(); InvalidateRect(tela, NULL, FALSE); atualizar(); return 0;
        }
        for (int i = INTEIRO; i <= MINIMO; i++) { RECT b = botao_tamanho(i); if (PtInRect(&b, p)) { mudar_tamanho(i); return 0; } }
        int painel_a_vista = config != OPCOES && config != GUIA && tamanho == INTEIRO; // conselho, runas propagando e painel do Refúgio
        if (tem_rota() && (PtInRect(&r0, p) || (falta_det && PtInRect(&rd, p)))) { if (!quer_rota && !calculando) { apagar_rota(); quer_rota = 1; quer_aqui = !PtInRect(&r0, p); eu_visto[0] = -9999; fotos_pedido = falta_exp = 0; ha_exp = -1; quer_ate = GetTickCount() + 12000; mostrar_etiquetas(); SetTimer(h, T_ROTA, 300, NULL); } }
        else if (tem_rota() && PtInRect(&r1, p)) { apagar_rota(); quer_aqui = 0; if (det_ok == 2) { det_ok = 0; falta_det = 1; } } // marcou no lugar errado: pode marcar de novo
        else if (config == OPCOES && na_ilha && PtInRect(&o5, p)) { med_raio = med_corda = 0; medir_ate = GetTickCount() + 20000; wcscpy(med_texto, T(L"Pegue o explosivo e aponte longe do detonador", L"Hold an explosive and aim far from the Detonator")); SetTimer(h, T_MEDIR, 500, NULL); }
        else if (config == OPCOES && aba == ABA_PROGRAMA && (PtInRect(&i0, p) || PtInRect(&i1, p))) { ingles = PtInRect(&i1, p) != 0; med_texto[0] = recado[0] = 0; repintar_rota(); mostrar_etiquetas(); InvalidateRect(avisos, NULL, FALSE); InvalidateRect(janela_rumor, NULL, FALSE); salvar(); }
        else if (painel_a_vista && faixa_versao() && PtInRect(&rf, p)) atualizar_programa(h);
        else if (config == OPCOES && aba == ABA_PROGRAMA && (rl = botao_relatorio(), PtInRect(&rl, p))) { if (reg_copiar(h)) copiado_ate = GetTickCount64() + 3000; }
        else if (config == OPCOES && aba == ABA_PROGRAMA && PtInRect(&rd_, p)) ShellExecuteW(NULL, L"open", pasta_dados, NULL, NULL, SW_SHOWNORMAL);
        else if (config == OPCOES && aba == ABA_PROGRAMA && atualizacao && PtInRect(&rv, p)) { if (atualizacao == HA_VERSAO_NOVA) atualizar_programa(h); else procurar_versao(h); }
        else if (painel_a_vista && refugio() && PtInRect(&rp, p)) { if (pode_atualizar()) baixar_precos(tela); }
        else if (PtInRect(&g, p)) config = config == RUNAS ? 0 : RUNAS;
        else if (PtInRect(&o, p)) config = config == OPCOES ? 0 : OPCOES;
        else if (muda == E_ETIQUETAS) { usar_mapa = para; repintar_rota(); if (!com_mapa()) mapa_aberto = 0; mostrar_etiquetas(); salvar(); }
        else if (config == OPCOES && PtInRect(&o2, p)) { if (pode_atualizar()) baixar_precos(tela); }
        else if (muda == E_MOEDA) { filtro *= taxa(moeda); moeda = para; filtro /= taxa(moeda); filtro_mudou(); } // converte o filtro junto
        else if (!passo_i) { mudar_filtro(passo_m); filtro_mudou(); }
        else if (passo_i > 0) { mudar_passo(passo_i, passo_m); if (passo_i == 2) corda_lida = 2; if (passo_i == 3) area_lida = 2; rota_velha = 1; salvar(); } // à mão vale mais que a leitura
        else if (muda == E_ROTA) { modo_rota = ROTA_OPTIMAL + para; rota_velha = 1; salvar(); }
        else if (muda == E_RUMORES) { usar_rumores = para; ajustar_rumores(h); salvar(); }
        else if (muda == E_RUNAS) { com_icone = para; mostrar_etiquetas(); salvar(); }
        else if (painel_a_vista && !refugio() && !parado() && PtInRect(&z, p)) { zerar(); for (int j = 0; j < n_mapa; j++) mapa[j].info.n = mapa[j].op.n = 0; for (int j = 0; j < n_seguidas; j++) seguida[j].lista.n = 0; apagar_rota(); }
        else {
            int r[N_RUNAS], n = painel_a_vista ? n_chips(r) : 0;
            for (int i = 0; config == OPCOES && i < 4; i++) { RECT q = botao_aba(i); if (PtInRect(&q, p)) aba = i; }
            for (int i = 0; i < n; i++) { if (PtInRect(&chip[i], p)) { alternar(r[i]); break; } }
            if (config == RUNAS) for (int c = 0; c < N_CATEGORIAS; c++) for (int i = 0; i < tam[c]; i++) {
                RECT q = runa_config(c, i);
                if (PtInRect(&q, p)) { pega = lista[c][i]; pega_em = p; solta_c = -1; SetCapture(h); }
            }
        }
        if (aberto) avaliar();
        atualizar();
        return 0;
    }
    case WM_MOUSEMOVE: {
        if (h != tela || pega < 0) return 0;
        int c = -1, i = 0;
        if (abs(p.x - pega_em.x) + abs(p.y - pega_em.y) < pp(8) || !onde_solta(p, &c, &i)) c = -1;
        else { int fim = tam[c] - (regras.categoria[pega] == c); if (i > fim) i = fim; } // como em mover(): ela sai e depois entra
        if (c != solta_c || (c >= 0 && i != solta_i)) { solta_c = c; solta_i = i; InvalidateRect(h, NULL, FALSE); }
        return 0;
    }
    case WM_CAPTURECHANGED:
        if (h == tela && pega >= 0 && (HWND)l != h) { pega = solta_c = -1; InvalidateRect(h, NULL, FALSE); } // perdi o mouse no meio do arrasto
        return 0;
    case WM_LBUTTONUP: {
        if (pega < 0) return 0;
        int r = pega, c, i; pega = solta_c = -1; // antes do ReleaseCapture, que avisa na hora
        ReleaseCapture();
        if (abs(p.x - pega_em.x) + abs(p.y - pega_em.y) < pp(8)) alternar(r);
        else if (onde_solta(p, &c, &i)) mover(r, c, i);
        if (aberto) avaliar();
        atualizar();
        return 0;
    }
    case M_ROTA: receber_rota((Resultado *)l); return 0;
    case M_PRECOS:
        falhou = !l; baixando = 0; if (!l) reg_erro(30, "price download failed");
        if (l) { precos = *(Precos *)l; free((void *)l); aplicar_filtro(); repintar_rota(); }
        if (aberto) avaliar();
        InvalidateRect(tela, NULL, FALSE); InvalidateRect(avisos, NULL, FALSE);
        return 0;
    case M_VERSAO: {
        Release *r = (Release *)l; atu_ocupado = 0;
        if (r) { atu_release = *r; free(r); atualizacao = HA_VERSAO_NOVA; swprintf(versao_nova, 24, L"%d.%d.%d", atu_release.v[0], atu_release.v[1], atu_release.v[2]); }
        else atualizacao = (int)w == 0 ? NA_MAIS_NOVA : NAO_VERIFICOU;
        atualizar();
        return 0;
    }
    case M_BAIXOU:
        if (splash && w && !atu_desistiu) ab_mostrar(T(L"Aplicando atualização", L"Applying update"), .7f);
        instalar_versao(h, (int)w); if (IsWindow(h)) atualizar(); return 0;
    case M_BANDEJA:
        if (l == WM_RBUTTONUP) { menu_bandeja(h); return 0; }
        if (l != WM_LBUTTONUP) return 0;
        if (escondido()) { detonado = 0; ajustar_ritmo(h); } // só volta; as listas abrem no clique seguinte
        else { viu_guia(); config = config ? 0 : RUNAS; }
        atualizar();
        return 0;
    case WM_DESTROY: if (h == tela) { salvar(); PostQuitMessage(0); } return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

#include "registro.h"

// Anota o que está sendo feito, para o registro de erros.
static LRESULT CALLBACK proc_marcado(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_ENDSESSION && w) reg_fechar(); // desligar ou sair do Windows não é erro
    DWORD antes = sessao->etapa;
    sessao->etapa = (DWORD)m << 16 | (m == WM_TIMER ? (DWORD)w & 0xffff : 0);
    sessao->segundos = (DWORD)((GetTickCount64() - reg_t0) / 1000);
    if (m == WM_TIMER && w == T_AREA) sessao->gdi = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    LRESULT r = proc(h, m, w, l);
    sessao->etapa = antes;
    return r;
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE ant, LPSTR cmd, int mostrar) {
    (void)ant; (void)cmd; (void)mostrar;
    HANDLE antiga = OpenMutexW(SYNCHRONIZE, FALSE, L"RunasExpedition"); // a versão com o nome antigo regravaria os arquivos soltos
    if (antiga) {
        CloseHandle(antiga);
        MessageBoxW(NULL, L"An older version is still running. Close it and start again.\n\nHá uma versão antiga do programa aberta. Feche-a e abra de novo.", L"ExpeditionOverlay", MB_ICONINFORMATION);
        return 0;
    }
    unico = CreateMutexW(NULL, FALSE, L"ExpeditionOverlay");
    if (GetLastError() == ERROR_ALREADY_EXISTS) return 0;
    SetProcessDPIAware();
    HDC d = GetDC(NULL); esc = GetDeviceCaps(d, LOGPIXELSX) / 96.f; ReleaseDC(NULL, d);
    onde_iniciar();
    preparar_pasta();
#ifdef VIGIA
    reg_iniciar(pasta_dados, "avx2");
#else
    reg_iniciar(pasta_dados, "basic");
#endif
    if (GetFileAttributesA(ini) == INVALID_FILE_ATTRIBUTES) WritePrivateProfileStringA("regras", "guia", "0", ini); // primeira vez: quem atualiza já tem o arquivo
    nomes_da_troca(); DeleteFileW(atu_novo); // download que não chegou a ser usado
    limpar_sobras(); // de uma troca feita com o programa aberto
    criar_fontes();
    migrar_idioma();
    char idioma[4]; GetPrivateProfileStringA("regras", "idioma", "en", idioma, sizeof idioma, ini); ingles = _stricmp(idioma, "pt") != 0;
    int x = (int)GetPrivateProfileIntA("janela", "x", GetSystemMetrics(SM_CXSCREEN) - px(LARG_CONF) - 20, ini), y = (int)GetPrivateProfileIntA("janela", "y", 60, ini);
    if (!MonitorFromPoint((POINT){x + 20, y + 10}, MONITOR_DEFAULTTONULL)) x = y = 60;
    lugar_janela = (POINT){x, y};
    abrindo = 1;
    ab_criar(inst);
    ab_mostrar(T(L"Iniciando o aplicativo", L"Starting the app"), .05f);
    mini_dc = CreateCompatibleDC(NULL);
    BITMAPINFO bi = {.bmiHeader = {sizeof(BITMAPINFOHEADER), MINI, -MINI * N_RUNAS, 1, 32, BI_RGB, 0, 0, 0, 0, 0}};
    void *bits; HBITMAP mb = CreateDIBSection(mini_dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (mb) { memcpy(bits, mini, sizeof mini); SelectObject(mini_dc, mb); }
    preparar_modelos();
    ab_mostrar(T(L"Carregando runas e configurações", L"Loading runes and settings"), .1f);
    carregar();
    if (!GetPrivateProfileIntA("regras", "guia", 1, ini)) config = GUIA; // até você fechar o guia
    alt_tela = GetSystemMetrics(SM_CYSCREEN); criar_fontes(); // agora com o tamanho de painel salvo
    WNDCLASSW c = {.lpfnWndProc = proc_marcado, .hInstance = inst, .lpszClassName = L"ExpeditionOverlay", .hCursor = LoadCursor(NULL, IDC_ARROW)};
    c.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    RegisterClassW(&c);
    DWORD ex = WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_LAYERED;
    avisos = CreateWindowExW(ex | WS_EX_TRANSPARENT, L"ExpeditionOverlay", L"ExpeditionOverlay avisos", WS_POPUP, 0, 0, 10, 10, NULL, NULL, inst, NULL);
    SetLayeredWindowAttributes(avisos, CHAVE, 0, LWA_COLORKEY);
    janela_rumor = CreateWindowExW(ex | WS_EX_TRANSPARENT, L"ExpeditionOverlay", L"ExpeditionOverlay rumores", WS_POPUP, 0, 0, 10, 10, NULL, NULL, inst, NULL);
    SetLayeredWindowAttributes(janela_rumor, CHAVE, 0, LWA_COLORKEY);
    for (int j = 0; j < MAX_MAPA; j++) {
        etiqueta[j] = CreateWindowExW(ex | WS_EX_TRANSPARENT, L"ExpeditionOverlay", L"ExpeditionOverlay mapa", WS_POPUP, 0, 0, 10, 10, NULL, NULL, inst, NULL);
        SetLayeredWindowAttributes(etiqueta[j], 0, 225, LWA_ALPHA);
    }
    janela_rota = CreateWindowExW(ex | WS_EX_TRANSPARENT, L"ExpeditionOverlay", L"ExpeditionOverlay rota", WS_POPUP, 0, 0, 10, 10, NULL, NULL, inst, NULL);
    tela = CreateWindowExW(ex, L"ExpeditionOverlay", L"ExpeditionOverlay", WS_POPUP, x, y, pp(largura()), pp(altura()), NULL, NULL, inst, NULL);
    opacidade();
    posicionar();
    atu_avisar_que_abriu(); // se esta é uma versão recém-baixada, a anterior pode fechar
    jogo = FindWindowW(NULL, L"Path of Exile 2"); // com o jogo aberto, a abertura não oferece instalar
    procurar_versao(tela); // em outra thread: sem internet, abre igual
    if (jogo) ler_area(); // antes de buscar: saber onde o jogador está
    if (precos_velhos() && pode_atualizar()) baixar_precos(tela); // já na abertura; depois, a cada 5 minutos pelo T_AREA
    if (!ab_rodar()) { reg_fechar(); return 0; }
    abrindo = 0;
    onde_por(0);
    sessao->etapa = 1; // parado depois da abertura ("idle" no registro)
    ic = (NOTIFYICONDATAW){.cbSize = sizeof ic, .hWnd = tela, .uID = 1, .uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP, .uCallbackMessage = M_BANDEJA,
                          .hIcon = LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0)};
    wcscpy(ic.szTip, T(L"ExpeditionOverlay: clique para mostrar ou abrir as Runas; botão direito para o menu", L"ExpeditionOverlay: click to show or open Runes, right-click for the menu"));
    if (sem_dados) { // um aviso no canto da tela, sem travar nada
        ic.uFlags |= NIF_INFO; ic.dwInfoFlags = NIIF_WARNING; wcscpy(ic.szInfoTitle, L"ExpeditionOverlay");
        wcscpy(ic.szInfo, T(L"Não consegui gravar na pasta de dados: as opções podem não ser salvas.", L"Cannot write to the data folder: settings may not be saved."));
    }
    Shell_NotifyIconW(NIM_ADD, &ic);
    ic.uFlags &= ~NIF_INFO; // o aviso é só uma vez
    SetTimer(tela, T_AREA, 1000, NULL);
    SendMessageW(tela, WM_TIMER, T_AREA, 0);
    for (MSG msg; GetMessageW(&msg, NULL, 0, 0) > 0;) DispatchMessageW(&msg);
    Shell_NotifyIconW(NIM_DELETE, &ic);
    reg_fechar();
    return 0;
}
