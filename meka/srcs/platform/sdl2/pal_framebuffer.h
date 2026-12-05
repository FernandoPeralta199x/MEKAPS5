//-----------------------------------------------------------------------------
// MEKA PS5 - platform/sdl2/pal_framebuffer.h
// Framebuffer nativo (sem Allegro): o VDP renderiza aqui, o PAL de video apresenta.
//
// Substitui o ALLEGRO_BITMAP do screenbuffer por um buffer u16 (RGB565) cru em
// memoria da CPU. "Travar" (lock) so devolve ponteiro+pitch; "destravar" e no-op.
//-----------------------------------------------------------------------------
#ifndef PAL_FRAMEBUFFER_H
#define PAL_FRAMEBUFFER_H

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// Framebuffer do emulador. Pixels u16 (RGB565), 'pitch' em BYTES.
struct t_fb
{
    uint16_t* data;     // buffer de pixels
    int       w;        // largura alocada (pixels)
    int       h;        // altura alocada (pixels)
    int       pitch;    // bytes por linha (= w * 2)
};

// Equivalente ao ALLEGRO_LOCKED_REGION: so precisamos de data + pitch.
// (confirmado: o codigo do Meka so usa ->data e ->pitch)
struct t_fb_locked
{
    void* data;         // == fb->data
    int   pitch;        // == fb->pitch (bytes)
    int   pixel_size;   // bytes por pixel (2)
};

// Cria/destroi um framebuffer.
static inline t_fb* FB_Create(int w, int h)
{
    t_fb* fb = (t_fb*)calloc(1, sizeof(t_fb));
    if (!fb) return NULL;
    fb->w = w;
    fb->h = h;
    fb->pitch = w * (int)sizeof(uint16_t);
    fb->data = (uint16_t*)calloc((size_t)w * (size_t)h, sizeof(uint16_t));
    if (!fb->data) { free(fb); return NULL; }
    return fb;
}

static inline void FB_Destroy(t_fb* fb)
{
    if (!fb) return;
    free(fb->data);
    free(fb);
}

// "Trava": preenche a regiao com ponteiro/pitch. Sem copia, sem GPU.
static inline void FB_Lock(t_fb* fb, t_fb_locked* out)
{
    out->data = fb->data;
    out->pitch = fb->pitch;
    out->pixel_size = (int)sizeof(uint16_t);
}

// Limpa o framebuffer inteiro com um valor de pixel u16 (RGB565). 0 = preto.
static inline void FB_Clear(t_fb* fb, uint16_t pixel)
{
    if (!fb || !fb->data) return;
    if (pixel == 0)
        memset(fb->data, 0, (size_t)fb->h * (size_t)fb->pitch);
    else
        for (size_t i = 0, n = (size_t)fb->w * (size_t)fb->h; i < n; i++)
            fb->data[i] = pixel;
}

// Copia o conteudo de src para dst (mesmas dimensoes).
static inline void FB_Copy(t_fb* dst, const t_fb* src)
{
    if (!dst || !src) return;
    const int h = (dst->h < src->h) ? dst->h : src->h;
    const int pitch = (dst->pitch < src->pitch) ? dst->pitch : src->pitch;
    for (int y = 0; y < h; y++)
        memcpy((uint8_t*)dst->data + (size_t)y * dst->pitch,
               (uint8_t*)src->data + (size_t)y * src->pitch,
               (size_t)pitch);
}

#endif // PAL_FRAMEBUFFER_H
