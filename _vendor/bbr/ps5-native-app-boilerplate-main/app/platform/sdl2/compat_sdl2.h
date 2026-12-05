//-----------------------------------------------------------------------------
// MEKA PS5 - platform/sdl2/compat_sdl2.h
// Camada de MIGRACAO (temporaria) para compilar o Meka sem a lib Allegro.
//
// Objetivo: os arquivos do nucleo que ainda nomeiam tipos/enums do Allegro
// (palette.cpp, video_m2/m5.cpp, meka.cpp) compilam sem alteracao enquanto a
// conversao para SDL2 avanca arquivo a arquivo. NAO reimplementa o Allegro:
// so expoe os NOMES de tipo/enum usados e dois helpers de cor triviais.
// Cada arquivo convertido para tipos nativos remove sua dependencia daqui;
// quando ninguem mais usar, este header some.
//
// So entra em cena sob -DMEKA_SDL2 (system.h decide).
//-----------------------------------------------------------------------------
#ifndef COMPAT_SDL2_H
#define COMPAT_SDL2_H

#include <stdio.h>
#include "platform/sdl2/pal_framebuffer.h"

//--- Funcoes "safe" do MSVC usadas pelo nucleo (sdsc.cpp) --------------------
// No clang/FreeBSD do PS5 mapeamos para os equivalentes padrao.
#define sprintf_s(buf, size, ...)        snprintf((buf), (size), __VA_ARGS__)
#define vsprintf_s(buf, size, fmt, ap)   vsnprintf((buf), (size), (fmt), (ap))
#define strncpy_s(dst, dstsize, src, n)  snprintf((dst), (dstsize), "%.*s", (int)(n), (src))

//--- Tipos ------------------------------------------------------------------
// O framebuffer do Meka (screenbuffer) passa a ser um t_fb nativo.
typedef t_fb          ALLEGRO_BITMAP;
typedef t_fb_locked   ALLEGRO_LOCKED_REGION;

// Handles que o caminho do player nao usa de fato (PAL dona da janela/eventos).
// Sempre usados como ponteiros no nucleo -> tipos opacos bastam.
typedef struct ALLEGRO_DISPLAY       ALLEGRO_DISPLAY;
typedef struct ALLEGRO_EVENT_QUEUE   ALLEGRO_EVENT_QUEUE;
typedef struct ALLEGRO_EVENT_SOURCE  ALLEGRO_EVENT_SOURCE;
typedef struct ALLEGRO_MOUSE_CURSOR  ALLEGRO_MOUSE_CURSOR;
typedef struct ALLEGRO_FONT          ALLEGRO_FONT;

// Cor em floats 0..1, como no Allegro (usada por palette.cpp).
struct ALLEGRO_COLOR { float r, g, b, a; };

//--- Formatos de pixel (apenas inteiros distintos; palette.cpp faz switch) ---
enum
{
    ALLEGRO_PIXEL_FORMAT_ANY            = 0,
    ALLEGRO_PIXEL_FORMAT_ANY_NO_ALPHA   = 11,
    ALLEGRO_PIXEL_FORMAT_ANY_16_NO_ALPHA = 12,
    ALLEGRO_PIXEL_FORMAT_RGB_565   = 1,
    ALLEGRO_PIXEL_FORMAT_RGB_555   = 2,
    ALLEGRO_PIXEL_FORMAT_BGR_565   = 3,
    ALLEGRO_PIXEL_FORMAT_BGR_555   = 4,
    ALLEGRO_PIXEL_FORMAT_ARGB_8888 = 5,
    ALLEGRO_PIXEL_FORMAT_XRGB_8888 = 6,
    ALLEGRO_PIXEL_FORMAT_RGBA_8888 = 7,
    ALLEGRO_PIXEL_FORMAT_RGBX_8888 = 8,
    ALLEGRO_PIXEL_FORMAT_ABGR_8888 = 9,
    ALLEGRO_PIXEL_FORMAT_XBGR_8888 = 10,
};

// Flags de lock (ignoradas; lock e no-op no framebuffer de CPU).
enum
{
    ALLEGRO_LOCK_READWRITE = 0,
    ALLEGRO_LOCK_READONLY  = 1,
    ALLEGRO_LOCK_WRITEONLY = 2,
};

//--- Teclado/mouse: o player PS5 usa so o controle, mas o nucleo referencia o ---
//--- conjunto de keycodes do Allegro (keyinfo/sk1100/coleco/inputs). Valores ---
//--- sequenciais distintos; so precisam existir e caber em arrays[ALLEGRO_KEY_MAX].
enum
{
    ALLEGRO_KEY_A = 1, ALLEGRO_KEY_B, ALLEGRO_KEY_C, ALLEGRO_KEY_D, ALLEGRO_KEY_E,
    ALLEGRO_KEY_F, ALLEGRO_KEY_G, ALLEGRO_KEY_H, ALLEGRO_KEY_I, ALLEGRO_KEY_J,
    ALLEGRO_KEY_K, ALLEGRO_KEY_L, ALLEGRO_KEY_M, ALLEGRO_KEY_N, ALLEGRO_KEY_O,
    ALLEGRO_KEY_P, ALLEGRO_KEY_Q, ALLEGRO_KEY_R, ALLEGRO_KEY_S, ALLEGRO_KEY_T,
    ALLEGRO_KEY_U, ALLEGRO_KEY_V, ALLEGRO_KEY_W, ALLEGRO_KEY_X, ALLEGRO_KEY_Y,
    ALLEGRO_KEY_Z,
    ALLEGRO_KEY_0, ALLEGRO_KEY_1, ALLEGRO_KEY_2, ALLEGRO_KEY_3, ALLEGRO_KEY_4,
    ALLEGRO_KEY_5, ALLEGRO_KEY_6, ALLEGRO_KEY_7, ALLEGRO_KEY_8, ALLEGRO_KEY_9,
    ALLEGRO_KEY_PAD_0, ALLEGRO_KEY_PAD_1, ALLEGRO_KEY_PAD_2, ALLEGRO_KEY_PAD_3,
    ALLEGRO_KEY_PAD_4, ALLEGRO_KEY_PAD_5, ALLEGRO_KEY_PAD_6, ALLEGRO_KEY_PAD_7,
    ALLEGRO_KEY_PAD_8, ALLEGRO_KEY_PAD_9,
    ALLEGRO_KEY_F1, ALLEGRO_KEY_F2, ALLEGRO_KEY_F3, ALLEGRO_KEY_F4, ALLEGRO_KEY_F5,
    ALLEGRO_KEY_F6, ALLEGRO_KEY_F7, ALLEGRO_KEY_F8, ALLEGRO_KEY_F9, ALLEGRO_KEY_F10,
    ALLEGRO_KEY_F11, ALLEGRO_KEY_F12,
    ALLEGRO_KEY_ESCAPE, ALLEGRO_KEY_TILDE, ALLEGRO_KEY_MINUS, ALLEGRO_KEY_EQUALS,
    ALLEGRO_KEY_BACKSPACE, ALLEGRO_KEY_TAB, ALLEGRO_KEY_OPENBRACE, ALLEGRO_KEY_CLOSEBRACE,
    ALLEGRO_KEY_ENTER, ALLEGRO_KEY_SEMICOLON, ALLEGRO_KEY_QUOTE, ALLEGRO_KEY_BACKSLASH,
    ALLEGRO_KEY_BACKSLASH2, ALLEGRO_KEY_COMMA, ALLEGRO_KEY_FULLSTOP, ALLEGRO_KEY_SLASH,
    ALLEGRO_KEY_SPACE, ALLEGRO_KEY_INSERT, ALLEGRO_KEY_DELETE, ALLEGRO_KEY_HOME,
    ALLEGRO_KEY_END, ALLEGRO_KEY_PGUP, ALLEGRO_KEY_PGDN, ALLEGRO_KEY_LEFT,
    ALLEGRO_KEY_RIGHT, ALLEGRO_KEY_UP, ALLEGRO_KEY_DOWN,
    ALLEGRO_KEY_PAD_SLASH, ALLEGRO_KEY_PAD_ASTERISK, ALLEGRO_KEY_PAD_MINUS,
    ALLEGRO_KEY_PAD_PLUS, ALLEGRO_KEY_PAD_DELETE, ALLEGRO_KEY_PAD_ENTER,
    ALLEGRO_KEY_PAD_EQUALS,
    ALLEGRO_KEY_PRINTSCREEN, ALLEGRO_KEY_PAUSE,
    ALLEGRO_KEY_ABNT_C1, ALLEGRO_KEY_YEN, ALLEGRO_KEY_KANA, ALLEGRO_KEY_CONVERT,
    ALLEGRO_KEY_NOCONVERT, ALLEGRO_KEY_AT, ALLEGRO_KEY_CIRCUMFLEX,
    ALLEGRO_KEY_COLON, ALLEGRO_KEY_COLON2, ALLEGRO_KEY_KANJI,
    ALLEGRO_KEY_BACKQUOTE, ALLEGRO_KEY_SEMICOLON2, ALLEGRO_KEY_COMMAND,
    ALLEGRO_KEY_LSHIFT, ALLEGRO_KEY_RSHIFT, ALLEGRO_KEY_LCTRL, ALLEGRO_KEY_RCTRL,
    ALLEGRO_KEY_ALT, ALLEGRO_KEY_ALTGR, ALLEGRO_KEY_LWIN, ALLEGRO_KEY_RWIN,
    ALLEGRO_KEY_MENU, ALLEGRO_KEY_SCROLLLOCK, ALLEGRO_KEY_NUMLOCK, ALLEGRO_KEY_CAPSLOCK,
    ALLEGRO_KEY_MAX
};

enum
{
    ALLEGRO_KEYMOD_SHIFT = 0x0001,
    ALLEGRO_KEYMOD_CTRL  = 0x0002,
    ALLEGRO_KEYMOD_ALT   = 0x0004,
};

struct ALLEGRO_MOUSE_STATE { int x, y, z, w, buttons; };

//--- Shims de desenho do Allegro usados pelo nucleo de video sob SDL2 --------
// O screenbuffer e sempre RGB565 (16 bits); escrevemos direto na regiao travada,
// entao "alvo" e consulta de formato viram constantes/no-op.
static inline void al_set_target_bitmap(ALLEGRO_BITMAP*) {}
static inline ALLEGRO_BITMAP* al_get_target_bitmap() { return 0; }
static inline int al_get_bitmap_format(ALLEGRO_BITMAP*) { return ALLEGRO_PIXEL_FORMAT_RGB_565; }
static inline int al_get_pixel_format_bits(int) { return 16; }

// Preenche um retangulo na regiao RGB565 (impl. em platform/sdl2/video_sdl2.cpp).
void alx_locked_draw_filled_rectangle(ALLEGRO_LOCKED_REGION* dst_region,
                                      int x1, int y1, int x2, int y2, ALLEGRO_COLOR color);

//--- Fontes/bitmaps de GUI (fonts.cpp, data.cpp): sem OSD no player ----------
// Carregadores devolvem NULL; desenho de texto e no-op; metricas triviais.
enum
{
    ALLEGRO_ALIGN_LEFT    = 0,
    ALLEGRO_ALIGN_CENTRE  = 1,
    ALLEGRO_ALIGN_CENTER  = 1,
    ALLEGRO_ALIGN_RIGHT   = 2,
    ALLEGRO_ALIGN_INTEGER = 4,
};
static inline ALLEGRO_BITMAP* al_load_bitmap(const char*) { return 0; }
static inline void            al_destroy_bitmap(ALLEGRO_BITMAP*) {}
static inline void            al_destroy_mouse_cursor(ALLEGRO_MOUSE_CURSOR*) {}
static inline ALLEGRO_FONT*   al_load_font(const char*, int, int) { return 0; }
static inline void            al_destroy_font(ALLEGRO_FONT*) {}
static inline int             al_get_font_line_height(ALLEGRO_FONT*) { return 8; }
static inline int             al_get_text_width(ALLEGRO_FONT*, const char*) { return 0; }
static inline void            al_draw_text(ALLEGRO_FONT*, ALLEGRO_COLOR, float, float, int, const char*) {}

//--- Helpers de cor usados por palette.cpp ----------------------------------
static inline ALLEGRO_COLOR al_map_rgb(unsigned char r, unsigned char g, unsigned char b)
{
    ALLEGRO_COLOR c; c.r = r / 255.0f; c.g = g / 255.0f; c.b = b / 255.0f; c.a = 1.0f;
    return c;
}
static inline ALLEGRO_COLOR al_map_rgba(unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
    ALLEGRO_COLOR c; c.r = r / 255.0f; c.g = g / 255.0f; c.b = b / 255.0f; c.a = a / 255.0f;
    return c;
}
static inline ALLEGRO_COLOR al_map_rgb_f(float r, float g, float b)
{
    ALLEGRO_COLOR c; c.r = r; c.g = g; c.b = b; c.a = 1.0f;
    return c;
}

#endif // COMPAT_SDL2_H
