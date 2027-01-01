// O vigia: na ilha, uma foto da placa de vídeo a cada "watcher" ms (100) serve a tudo: seguir as barras, ver o painel abrir, ver
// barra nova e as leituras completas. As regras de leitura são as de sempre; o vigia só as chama mais cedo.
// Sem a foto da placa de vídeo ele se desliga e os timers de antes assumem.
static int vigiando, pede_leitura, pede_deton; // vigiando = o T_VIGIA está ligado e a foto funciona
static int vigia_painel; // 1 = vi o painel abrir e falta a segunda leitura
static DWORD vigia_calma; // depois de um alarme falso, espera antes de outro

static int quer_vigia(void) { return na_ilha && !escondido() && IsWindow(jogo) && GetForegroundWindow() == jogo; }
static void vigia_parar(HWND h) { KillTimer(h, T_VIGIA); KillTimer(h, T_FOTO); vigiando = pede_leitura = pede_deton = vigia_painel = so_painel = 0; quadro_parar(); }
static void ajustar_vigia(HWND h) {
    if (!quer_vigia()) { if (vigiando) vigia_parar(h); if (!na_ilha || escondido()) { quadro_soltar(); contorno_aprender(NULL, NULL, 0, 0, 0, NULL, 0, NULL); } return; }
    if (vigiando || !quadro_pedir(jogo)) return;
    vigiando = SetTimer(h, T_VIGIA, watcher, NULL) != 0;
    if (vigiando) SetTimer(h, T_FOTO, 16, NULL);
}
static void vigia_pedir(HWND h) {
    if (!quer_vigia() || !quadro_pedir(jogo)) { vigia_parar(h); return; } // as leituras voltam aos timers de antes; o T_AREA tenta de novo
    SetTimer(h, T_FOTO, 16, NULL); // o tempo de a placa de vídeo terminar a cópia
}
static void vigia_leitura(HWND h, int do_ler) { // o T_LER e o T_JA só deixam o pedido
    if (do_ler) {
        pede_deton = 1;
        if (painel.lado && !aberto && vez % 3 && !quer_completa) { vez++; return; } // só veria o painel abrir, e isso o vigia já faz
        pede_leitura = 1;
    } else { pede_leitura = 1; if (!qd.pedido) vigia_pedir(h); }
}
static void vigia_olhar(HWND h) {
    if (!vigiando) return;
    int ok = quadro_ler(), era = aberto; unsigned tinha = mudancas; Imagem im; RECT c;
    if (ok < 0 || (ok && !quadro_do_jogo(jogo, &im))) { vigia_parar(h); return; }
    if (!ok) return; // tela preta (carregando) ou ainda sem foto
    if (im.h < 600) { quadro_fechar(); return; }
    GetClientRect(jogo, &c);
    int leu = 0, igual = im.h == foto_h && foto_w >= im.w; // já houve uma leitura completa neste tamanho
    int completa = pede_leitura && !vigia_painel && (vez % 3 == 0 || quer_completa), depois = 0; // a completa já lê as barras: a mesma foto não pode contar duas vezes
    if (igual && n_seguidas && !completa) { seguir(); leu = 1; }
    if (igual && !pede_leitura && painel.lado && !aberto) {
        Imagem e = im; Painel p = painel; int l = (int)(painel.x0 + painel.lado * 4);
        if (l < e.w) e.w = l;
        if (ler(&e, foto_h, 0, &p)) vigia_painel = pede_leitura = 1;
    }
    static unsigned par;
    if (igual && !pede_leitura && par++ % 2 && (int)(GetTickCount() - vigia_calma) >= 0) {
        float x[MAX_BARRAS], y[MAX_BARRAS];
        for (int i = 0; i < n_seguidas; i++) { x[i] = meio(&seguida[i].lida); y[i] = (float)seguida[i].lida.y; }
        if (barra_nova(&im, (float)foto_h, x, y, n_seguidas)) {
            Barra b[MAX_BARRAS]; int antes = n_seguidas, n = ler_barras(&im, (float)foto_h, b, MAX_BARRAS);
            acompanhar(b, n, 1); leu = 1;
            if (n_seguidas > antes) quer_completa = depois = 1; // na próxima foto: o ícone dela no mapa também pode ser novo
            else vigia_calma = GetTickCount() + 600; // cortada na borda ou meio tapada: a leitura completa cuida
        }
    }
    if (leu && n_mapa && com_mapa()) { ligar_mapa(c.right); mostrar_etiquetas(); }
    if (leu && mudancas != tinha) { if (aberto) { ligar_painel(); avaliar(); } atualizar(); }
    if (pede_leitura) {
        pede_leitura = 0; tinha = mudancas;
        so_painel = vigia_painel; vigia_painel = 0;
        olhar();
        if (so_painel && quer_ja) vigia_painel = !aberto; // a segunda leitura também só olha o painel
        so_painel = 0;
        depois_de_olhar(h, era, tinha);
    } else if (n_seguidas && !seguindo) seguindo = SetTimer(h, T_SEGUIR, watcher, NULL) != 0;
    pede_leitura |= depois;
    if (pede_deton) { pede_deton = 0; vigiar_detonacao(h); }
    quadro_fechar();
}
