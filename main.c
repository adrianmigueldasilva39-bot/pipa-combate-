#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <malloc.h>
#include <io/pad.h>
#include <sysutil/sysutil.h>
#include <sysutil/video.h>
#include <rsx/gcm_sys.h>
#include <rsx/rsx.h>

#define HOST_SIZE (32 * 1024 * 1024)

static int rodando = 1;
static gcmContextData *contexto;
static u32 *buffer[2];
static u32 largura, altura;
static u32 bufferAtual = 1;

static padData segurado[2];
static padData controle[2];
static int conectado[2] = {0, 0};
static int p2Robo = 1;

static void eventoSistema(u64 status, u64 param, void *usrdata) {
    (void)param;
    (void)usrdata;
    if (status == SYSUTIL_EXIT_GAME) rodando = 0;
}

static void lerControles(void) {
    padInfo info;
    ioPadGetInfo(&info);
    for (int i = 0; i < 2; i++) {
        padData tmp;
        memset(&tmp, 0, sizeof(tmp));
        if (info.status[i] && ioPadGetData(i, &tmp) == 0) {
            conectado[i] = 1;
            if (tmp.len > 0) segurado[i] = tmp;
            controle[i] = segurado[i];
        } else {
            conectado[i] = 0;
            memset(&segurado[i], 0, sizeof(segurado[i]));
            memset(&controle[i], 0, sizeof(controle[i]));
        }
    }
    p2Robo = !conectado[1];
}

static int iniciarVideo(void) {
    void *host = memalign(1024 * 1024, HOST_SIZE);
    if (!host) return 0;
    rsxInit(&contexto, 0x10000, HOST_SIZE, host);

    videoState estado;
    videoGetState(0, 0, &estado);
    videoResolution resolucao;
    videoGetResolution(estado.displayMode.resolution, &resolucao);
    largura = resolucao.width;
    altura = resolucao.height;

    gcmSetFlipMode(GCM_FLIP_VSYNC);
    for (int i = 0; i < 2; i++) {
        u32 offset;
        buffer[i] = (u32 *)rsxMemalign(64, largura * altura * 4);
        if (!buffer[i]) return 0;
        rsxAddressToOffset(buffer[i], &offset);
        rsxSetDisplayBuffer(contexto, i, offset, largura * 4, largura, altura);
    }
    gcmResetFlipStatus();
    rsxSetFlip(contexto, 0);
    rsxFlushBuffer(contexto);
    while (gcmGetFlipStatus() != 0) usleep(200);
    gcmResetFlipStatus();
    return 1;
}

static void mostrar(void) {
    rsxSetFlip(contexto, bufferAtual);
    rsxFlushBuffer(contexto);
    while (gcmGetFlipStatus() != 0) usleep(200);
    gcmResetFlipStatus();
    bufferAtual ^= 1;
}

/* coordenadas virtuais 1280x720, escala pra resolucao da TV */
static void retangulo(int x, int y, int w, int h, u32 cor) {
    int x1 = x * (int)largura / 1280;
    int y1 = y * (int)altura / 720;
    int x2 = (x + w) * (int)largura / 1280;
    int y2 = (y + h) * (int)altura / 720;
    if (x1 < 0) x1 = 0;
    if (y1 < 0) y1 = 0;
    if (x2 > (int)largura) x2 = largura;
    if (y2 > (int)altura) y2 = altura;
    for (int yy = y1; yy < y2; yy++)
        for (int xx = x1; xx < x2; xx++)
            buffer[bufferAtual][yy * largura + xx] = cor;
}

static void circulo(int cx, int cy, int r, u32 cor) {
    for (int y = cy - r; y <= cy + r; y++) {
        int dy = y - cy;
        for (int x = cx - r; x <= cx + r; x++) {
            int dx = x - cx;
            if (dx * dx + dy * dy <= r * r)
                retangulo(x, y, 1, 1, cor);
        }
    }
}

static void desenhar(void) {
    retangulo(0, 0, 1280, 720, 0xff101820);
    retangulo(90, 110, 1100, 500, 0xff6d3b16);
    retangulo(130, 150, 1020, 420, 0xff0b7a3e);

    circulo(130, 150, 26, 0xff050505);
    circulo(640, 150, 26, 0xff050505);
    circulo(1150, 150, 26, 0xff050505);
    circulo(130, 570, 26, 0xff050505);
    circulo(640, 570, 26, 0xff050505);
    circulo(1150, 570, 26, 0xff050505);

    circulo(340, 360, 17, 0xfff5f5f5);
    circulo(880, 360, 17, 0xff151515);
    circulo(912, 342, 17, 0xfff2c230);
    circulo(912, 378, 17, 0xff2456c8);
    circulo(944, 324, 17, 0xffd23b2e);
    circulo(944, 360, 17, 0xff7a2ea0);
    circulo(944, 396, 17, 0xfff07d18);

    retangulo(90, 40, 34, 34, conectado[0] ? 0xff35e065 : 0xffe03535);
    retangulo(1156, 40, 34, 34, p2Robo ? 0xffffd740 : 0xff35e065);

    mostrar();
}

int main(void) {
    if (!iniciarVideo()) return 1;
    ioPadInit(7);
    sysUtilRegisterCallback(SYSUTIL_EVENT_SLOT0, eventoSistema, NULL);
    memset(segurado, 0, sizeof(segurado));
    memset(controle, 0, sizeof(controle));

    while (rodando) {
        sysUtilCheckCallback();
        lerControles();
        desenhar();
    }

    ioPadEnd();
    return 0;
}