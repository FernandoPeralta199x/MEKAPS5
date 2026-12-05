//-----------------------------------------------------------------------------
// MEKA PS5 - platform/sdl2/video_sdl2.cpp
// Backend de video nativo (SDL2) para o caminho do player.
// Expoe helpers chamados pelos corpos #ifdef MEKA_SDL2 de video.cpp / blit.cpp.
// So compila sob -DMEKA_SDL2.
//-----------------------------------------------------------------------------
#ifdef MEKA_SDL2

#include "shared.h"
#include "blit.h"
#include "video.h"
#include "fskipper.h"
#include "platform/sdl2/pal_video.h"
#include "palette.h"

#include <SDL.h>

//-----------------------------------------------------------------------------
// Estado
//-----------------------------------------------------------------------------
static bool s_display_ready = false;

//-----------------------------------------------------------------------------
// Garante que a janela/renderer do PAL existe. Idempotente.
// No PS5 abre fullscreen 1080p; no host, janela ampliada.
//-----------------------------------------------------------------------------
void VideoSDL2_EnsureDisplay()
{
    if (s_display_ready)
        return;
    if (PAL_VideoInit(0, 0, "MEKA PS5") == 0)
        s_display_ready = true;
}

void VideoSDL2_ShutdownDisplay()
{
    if (!s_display_ready)
        return;
    PAL_VideoShutdown();
    s_display_ready = false;
}

//-----------------------------------------------------------------------------
// Present: envia a regiao visivel do screenbuffer (u16/RGB565) ao PAL.
// A regiao e definida por g_blit (preenchido por Blit_Fullscreen_UpdateBounds):
//   origem (src_pos_x, src_pos_y), tamanho (src_size_x, src_size_y).
//-----------------------------------------------------------------------------
void VideoSDL2_Present(int src_x, int src_y, int src_w, int src_h)
{
    if (!s_display_ready || screenbuffer == NULL)
        return;
    if (src_w <= 0 || src_h <= 0)
        return;

    t_fb* fb = screenbuffer; // t_fb* via compat typedef

    // Ponteiro para o canto superior-esquerdo da area visivel.
    const uint8_t* base = (const uint8_t*)fb->data
                        + (size_t)src_y * fb->pitch
                        + (size_t)src_x * sizeof(uint16_t);

    PAL_VideoPresent(base, src_w, src_h, fb->pitch);
}

//-----------------------------------------------------------------------------
// Eventos: bombeia a fila do SDL. Fecha o emulador no pedido de quit.
//-----------------------------------------------------------------------------
void VideoSDL2_UpdateEvents()
{
    SDL_Event ev;
    while (SDL_PollEvent(&ev))
    {
        switch (ev.type)
        {
        case SDL_QUIT:
            if (!(g_env.state == MEKA_STATE_INIT || g_env.state == MEKA_STATE_SHUTDOWN))
                opt.Force_Quit = TRUE;
            break;
        default:
            break;
        }
    }
}

// Preenche um retangulo [x1,x2) x [y1,y2) na regiao RGB565 com 'color'.
// Substitui o alx_locked_draw_filled_rectangle do allegro4to5 (sempre 16 bits aqui).
void alx_locked_draw_filled_rectangle(ALLEGRO_LOCKED_REGION* dst_region,
                                      int x1, int y1, int x2, int y2, ALLEGRO_COLOR color)
{
    if (!dst_region || !dst_region->data)
        return;
    const u16 host = (u16)Palette_MakeHostColor(ALLEGRO_PIXEL_FORMAT_RGB_565, color);
    const int dst_pitch = dst_region->pitch >> 1; // pixels por linha
    u16* line = (u16*)dst_region->data + ((size_t)y1 * dst_pitch + x1);
    const int w = x2 - x1;
    for (int y = y1; y != y2; y++, line += dst_pitch)
        for (int x = 0; x < w; x++)
            line[x] = host;
}

#endif // MEKA_SDL2
