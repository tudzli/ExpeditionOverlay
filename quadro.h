// Foto da tela pela placa de vídeo (duplicação de tela do Windows, DXGI), em dois passos: pedir() manda copiar e volta na hora;
// uns 16 ms depois ler() abre a cópia pronta. Esperar a cópia no mesmo passo custa mais processador que o BitBlt.
// Só olha a imagem que o Windows já montou, como o BitBlt; não toca no jogo. Qualquer falha devolve 0 e quem chama usa o BitBlt.
#define COBJMACROS
#include <d3d11.h>
#include <dxgi1_3.h>
static struct {
    ID3D11Device *dev; ID3D11DeviceContext *ctx; IDXGIOutput1 *saida; IDXGIOutputDuplication *dup; ID3D11Texture2D *copia;
    HMONITOR monitor; RECT area, vista; // o monitor, em coordenadas da tela: como a placa de vídeo diz e como o Windows dizia ao abrir
    DWORD volta; int tem, pedido, pretas; // volta = depois de uma falha, quando tentar de novo; tem = a cópia já tem uma foto
    LARGE_INTEGER hora, hora_pedido;
    unsigned numero; // conta as fotos lidas
    const uint8_t *px; int passo; // só entre ler() e fechar()
} qd;
#define SOLTAR(p) do { if (p) ((IUnknown *)(p))->lpVtbl->Release((IUnknown *)(p)); (p) = NULL; } while (0)

static void quadro_fechar(void) { if (qd.px) ID3D11DeviceContext_Unmap(qd.ctx, (ID3D11Resource *)qd.copia, 0); qd.px = NULL; }
static void quadro_parar(void) { quadro_fechar(); SOLTAR(qd.dup); qd.tem = qd.pedido = 0; } // o Windows para de copiar a tela
// Antes de fechar a placa, pede que ela devolva o que guardou: sem isto ficam uns 9 MB presos no programa (medido).
static void quadro_devolver(void) {
    IDXGIDevice3 *d = NULL;
    if (!qd.ctx) return;
    ID3D11DeviceContext_ClearState(qd.ctx); ID3D11DeviceContext_Flush(qd.ctx);
    if (SUCCEEDED(ID3D11Device_QueryInterface(qd.dev, &IID_IDXGIDevice3, (void **)&d))) { IDXGIDevice3_Trim(d); SOLTAR(d); ID3D11DeviceContext_Flush(qd.ctx); }
}
static void quadro_soltar(void) { quadro_parar(); SOLTAR(qd.copia); quadro_devolver(); SOLTAR(qd.saida); SOLTAR(qd.ctx); SOLTAR(qd.dev); qd.monitor = NULL; qd.volta = 0; qd.pretas = 0; }
static int quadro_falhou(DWORD espera) { quadro_soltar(); qd.volta = GetTickCount() + espera; if (!qd.volta) qd.volta = 1; return 0; }

static int quadro_abrir(HMONITOR m) { ONDE(240);
    MONITORINFO i_ = {.cbSize = sizeof i_};
    if (!GetMonitorInfoW(m, &i_)) return 0;
    if (qd.monitor && (qd.monitor != m || !EqualRect(&i_.rcMonitor, &qd.vista))) quadro_soltar(); // outro monitor, ou este mudou de tamanho ou de lugar
    if (qd.dup) return 1;
    if (qd.volta && (int)(GetTickCount() - qd.volta) < 0) return 0;
    if (!qd.dev) { // a placa que está ligada ao monitor do jogo
        IDXGIFactory1 *f = NULL; IDXGIAdapter1 *a = NULL; IDXGIOutput *o = NULL;
        if (FAILED(CreateDXGIFactory1(&IID_IDXGIFactory1, (void **)&f))) return quadro_falhou(60000);
        for (UINT i = 0; !qd.dev && IDXGIFactory1_EnumAdapters1(f, i, &a) == S_OK; i++) {
            for (UINT j = 0; !qd.dev && IDXGIAdapter1_EnumOutputs(a, j, &o) == S_OK; j++) {
                DXGI_OUTPUT_DESC d;
                if (SUCCEEDED(IDXGIOutput_GetDesc(o, &d)) && d.Monitor == m && d.Rotation <= DXGI_MODE_ROTATION_IDENTITY && SUCCEEDED(IDXGIOutput_QueryInterface(o, &IID_IDXGIOutput1, (void **)&qd.saida))) {
                    qd.area = d.DesktopCoordinates; qd.vista = i_.rcMonitor; qd.monitor = m;
                    if (FAILED(D3D11CreateDevice((IDXGIAdapter *)a, D3D_DRIVER_TYPE_UNKNOWN, NULL, D3D11_CREATE_DEVICE_SINGLETHREADED, NULL, 0, D3D11_SDK_VERSION, &qd.dev, NULL, &qd.ctx))) SOLTAR(qd.saida);
                }
                SOLTAR(o);
            }
            SOLTAR(a);
        }
        SOLTAR(f);
        if (!qd.dev) return quadro_falhou(60000);
    }
    if (FAILED(IDXGIOutput1_DuplicateOutput(qd.saida, (IUnknown *)qd.dev, &qd.dup))) return quadro_falhou(5000);
    DXGI_OUTDUPL_DESC d; IDXGIOutputDuplication_GetDesc(qd.dup, &d);
    int w = qd.area.right - qd.area.left, h = qd.area.bottom - qd.area.top;
    if (d.ModeDesc.Format != DXGI_FORMAT_B8G8R8A8_UNORM || (int)d.ModeDesc.Width != w || (int)d.ModeDesc.Height != h) return quadro_falhou(60000);
    if (!qd.copia) {
        D3D11_TEXTURE2D_DESC t = {.Width = w, .Height = h, .MipLevels = 1, .ArraySize = 1, .Format = DXGI_FORMAT_B8G8R8A8_UNORM, .SampleDesc = {1, 0}, .Usage = D3D11_USAGE_STAGING, .CPUAccessFlags = D3D11_CPU_ACCESS_READ};
        if (FAILED(ID3D11Device_CreateTexture2D(qd.dev, &t, NULL, &qd.copia))) return quadro_falhou(60000);
    }
    qd.volta = 0;
    return 1;
}
// Primeiro passo. 1 = daqui a pouco dá para ler; tela parada também: a cópia de antes continua valendo.
static int quadro_pedir(HWND jogo_) {
    HMONITOR m = MonitorFromWindow(jogo_, MONITOR_DEFAULTTONULL);
    if (!m || !quadro_abrir(m)) return 0;
    quadro_fechar();
    DXGI_OUTDUPL_FRAME_INFO f; IDXGIResource *r = NULL; ID3D11Texture2D *t = NULL;
    QueryPerformanceCounter(&qd.hora_pedido);
    HRESULT e = IDXGIOutputDuplication_AcquireNextFrame(qd.dup, 0, &f, &r);
    if (e == DXGI_ERROR_WAIT_TIMEOUT) { qd.hora = qd.hora_pedido; return qd.pedido = 1; }
    if (FAILED(e)) return quadro_falhou(1000); // trocou de modo de tela, bloqueou o Windows...
    if ((!qd.tem || f.LastPresentTime.QuadPart) && SUCCEEDED(IDXGIResource_QueryInterface(r, &IID_ID3D11Texture2D, (void **)&t))) { // sem LastPresentTime só o mouse andou
        ID3D11DeviceContext_CopyResource(qd.ctx, (ID3D11Resource *)qd.copia, (ID3D11Resource *)t); ID3D11DeviceContext_Flush(qd.ctx);
        qd.tem = f.LastPresentTime.QuadPart != 0; // a primeira, sem imagem nova, pode vir vazia
        SOLTAR(t);
    }
    qd.hora = qd.hora_pedido;
    SOLTAR(r); IDXGIOutputDuplication_ReleaseFrame(qd.dup);
    return qd.pedido = 1;
}
// Segundo passo. 1 = qd.px vale até quadro_fechar(); 0 = ainda não há foto; -1 = não dá, use o BitBlt.
static int quadro_ler(void) {
    if (!qd.dup || !qd.pedido) return -1;
    qd.pedido = 0;
    if (!qd.tem) return 0;
    D3D11_MAPPED_SUBRESOURCE m;
    if (FAILED(ID3D11DeviceContext_Map(qd.ctx, (ID3D11Resource *)qd.copia, 0, D3D11_MAP_READ, 0, &m))) { quadro_falhou(5000); return -1; }
    qd.px = m.pData; qd.passo = m.RowPitch;
    int w = qd.area.right - qd.area.left, h = qd.area.bottom - qd.area.top, luz = 0; // tela protegida ou modo sem suporte: tudo preto
    for (int j = 1; j < 16; j++) for (int i = 1; i < 16; i++) { const uint8_t *p = qd.px + (size_t)(h * j / 16) * qd.passo + w * i / 16 * 4; luz |= p[0] | p[1] | p[2]; }
    if (luz) { qd.pretas = 0; if (!++qd.numero) qd.numero = 1; return 1; }
    quadro_fechar();
    if (++qd.pretas > 20) { quadro_falhou(30000); return -1; }
    return 0;
}
// O jogo dentro da foto; 0 = fora do monitor.
static int quadro_do_jogo(HWND jogo_, Imagem *im) { ONDE(230);
    RECT c; POINT o = {0, 0};
    if (!qd.px || !GetClientRect(jogo_, &c) || !ClientToScreen(jogo_, &o)) return 0;
    if (o.x < qd.area.left || o.y < qd.area.top || o.x + c.right > qd.area.right || o.y + c.bottom > qd.area.bottom) return 0;
    *im = (Imagem){(uint8_t *)qd.px + (size_t)(o.y - qd.area.top) * qd.passo + (o.x - qd.area.left) * 4, c.right, c.bottom, qd.passo};
    return 1;
}
