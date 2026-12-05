//-----------------------------------------------------------------------------
// MEKA PS5 - platform/sdl2/pal_video.h
// Camada de plataforma (PAL) de video, backend SDL2.
// Substitui o display/blit do Allegro no caminho do player.
//-----------------------------------------------------------------------------
#ifndef PAL_VIDEO_H
#define PAL_VIDEO_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Formato do framebuffer do emulador entregue ao present.
// RGB565 (16-bit) casa com o screenbuffer u16 do Meka.
typedef enum {
    PAL_PIXFMT_RGB565 = 0,
    PAL_PIXFMT_ARGB8888
} PAL_PixelFormat;

// Cria janela + renderer. No PS5 abre em fullscreen 1920x1080.
// win_w/win_h: tamanho desejado da janela no host (ignorado em fullscreen).
// Retorna 0 em sucesso, !=0 em erro.
int  PAL_VideoInit(int win_w, int win_h, const char* title);

// (Re)dimensiona a textura de origem para a resolucao emulada corrente.
// Chamar quando a resolucao do emulado muda (SMS 256x192, GG 160x144, etc.).
int  PAL_VideoSetSourceSize(int emu_w, int emu_h, PAL_PixelFormat fmt);

// Envia um frame: pixels do framebuffer do emulador.
// pitch_bytes = bytes por linha no buffer de origem.
// Faz upload para a textura, escala preservando aspecto e apresenta (flip).
void PAL_VideoPresent(const void* pixels, int emu_w, int emu_h, int pitch_bytes);

// Limpa a tela (ex.: bordas) para a cor RGB dada.
void PAL_VideoClear(uint8_t r, uint8_t g, uint8_t b);

// Libera recursos.
void PAL_VideoShutdown(void);

// Acesso ao renderer/window para os outros PAL (ex.: eventos).
void* PAL_VideoGetWindow(void);

// Tamanho atual de saida (pixels). No PS5 ~1920x1080.
void PAL_VideoGetOutputSize(int* out_w, int* out_h);

#ifdef __cplusplus
}
#endif

#endif // PAL_VIDEO_H
