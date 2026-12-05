//-----------------------------------------------------------------------------
// MEKA PS5 - platform/sdl2/video_sdl2.h
// Prototipos dos helpers do backend de video SDL2 (so sob MEKA_SDL2).
// Chamados pelos corpos #ifdef MEKA_SDL2 de video.cpp / blit.cpp.
//-----------------------------------------------------------------------------
#ifndef VIDEO_SDL2_H
#define VIDEO_SDL2_H

void VideoSDL2_EnsureDisplay();   // cria janela/renderer (idempotente)
void VideoSDL2_ShutdownDisplay(); // libera janela/renderer
// Envia a area visivel do screenbuffer (u16) ao PAL.
// (src_x,src_y) origem e (src_w,src_h) tamanho dentro do screenbuffer.
void VideoSDL2_Present(int src_x, int src_y, int src_w, int src_h);
void VideoSDL2_UpdateEvents();    // bombeia eventos SDL (quit)

#endif // VIDEO_SDL2_H
