//-----------------------------------------------------------------------------
// MEKA PS5 - platform/sdl2/pal_video.cpp
// Backend de video do player.
//
//  * No PS5 (__PS5__): apresentacao NATIVA via sceVideoOut + direct memory,
//    SEM o renderer do SDL. Motivo (confirmado por log em runtime): o backend
//    de framebuffer do SDL (PacBrew) falha num titulo FSELF nativo
//    -- SDL_GetWindowSurface retorna "Out of memory" e o renderer de software
//    nao e criado -> tela preta. O caminho validado neste console e o mesmo do
//    app-raiz do boilerplate (src/demo_renderer.cpp): abrir o VideoOut, alocar
//    direct memory (WC/garlic), registrar 2 buffers 1920x1080 RGBA8 sRGB
//    (layout TILED) e dar flip. O emulador entrega RGB565; convertemos por
//    pixel e escrevemos no offset tiled.
//
//  * No host (dev): mantemos o caminho SDL (janela + renderer de software).
//
// Desenho comum: o emulador renderiza um framebuffer u16 (RGB565); aqui
// escalamos preservando o aspecto (letterbox/pillarbox) para a saida.
//-----------------------------------------------------------------------------
#include "pal_video.h"
#include "ps5_log.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

//=============================================================================
// Util comum: retangulo de destino preservando aspecto.
//=============================================================================
namespace {

struct PAL_Rect { int x, y, w, h; };

PAL_Rect FitPreserveAspect(int src_w, int src_h, int out_w, int out_h)
{
    PAL_Rect dst;
    if (src_w <= 0 || src_h <= 0 || out_w <= 0 || out_h <= 0)
    {
        dst.x = dst.y = 0; dst.w = out_w; dst.h = out_h;
        return dst;
    }

    int scale_x = out_w / src_w;
    int scale_y = out_h / src_h;
    int scale   = (scale_x < scale_y) ? scale_x : scale_y;

    int w, h;
    if (scale >= 1)
    {
        w = src_w * scale;
        h = src_h * scale;
    }
    else
    {
        float ar_src = (float)src_w / (float)src_h;
        float ar_out = (float)out_w / (float)out_h;
        if (ar_src > ar_out) { w = out_w;                 h = (int)(out_w / ar_src); }
        else                 { w = (int)(out_h * ar_src); h = out_h;                 }
    }

    dst.w = w;
    dst.h = h;
    dst.x = (out_w - w) / 2;
    dst.y = (out_h - h) / 2;
    return dst;
}

} // namespace


#ifdef __PS5__
//=============================================================================
//=============================================================================
//  Backend NATIVO PS5 (sceVideoOut) -- sem SDL.
//=============================================================================
//=============================================================================

extern "C" {
    size_t sceKernelGetDirectMemorySize(void);
    int sceKernelAllocateDirectMemory(int64_t search_start, int64_t search_end,
                                      size_t length, size_t alignment, int memory_type,
                                      int64_t* physical_address);
    int sceKernelMapDirectMemory(void** address, size_t length, int protection, int flags,
                                 int64_t physical_address, size_t alignment);
    int sceSystemServiceHideSplashScreen(void);
    int sceVideoOutOpen(int32_t user_id, int32_t bus_type, int32_t index, const void* param);
    int sceVideoOutSetFlipRate(int32_t handle, int32_t rate);
    int sceVideoOutSubmitFlip(int32_t handle, int32_t buffer_index,
                              uint32_t flip_mode, int64_t flip_argument);
    int sceVideoOutWaitVblank(int32_t handle);
}

namespace {

constexpr unsigned kFrameW = 1920;
constexpr unsigned kFrameH = 1080;
constexpr size_t   kFrameBytes = 0x1000000;        // 16 MiB por buffer (tiled)
constexpr size_t   kMemBytes   = kFrameBytes * 2;  // double buffer
constexpr size_t   kMemAlign   = 0x200000;
constexpr int      kMemTypeWcGarlic = 3;
constexpr int      kMapProt    = 0x33;
constexpr uint64_t kPixFmtRgba8Srgb = UINT64_C(0x8000000022000000);

struct VideoBuffer { void* data; void* metadata; void* reserved0; void* reserved1; };
struct VideoAttribute { uint8_t reserved[80]; };

extern "C" void sceVideoOutSetBufferAttribute2(VideoAttribute* attribute,
                                               uint64_t pixel_format, uint32_t tiling_mode,
                                               uint32_t width, uint32_t height, uint64_t option,
                                               uint32_t dcc_control, uint64_t dcc_clear_color);
extern "C" int sceVideoOutRegisterBuffers2(int32_t handle, int32_t set_index,
                                           int32_t buffer_index_start, VideoBuffer* buffers,
                                           int32_t buffer_count, VideoAttribute* attribute,
                                           int32_t category, void* option);

// Offset (em bytes) do pixel (x,y) no buffer TILED de display da PS5.
// Identico ao usado por src/demo_renderer.cpp (proven).
inline size_t tiled_byte_offset(unsigned x, unsigned y)
{
    const uint32_t offset = ((y << 4) & 0x70U) ^ ((y << 5) & 0xf00U) ^ ((y << 9) & 0x1000U) ^
                            ((y << 8) & 0x4000U) ^ ((x << 2) & 0xcU) ^ ((x << 5) & 0x380U) ^
                            ((x << 4) & 0x400U) ^ ((x << 6) & 0x800U) ^ ((x << 9) & 0xa000U);
    const uint32_t blocks_per_row = (kFrameW + 127U) >> 7;
    const uint32_t block_index = (y >> 7) * blocks_per_row + (x >> 7);
    return ((size_t)block_index << 16) + offset;
}

inline void flush_range(void* address, size_t length)
{
    uint8_t* at = (uint8_t*)address;
    const uint8_t* end = at + length;
    for (; at < end; at += 64)
        __asm__ volatile("clflush (%0)" : : "r"(at) : "memory");
    __asm__ volatile("mfence" ::: "memory");
}

// RGB565 -> RGBA8 no formato esperado (u32 = 0xAABBGGRR; bytes R,G,B,A).
inline uint32_t rgb565_to_rgba8(uint16_t p)
{
    uint32_t r5 = (p >> 11) & 0x1F;
    uint32_t g6 = (p >> 5)  & 0x3F;
    uint32_t b5 =  p        & 0x1F;
    uint32_t r = (r5 << 3) | (r5 >> 2);
    uint32_t g = (g6 << 2) | (g6 >> 4);
    uint32_t b = (b5 << 3) | (b5 >> 2);
    return 0xFF000000u | (b << 16) | (g << 8) | r;
}

int32_t      s_video = -1;
uint8_t*     s_mem   = nullptr;
uint32_t*    s_buf[2]  = { nullptr, nullptr };
VideoBuffer  s_vbuf[2];
int          s_displayed = 0;
uint64_t     s_frame = 2;
bool         s_ready = false;

int  s_src_w = 0, s_src_h = 0;
int  s_dst_x = 0, s_dst_y = 0, s_dst_w = 0, s_dst_h = 0;
int* s_colmap = nullptr;   // [s_dst_w] -> coluna de origem
int* s_rowmap = nullptr;   // [s_dst_h] -> linha de origem

void clear_frame(uint32_t* buf, uint32_t color)
{
    for (unsigned y = 0; y < kFrameH; y++)
        for (unsigned x = 0; x < kFrameW; x++)
            *(uint32_t*)((uint8_t*)buf + tiled_byte_offset(x, y)) = color;
}

void rebuild_maps(void)
{
    PAL_Rect r = FitPreserveAspect(s_src_w, s_src_h, (int)kFrameW, (int)kFrameH);
    s_dst_x = r.x; s_dst_y = r.y; s_dst_w = r.w; s_dst_h = r.h;

    free(s_colmap); free(s_rowmap);
    s_colmap = (int*)malloc(sizeof(int) * (s_dst_w > 0 ? s_dst_w : 1));
    s_rowmap = (int*)malloc(sizeof(int) * (s_dst_h > 0 ? s_dst_h : 1));
    if (!s_colmap || !s_rowmap)
    {
        // Sem memoria para os LUTs: zera o retangulo de destino para que o
        // laco de Present nao desreferencie ponteiros nulos (fica em preto).
        free(s_colmap); s_colmap = nullptr;
        free(s_rowmap); s_rowmap = nullptr;
        s_dst_w = s_dst_h = 0;
        MekaPS5_Logf("[video/ps5] rebuild_maps: malloc dos LUTs falhou");
        return;
    }
    for (int i = 0; i < s_dst_w; i++)
        s_colmap[i] = (s_dst_w > 0) ? (i * s_src_w / s_dst_w) : 0;
    for (int i = 0; i < s_dst_h; i++)
        s_rowmap[i] = (s_dst_h > 0) ? (i * s_src_h / s_dst_h) : 0;
}

} // namespace

int PAL_VideoInit(int /*win_w*/, int /*win_h*/, const char* /*title*/)
{
    if (s_ready)
        return 0;

    MekaPS5_Logf("[video/ps5] PAL_VideoInit (VideoOut nativo) inicio");

    (void)sceSystemServiceHideSplashScreen();

    s_video = sceVideoOutOpen(0xff, 0, 0, nullptr);
    MekaPS5_Logf("[video/ps5] sceVideoOutOpen -> %d", (int)s_video);
    if (s_video < 0)
        return 1;

    size_t pool = sceKernelGetDirectMemorySize();
    MekaPS5_Logf("[video/ps5] DirectMemorySize=%zu (precisa %zu)", pool, kMemBytes);
    if (pool < kMemBytes)
        return 2;

    int64_t phys = 0;
    int r = sceKernelAllocateDirectMemory(0, (int64_t)pool, kMemBytes, kMemAlign,
                                          kMemTypeWcGarlic, &phys);
    MekaPS5_Logf("[video/ps5] AllocateDirectMemory -> %d (phys=0x%llx)", r, (unsigned long long)phys);
    if (r < 0)
        return 3;

    void* mapped = nullptr;
    r = sceKernelMapDirectMemory(&mapped, kMemBytes, kMapProt, 0, phys, kMemAlign);
    MekaPS5_Logf("[video/ps5] MapDirectMemory -> %d (addr=%p)", r, mapped);
    if (r < 0 || !mapped)
        return 4;

    s_mem = (uint8_t*)mapped;
    s_buf[0] = (uint32_t*)s_mem;
    s_buf[1] = (uint32_t*)(s_mem + kFrameBytes);

    // Limpa os dois buffers para preto (margens de letterbox ficam pretas).
    clear_frame(s_buf[0], 0xFF000000u);
    clear_frame(s_buf[1], 0xFF000000u);
    flush_range(s_mem, kMemBytes);

    s_vbuf[0] = { s_buf[0], nullptr, nullptr, nullptr };
    s_vbuf[1] = { s_buf[1], nullptr, nullptr, nullptr };

    (void)sceVideoOutSetFlipRate(s_video, 0);
    VideoAttribute attr; memset(&attr, 0, sizeof(attr));
    sceVideoOutSetBufferAttribute2(&attr, kPixFmtRgba8Srgb, 0, kFrameW, kFrameH, 0, 0, 0);

    r = sceVideoOutRegisterBuffers2(s_video, 0, 0, s_vbuf, 2, &attr, 0, nullptr);
    MekaPS5_Logf("[video/ps5] RegisterBuffers2 -> %d", r);
    if (r < 0)
        return 5;

    if (sceVideoOutSubmitFlip(s_video, 0, 1, 1) < 0)
    {
        MekaPS5_Logf("[video/ps5] SubmitFlip inicial FALHOU");
        return 6;
    }
    (void)sceVideoOutWaitVblank(s_video);

    s_displayed = 0;
    s_frame = 2;
    s_ready = true;
    MekaPS5_Logf("[video/ps5] PAL_VideoInit OK (buffers registrados, flip inicial)");
    return 0;
}

int PAL_VideoSetSourceSize(int emu_w, int emu_h, PAL_PixelFormat /*fmt*/)
{
    if (emu_w <= 0 || emu_h <= 0 || !s_ready)
        return 1;
    if (emu_w == s_src_w && emu_h == s_src_h)
        return 0;

    s_src_w = emu_w;
    s_src_h = emu_h;
    rebuild_maps();

    // Reescala mudou o retangulo de conteudo: zera os dois buffers de novo.
    clear_frame(s_buf[0], 0xFF000000u);
    clear_frame(s_buf[1], 0xFF000000u);
    flush_range(s_mem, kMemBytes);
    MekaPS5_Logf("[video/ps5] SetSourceSize %dx%d -> dst %dx%d @ (%d,%d)",
                 emu_w, emu_h, s_dst_w, s_dst_h, s_dst_x, s_dst_y);
    return 0;
}

void PAL_VideoPresent(const void* pixels, int emu_w, int emu_h, int pitch_bytes)
{
    static int s_present_log = 0;
    if (s_present_log < 3)
    {
        MekaPS5_Logf("[video/ps5] Present #%d src=%dx%d pitch=%d ready=%d",
                     s_present_log, emu_w, emu_h, pitch_bytes, (int)s_ready);
        s_present_log++;
    }

    if (!s_ready || !pixels)
        return;

    if (emu_w != s_src_w || emu_h != s_src_h)
    {
        if (PAL_VideoSetSourceSize(emu_w, emu_h, PAL_PIXFMT_RGB565) != 0)
            return;
    }

    const int back = 1 - s_displayed;
    uint32_t* dst = s_buf[back];
    const uint16_t* src = (const uint16_t*)pixels;
    const int src_pitch_px = pitch_bytes / 2;

    for (int ry = 0; ry < s_dst_h; ry++)
    {
        const uint16_t* srow = src + (size_t)s_rowmap[ry] * src_pitch_px;
        const unsigned dy = (unsigned)(s_dst_y + ry);
        for (int rx = 0; rx < s_dst_w; rx++)
        {
            const uint32_t c = rgb565_to_rgba8(srow[s_colmap[rx]]);
            *(uint32_t*)((uint8_t*)dst + tiled_byte_offset((unsigned)(s_dst_x + rx), dy)) = c;
        }
    }

    flush_range(dst, kFrameBytes);

    // Submete o flip (com algumas tentativas caso a fila esteja cheia).
    bool submitted = false;
    for (int attempt = 0; attempt < 4; attempt++)
    {
        submitted = (sceVideoOutSubmitFlip(s_video, back, 1, (int64_t)s_frame) >= 0);
        (void)sceVideoOutWaitVblank(s_video);
        if (submitted)
            break;
    }
    if (submitted)
    {
        s_displayed = back;
        s_frame++;
    }
}

void PAL_VideoClear(uint8_t r, uint8_t g, uint8_t b)
{
    if (!s_ready) return;
    const uint32_t color = 0xFF000000u | ((uint32_t)b << 16) | ((uint32_t)g << 8) | (uint32_t)r;
    const int back = 1 - s_displayed;
    clear_frame(s_buf[back], color);
    flush_range(s_buf[back], kFrameBytes);
    if (sceVideoOutSubmitFlip(s_video, back, 1, (int64_t)s_frame) >= 0)
    {
        (void)sceVideoOutWaitVblank(s_video);
        s_displayed = back;
        s_frame++;
    }
}

void PAL_VideoShutdown(void)
{
    // Nao desalocamos a direct memory (sem necessidade no ciclo do player).
    free(s_colmap); s_colmap = nullptr;
    free(s_rowmap); s_rowmap = nullptr;
    s_ready = false;
}

void* PAL_VideoGetWindow(void)
{
    return nullptr; // sem janela SDL no PS5
}

void PAL_VideoGetOutputSize(int* out_w, int* out_h)
{
    if (out_w) *out_w = (int)kFrameW;
    if (out_h) *out_h = (int)kFrameH;
}


#else  // !__PS5__
//=============================================================================
//=============================================================================
//  Backend SDL (host dev).
//=============================================================================
//=============================================================================

#include <SDL.h>

namespace {

SDL_Window*   s_window   = nullptr;
SDL_Renderer* s_renderer = nullptr;
SDL_Texture*  s_texture  = nullptr;

int           s_src_w = 0;
int           s_src_h = 0;
Uint32        s_sdl_fmt = SDL_PIXELFORMAT_RGB565;

Uint32 ToSdlFormat(PAL_PixelFormat fmt)
{
    switch (fmt)
    {
    case PAL_PIXFMT_ARGB8888: return SDL_PIXELFORMAT_ARGB8888;
    case PAL_PIXFMT_RGB565:
    default:                  return SDL_PIXELFORMAT_RGB565;
    }
}

} // namespace

int PAL_VideoInit(int win_w, int win_h, const char* title)
{
    if (SDL_WasInit(SDL_INIT_VIDEO) == 0)
    {
        if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0)
        {
            fprintf(stderr, "[PAL] SDL_InitSubSystem(VIDEO) falhou: %s\n", SDL_GetError());
            return 1;
        }
    }

    Uint32 win_flags = 0;
    if (win_w <= 0) win_w = 256 * 3;
    if (win_h <= 0) win_h = 192 * 3;

    s_window = SDL_CreateWindow(
        title ? title : "MEKA PS5",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        win_w, win_h, win_flags);
    if (!s_window)
    {
        fprintf(stderr, "[PAL] SDL_CreateWindow falhou: %s\n", SDL_GetError());
        return 2;
    }

    s_renderer = SDL_CreateRenderer(
        s_window, -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!s_renderer)
    {
        s_renderer = SDL_CreateRenderer(s_window, -1, 0);
        if (!s_renderer)
        {
            SDL_DestroyWindow(s_window);
            s_window = nullptr;
            return 3;
        }
    }

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_SetRenderDrawColor(s_renderer, 0, 0, 0, 255);
    SDL_RenderClear(s_renderer);
    SDL_RenderPresent(s_renderer);
    return 0;
}

int PAL_VideoSetSourceSize(int emu_w, int emu_h, PAL_PixelFormat fmt)
{
    if (emu_w <= 0 || emu_h <= 0 || !s_renderer)
        return 1;

    const Uint32 sdl_fmt = ToSdlFormat(fmt);
    if (s_texture && emu_w == s_src_w && emu_h == s_src_h && sdl_fmt == s_sdl_fmt)
        return 0;

    if (s_texture)
    {
        SDL_DestroyTexture(s_texture);
        s_texture = nullptr;
    }

    s_texture = SDL_CreateTexture(
        s_renderer, sdl_fmt,
        SDL_TEXTUREACCESS_STREAMING, emu_w, emu_h);
    if (!s_texture)
    {
        fprintf(stderr, "[PAL] SDL_CreateTexture %dx%d falhou: %s\n",
                emu_w, emu_h, SDL_GetError());
        return 2;
    }

    s_src_w   = emu_w;
    s_src_h   = emu_h;
    s_sdl_fmt = sdl_fmt;
    return 0;
}

void PAL_VideoPresent(const void* pixels, int emu_w, int emu_h, int pitch_bytes)
{
    if (!s_renderer || !pixels)
        return;

    if (!s_texture || emu_w != s_src_w || emu_h != s_src_h)
    {
        PAL_PixelFormat fmt = (s_sdl_fmt == SDL_PIXELFORMAT_ARGB8888)
                              ? PAL_PIXFMT_ARGB8888 : PAL_PIXFMT_RGB565;
        if (PAL_VideoSetSourceSize(emu_w, emu_h, fmt) != 0)
            return;
    }

    SDL_UpdateTexture(s_texture, nullptr, pixels, pitch_bytes);

    int out_w = 0, out_h = 0;
    SDL_GetRendererOutputSize(s_renderer, &out_w, &out_h);
    PAL_Rect r = FitPreserveAspect(emu_w, emu_h, out_w, out_h);
    SDL_Rect dst = { r.x, r.y, r.w, r.h };

    SDL_SetRenderDrawColor(s_renderer, 0, 0, 0, 255);
    SDL_RenderClear(s_renderer);
    SDL_RenderCopy(s_renderer, s_texture, nullptr, &dst);
    SDL_RenderPresent(s_renderer);
}

void PAL_VideoClear(uint8_t r, uint8_t g, uint8_t b)
{
    if (!s_renderer) return;
    SDL_SetRenderDrawColor(s_renderer, r, g, b, 255);
    SDL_RenderClear(s_renderer);
    SDL_RenderPresent(s_renderer);
}

void PAL_VideoShutdown(void)
{
    if (s_texture)  { SDL_DestroyTexture(s_texture);   s_texture  = nullptr; }
    if (s_renderer) { SDL_DestroyRenderer(s_renderer); s_renderer = nullptr; }
    if (s_window)   { SDL_DestroyWindow(s_window);     s_window   = nullptr; }
    s_src_w = s_src_h = 0;
}

void* PAL_VideoGetWindow(void)
{
    return s_window;
}

void PAL_VideoGetOutputSize(int* out_w, int* out_h)
{
    int w = 0, h = 0;
    if (s_renderer)
        SDL_GetRendererOutputSize(s_renderer, &w, &h);
    if (out_w) *out_w = w;
    if (out_h) *out_h = h;
}

#endif // __PS5__
