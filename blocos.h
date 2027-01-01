// Códigos de bloco (Mnnn): em que parte o programa estava. A centena é o módulo. Um número publicado nunca muda de sentido.
// Vaga por linha de execução: 0 principal, 1 rota, 2 rede. A vaga fica na memória de session.dat e sobrevive a um fim forçado.
static DWORD blocos_solto[3]; static volatile DWORD *blocos = blocos_solto;
static DWORD onde_tls = TLS_OUT_OF_INDEXES, onde_principal;
static void onde_iniciar(void) { onde_tls = TlsAlloc(); onde_principal = GetCurrentThreadId(); }
static int onde_atual(void) { return onde_tls == TLS_OUT_OF_INDEXES ? 0 : (int)(INT_PTR)TlsGetValue(onde_tls); }
static int onde_por(int c) { // devolve o de antes; não mexe no GetLastError de quem chamou
    DWORD erro = GetLastError(); int antes = onde_atual();
    if (onde_tls != TLS_OUT_OF_INDEXES) {
        TlsSetValue(onde_tls, (void *)(INT_PTR)c);
        blocos[GetCurrentThreadId() == onde_principal ? 0 : (c ? c : antes) / 100 == 5 ? 1 : 2] = (DWORD)c;
    }
    SetLastError(erro);
    return antes;
}
static void onde_sair(int *antes) { onde_por(*antes); }
#define ONDE(c) __attribute__((cleanup(onde_sair))) int onde_antes = onde_por(c) // volta sozinho em qualquer saída
static const char *onde_nome(int c) {
    switch (c) {
    case 100: return "startup";          case 110: return "splash screen";   case 120: return "data folder";
    case 130: return "loading settings"; case 140: return "saving settings";
    case 150: return "defender check";
    case 210: return "screen capture";   case 220: return "partial capture"; case 230: return "GPU capture";   case 240: return "GPU capture setup";
    case 310: return "panel reading";    case 320: return "following bars";  case 330: return "linking panel"; case 340: return "rumors reading";
    case 350: return "atlas reading";    case 360: return "range measure";
    case 410: return "map reading";      case 420: return "following map";   case 430: return "island outline"; case 440: return "linking map"; case 450: return "covered icons";
    case 510: return "route solver";     case 520: return "route request";   case 530: return "route result";
    case 610: return "drawing panel";    case 620: return "drawing hints";   case 630: return "drawing labels"; case 640: return "drawing rumors"; case 650: return "drawing splash";
    case 710: return "reading Client.txt"; case 720: return "loading prices";
    case 810: return "price download";   case 820: return "update check";    case 830: return "update download"; case 840: return "update install";
    case 910: return "tray menu";        case 920: return "tray command";
    }
    return "idle";
}
