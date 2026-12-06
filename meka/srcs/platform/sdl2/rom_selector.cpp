//-----------------------------------------------------------------------------
// MEKA PS5 - platform/sdl2/rom_selector.cpp
// Front-end do player PS5: tela HOME tematica (fundo 1920x1080 assado do
// mockup, desenhado como RGB565 e apresentado pelo PAL) + subtelas desenhadas
// (BIBLIOTECA/lista de ROMs, SOBRE, "em breve"). Navega por D-pad/setas,
// confirma com Cross, volta com Circle. So compila sob -DMEKA_SDL2.
//
// Pipeline de video (ver pal_video.cpp): PAL_VideoPresent recebe um buffer
// RGB565 e escala preservando aspecto com escala INTEIRA. 1920x1080 -> 1x,
// preenche a tela 1:1 (fundo fotografico nitido). O menu da HOME ja vem
// "assado" na imagem; aqui so desenhamos o realce do item selecionado.
//-----------------------------------------------------------------------------
#ifdef MEKA_SDL2

#include <SDL.h>
#include "shared.h"
#include "file.h"
#include "pal_video.h"
#include "pal_input.h"
#include "video_sdl2.h"
#include "rom_selector.h"
#include "ps5_log.h"

#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <stdint.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <errno.h>

// opendir/readdir retornam vazio e getdents() -> -1 neste titulo nativo. Vamos
// SONDAR, em runtime, qual chamada da libc enumera diretorio e usar essa.
extern "C" {
    int sceKernelOpen(const char* path, int flags, int mode);
    int sceKernelClose(int fd);
    int getdirentries(int fd, char* buf, int nbytes, long* basep);
}
#ifndef O_DIRECTORY
#define O_DIRECTORY 0x00020000
#endif

// Metodo de enumeracao de diretorio descoberto por sondagem (0 = ainda nao).
static int g_dir_method = 0;

// Le um bloco de entradas de diretorio pelo metodo dado. Retorna bytes (>0),
// 0 no fim, <0 em erro.
static int dir_read(int method, int fd, char* buf, int n, long* base)
{
    switch (method)
    {
    case 1: return getdents(fd, buf, n);
    case 2: return getdirentries(fd, buf, n, base);
    default: return -1;
    }
}

//-----------------------------------------------------------------------------
// Fonte 8x8 (font8x8_basic, dominio publico) - bit 0 = pixel mais a esquerda.
//-----------------------------------------------------------------------------
static const unsigned char kFont[128][8] = {
    [0x20]={0,0,0,0,0,0,0,0},
    [0x21]={0x18,0x3C,0x3C,0x18,0x18,0x00,0x18,0x00},
    [0x22]={0x36,0x36,0x00,0x00,0x00,0x00,0x00,0x00},
    [0x23]={0x36,0x36,0x7F,0x36,0x7F,0x36,0x36,0x00},
    [0x24]={0x0C,0x3E,0x03,0x1E,0x30,0x1F,0x0C,0x00},
    [0x25]={0x00,0x63,0x33,0x18,0x0C,0x66,0x63,0x00},
    [0x26]={0x1C,0x36,0x1C,0x6E,0x3B,0x33,0x6E,0x00},
    [0x27]={0x06,0x06,0x03,0x00,0x00,0x00,0x00,0x00},
    [0x28]={0x18,0x0C,0x06,0x06,0x06,0x0C,0x18,0x00},
    [0x29]={0x06,0x0C,0x18,0x18,0x18,0x0C,0x06,0x00},
    [0x2A]={0x00,0x66,0x3C,0xFF,0x3C,0x66,0x00,0x00},
    [0x2B]={0x00,0x0C,0x0C,0x3F,0x0C,0x0C,0x00,0x00},
    [0x2C]={0x00,0x00,0x00,0x00,0x00,0x0C,0x0C,0x06},
    [0x2D]={0x00,0x00,0x00,0x3F,0x00,0x00,0x00,0x00},
    [0x2E]={0x00,0x00,0x00,0x00,0x00,0x0C,0x0C,0x00},
    [0x2F]={0x60,0x30,0x18,0x0C,0x06,0x03,0x01,0x00},
    [0x30]={0x3E,0x63,0x73,0x7B,0x6F,0x67,0x3E,0x00},
    [0x31]={0x0C,0x0E,0x0C,0x0C,0x0C,0x0C,0x3F,0x00},
    [0x32]={0x1E,0x33,0x30,0x1C,0x06,0x33,0x3F,0x00},
    [0x33]={0x1E,0x33,0x30,0x1C,0x30,0x33,0x1E,0x00},
    [0x34]={0x38,0x3C,0x36,0x33,0x7F,0x30,0x78,0x00},
    [0x35]={0x3F,0x03,0x1F,0x30,0x30,0x33,0x1E,0x00},
    [0x36]={0x1C,0x06,0x03,0x1F,0x33,0x33,0x1E,0x00},
    [0x37]={0x3F,0x33,0x30,0x18,0x0C,0x0C,0x0C,0x00},
    [0x38]={0x1E,0x33,0x33,0x1E,0x33,0x33,0x1E,0x00},
    [0x39]={0x1E,0x33,0x33,0x3E,0x30,0x18,0x0E,0x00},
    [0x3A]={0x00,0x0C,0x0C,0x00,0x00,0x0C,0x0C,0x00},
    [0x3B]={0x00,0x0C,0x0C,0x00,0x00,0x0C,0x0C,0x06},
    [0x3C]={0x18,0x0C,0x06,0x03,0x06,0x0C,0x18,0x00},
    [0x3D]={0x00,0x00,0x3F,0x00,0x00,0x3F,0x00,0x00},
    [0x3E]={0x06,0x0C,0x18,0x30,0x18,0x0C,0x06,0x00},
    [0x3F]={0x1E,0x33,0x30,0x18,0x0C,0x00,0x0C,0x00},
    [0x40]={0x3E,0x63,0x7B,0x7B,0x7B,0x03,0x1E,0x00},
    [0x41]={0x0C,0x1E,0x33,0x33,0x3F,0x33,0x33,0x00},
    [0x42]={0x3F,0x66,0x66,0x3E,0x66,0x66,0x3F,0x00},
    [0x43]={0x3C,0x66,0x03,0x03,0x03,0x66,0x3C,0x00},
    [0x44]={0x1F,0x36,0x66,0x66,0x66,0x36,0x1F,0x00},
    [0x45]={0x7F,0x46,0x16,0x1E,0x16,0x46,0x7F,0x00},
    [0x46]={0x7F,0x46,0x16,0x1E,0x16,0x06,0x0F,0x00},
    [0x47]={0x3C,0x66,0x03,0x03,0x73,0x66,0x7C,0x00},
    [0x48]={0x33,0x33,0x33,0x3F,0x33,0x33,0x33,0x00},
    [0x49]={0x1E,0x0C,0x0C,0x0C,0x0C,0x0C,0x1E,0x00},
    [0x4A]={0x78,0x30,0x30,0x30,0x33,0x33,0x1E,0x00},
    [0x4B]={0x67,0x66,0x36,0x1E,0x36,0x66,0x67,0x00},
    [0x4C]={0x0F,0x06,0x06,0x06,0x46,0x66,0x7F,0x00},
    [0x4D]={0x63,0x77,0x7F,0x7F,0x6B,0x63,0x63,0x00},
    [0x4E]={0x63,0x67,0x6F,0x7B,0x73,0x63,0x63,0x00},
    [0x4F]={0x1C,0x36,0x63,0x63,0x63,0x36,0x1C,0x00},
    [0x50]={0x3F,0x66,0x66,0x3E,0x06,0x06,0x0F,0x00},
    [0x51]={0x1E,0x33,0x33,0x33,0x3B,0x1E,0x38,0x00},
    [0x52]={0x3F,0x66,0x66,0x3E,0x36,0x66,0x67,0x00},
    [0x53]={0x1E,0x33,0x07,0x0E,0x38,0x33,0x1E,0x00},
    [0x54]={0x3F,0x2D,0x0C,0x0C,0x0C,0x0C,0x1E,0x00},
    [0x55]={0x33,0x33,0x33,0x33,0x33,0x33,0x3F,0x00},
    [0x56]={0x33,0x33,0x33,0x33,0x33,0x1E,0x0C,0x00},
    [0x57]={0x63,0x63,0x63,0x6B,0x7F,0x77,0x63,0x00},
    [0x58]={0x63,0x63,0x36,0x1C,0x1C,0x36,0x63,0x00},
    [0x59]={0x33,0x33,0x33,0x1E,0x0C,0x0C,0x1E,0x00},
    [0x5A]={0x7F,0x63,0x31,0x18,0x4C,0x66,0x7F,0x00},
    [0x5B]={0x1E,0x06,0x06,0x06,0x06,0x06,0x1E,0x00},
    [0x5C]={0x03,0x06,0x0C,0x18,0x30,0x60,0x40,0x00},
    [0x5D]={0x1E,0x18,0x18,0x18,0x18,0x18,0x1E,0x00},
    [0x5E]={0x08,0x1C,0x36,0x63,0x00,0x00,0x00,0x00},
    [0x5F]={0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xFF},
    [0x60]={0x0C,0x0C,0x18,0x00,0x00,0x00,0x00,0x00},
    [0x61]={0x00,0x00,0x1E,0x30,0x3E,0x33,0x6E,0x00},
    [0x62]={0x07,0x06,0x06,0x3E,0x66,0x66,0x3B,0x00},
    [0x63]={0x00,0x00,0x1E,0x33,0x03,0x33,0x1E,0x00},
    [0x64]={0x38,0x30,0x30,0x3E,0x33,0x33,0x6E,0x00},
    [0x65]={0x00,0x00,0x1E,0x33,0x3F,0x03,0x1E,0x00},
    [0x66]={0x1C,0x36,0x06,0x0F,0x06,0x06,0x0F,0x00},
    [0x67]={0x00,0x00,0x6E,0x33,0x33,0x3E,0x30,0x1F},
    [0x68]={0x07,0x06,0x36,0x6E,0x66,0x66,0x67,0x00},
    [0x69]={0x0C,0x00,0x0E,0x0C,0x0C,0x0C,0x1E,0x00},
    [0x6A]={0x30,0x00,0x30,0x30,0x30,0x33,0x33,0x1E},
    [0x6B]={0x07,0x06,0x66,0x36,0x1E,0x36,0x67,0x00},
    [0x6C]={0x0E,0x0C,0x0C,0x0C,0x0C,0x0C,0x1E,0x00},
    [0x6D]={0x00,0x00,0x33,0x7F,0x7F,0x6B,0x63,0x00},
    [0x6E]={0x00,0x00,0x1F,0x33,0x33,0x33,0x33,0x00},
    [0x6F]={0x00,0x00,0x1E,0x33,0x33,0x33,0x1E,0x00},
    [0x70]={0x00,0x00,0x3B,0x66,0x66,0x3E,0x06,0x0F},
    [0x71]={0x00,0x00,0x6E,0x33,0x33,0x3E,0x30,0x78},
    [0x72]={0x00,0x00,0x3B,0x6E,0x66,0x06,0x0F,0x00},
    [0x73]={0x00,0x00,0x3E,0x03,0x1E,0x30,0x1F,0x00},
    [0x74]={0x08,0x0C,0x3E,0x0C,0x0C,0x2C,0x18,0x00},
    [0x75]={0x00,0x00,0x33,0x33,0x33,0x33,0x6E,0x00},
    [0x76]={0x00,0x00,0x33,0x33,0x33,0x1E,0x0C,0x00},
    [0x77]={0x00,0x00,0x63,0x6B,0x7F,0x7F,0x36,0x00},
    [0x78]={0x00,0x00,0x63,0x36,0x1C,0x36,0x63,0x00},
    [0x79]={0x00,0x00,0x33,0x33,0x33,0x3E,0x30,0x1F},
    [0x7A]={0x00,0x00,0x3F,0x19,0x0C,0x26,0x3F,0x00},
    [0x7B]={0x38,0x0C,0x0C,0x07,0x0C,0x0C,0x38,0x00},
    [0x7C]={0x18,0x18,0x18,0x00,0x18,0x18,0x18,0x00},
    [0x7D]={0x07,0x0C,0x0C,0x38,0x0C,0x0C,0x07,0x00},
    [0x7E]={0x6E,0x3B,0x00,0x00,0x00,0x00,0x00,0x00},
};

//-----------------------------------------------------------------------------
// Framebuffer de desenho (RGB565), 1920x1080 (1:1 na tela via PAL).
//-----------------------------------------------------------------------------
#define FB_W 1920
#define FB_H 1080
static uint16_t* s_fb = NULL;   // buffer de trabalho
static uint16_t* s_bg = NULL;   // fundo HOME assado (RGB565)

// Pasta gravavel (ROMs por FTP, sem reempacotar) e pasta empacotada.
#define ROMS_DIR_DATA   "/data/MekaPS5/roms"
#define ROMS_DIR_BUNDLE "/app0/assets/roms"
#define BG_HOME_PATH    "/app0/assets/ui/bg_home.bin"
#define MAX_ROMS   256
#define NAME_MAX_  128
#define PATH_MAX_  320

struct RomEntry {
    char name[NAME_MAX_];
    char path[PATH_MAX_];
};
static RomEntry s_roms[MAX_ROMS];
static int      s_count = 0;

//-----------------------------------------------------------------------------
// Cores RGB565
//-----------------------------------------------------------------------------
#define C_BG       0x0841   // fundo liso (fallback)
#define C_TITLE    0xFFFF   // branco
#define C_TEXT     0xBDF7   // cinza claro
#define C_SUB      0x8E7C   // azul acinzentado
#define C_CYAN     0x07FF   // ciano (realce)
#define C_CYAN_DIM 0x045F   // ciano fraco (glow externo)
#define C_RED      0xF9A6   // vermelho (SAIR)
#define C_SEL_BG   0x18E6   // azul escuro (linha selecionada da lista)
#define C_GREEN    0x2FEC   // verde (ATUALIZAR)

//-----------------------------------------------------------------------------
// Desenho basico
//-----------------------------------------------------------------------------
static void fill(uint16_t c)
{
    for (int i = 0; i < FB_W * FB_H; i++)
        s_fb[i] = c;
}

static void fill_rect(int x, int y, int w, int h, uint16_t c)
{
    if (w <= 0 || h <= 0) return;
    for (int yy = 0; yy < h; yy++)
    {
        int py = y + yy;
        if ((unsigned)py >= FB_H) continue;
        for (int xx = 0; xx < w; xx++)
        {
            int px = x + xx;
            if ((unsigned)px < FB_W)
                s_fb[py * FB_W + px] = c;
        }
    }
}

static void rect_outline(int x, int y, int w, int h, int t, uint16_t c)
{
    fill_rect(x, y, w, t, c);              // topo
    fill_rect(x, y + h - t, w, t, c);      // base
    fill_rect(x, y, t, h, c);              // esquerda
    fill_rect(x + w - t, y, t, h, c);      // direita
}

static void draw_char(int x, int y, char ch, uint16_t c, int s)
{
    unsigned uc = (unsigned char)ch;
    if (uc >= 128) uc = '?';
    const unsigned char* g = kFont[uc];
    for (int row = 0; row < 8; row++)
    {
        unsigned char bits = g[row];
        for (int col = 0; col < 8; col++)
            if (bits & (1u << col))
                fill_rect(x + col * s, y + row * s, s, s, c);
    }
}

static void draw_text(int x, int y, const char* str, uint16_t c, int s)
{
    int cx = x;
    for (const char* p = str; *p; p++)
    {
        draw_char(cx, y, *p, c, s);
        cx += 8 * s;
    }
}

static void blit_bg(void)
{
    if (s_bg) memcpy(s_fb, s_bg, (size_t)FB_W * FB_H * sizeof(uint16_t));
    else      fill(C_BG);
}

static inline void present(void)
{
    PAL_VideoPresent(s_fb, FB_W, FB_H, FB_W * 2);
}

// Aloca os buffers e carrega o fundo HOME (ou cai para fundo liso).
static bool ensure_buffers(void)
{
    if (!s_fb) s_fb = (uint16_t*)malloc((size_t)FB_W * FB_H * sizeof(uint16_t));
    if (!s_bg) s_bg = (uint16_t*)malloc((size_t)FB_W * FB_H * sizeof(uint16_t));
    if (!s_fb || !s_bg)
    {
        MekaPS5_Logf("[sel] FALHA malloc dos buffers 1920x1080");
        return false;
    }

    const size_t want = (size_t)FB_W * FB_H * sizeof(uint16_t);
    FILE* f = fopen(BG_HOME_PATH, "rb");
    if (f)
    {
        size_t n = fread(s_bg, 1, want, f);
        fclose(f);
        MekaPS5_Logf("[sel] fundo %s: %zu/%zu bytes", BG_HOME_PATH, n, want);
        if (n == want) return true;
    }
    else
    {
        MekaPS5_Logf("[sel] fundo %s ausente; usando fundo liso", BG_HOME_PATH);
    }
    for (int i = 0; i < FB_W * FB_H; i++) s_bg[i] = C_BG;
    return true;
}

//-----------------------------------------------------------------------------
// Varredura de ROMs (identica a versao validada)
//-----------------------------------------------------------------------------
static bool ext_ok(const char* name)
{
    const char* dot = strrchr(name, '.');
    if (!dot) return false;
    static const char* exts[] = { ".sms",".gg",".sg",".sc",".col",".rom",".zip",".mv",".bin", NULL };
    for (int i = 0; exts[i]; i++)
        if (strcasecmp(dot, exts[i]) == 0)
            return true;
    return false;
}

static int cmp_names(const void* a, const void* b)
{
    return strcasecmp(((const RomEntry*)a)->name, ((const RomEntry*)b)->name);
}

static bool name_already_listed(const char* name)
{
    for (int i = 0; i < s_count; i++)
        if (strcasecmp(s_roms[i].name, name) == 0)
            return true;
    return false;
}

static int parse_block(const char* dir, const char* buf, int n)
{
    int raw = 0, pos = 0;
    while (pos + 8 <= n)
    {
        uint16_t reclen; memcpy(&reclen, buf + pos + 4, sizeof(reclen));
        const uint8_t namlen = (uint8_t)buf[pos + 7];
        const char*   nm     = buf + pos + 8;
        if (reclen == 0) break;

        char name[NAME_MAX_];
        int ln = (namlen < NAME_MAX_ - 1) ? namlen : (NAME_MAX_ - 1);
        memcpy(name, nm, (size_t)ln);
        name[ln] = '\0';
        raw++;

        if (name[0] != '.' && ext_ok(name) && !name_already_listed(name)
            && s_count < MAX_ROMS)
        {
            strncpy(s_roms[s_count].name, name, NAME_MAX_ - 1);
            s_roms[s_count].name[NAME_MAX_ - 1] = '\0';
            snprintf(s_roms[s_count].path, PATH_MAX_, "%s/%s", dir, name);
            s_count++;
        }
        pos += reclen;
    }
    return raw;
}

static void scan_dir(const char* dir)
{
    char buf[4096];
    long base = 0;
    int  fd = -1, r = 0, method = g_dir_method;

    if (method == 0)
    {
        for (int m = 1; m <= 2; m++)
        {
            fd = sceKernelOpen(dir, O_RDONLY | O_DIRECTORY, 0);
            if (fd < 0) { MekaPS5_Logf("[sel] open(%s) fd=%d", dir, fd); return; }
            base = 0;
            errno = 0;
            r = dir_read(m, fd, buf, (int)sizeof(buf), &base);
            MekaPS5_Logf("[sel] sonda metodo %d em %s -> r=%d errno=%d", m, dir, r, errno);
            if (r > 0) { method = m; g_dir_method = m; break; }
            sceKernelClose(fd); fd = -1;
        }
        if (method == 0)
        {
            MekaPS5_Logf("[sel] nenhum metodo de dir funcionou em %s", dir);
            return;
        }
    }
    else
    {
        fd = sceKernelOpen(dir, O_RDONLY | O_DIRECTORY, 0);
        if (fd < 0) { MekaPS5_Logf("[sel] open(%s) fd=%d", dir, fd); return; }
        base = 0;
        r = dir_read(method, fd, buf, (int)sizeof(buf), &base);
    }

    int raw = 0;
    while (r > 0)
    {
        raw += parse_block(dir, buf, r);
        base = 0;
        r = dir_read(method, fd, buf, (int)sizeof(buf), &base);
    }
    MekaPS5_Logf("[sel] %s: metodo=%d, %d entradas (total ROMs=%d)", dir, method, raw, s_count);
    sceKernelClose(fd);
}

static void scan_roms(void)
{
    s_count = 0;
    mkdir("/data/MekaPS5", 0777);
    mkdir(ROMS_DIR_DATA, 0777);
    scan_dir(ROMS_DIR_DATA);
    scan_dir(ROMS_DIR_BUNDLE);
    if (s_count > 1)
        qsort(s_roms, s_count, sizeof(RomEntry), cmp_names);
}

//-----------------------------------------------------------------------------
// Leitura de input (borda de subida) - helper
//-----------------------------------------------------------------------------
struct Pad {
    int up, down, cross, circle, triangle, start;
};

static void read_pad(Pad* p)
{
    PAL_InputUpdate();
    p->up       = PAL_InputDigital(0, PAL_PAD_UP);
    p->down     = PAL_InputDigital(0, PAL_PAD_DOWN);
    p->cross    = PAL_InputDigital(0, PAL_PAD_BUTTON1);
    p->triangle = PAL_InputDigital(0, PAL_PAD_TRIANGLE);
    p->start    = PAL_InputDigital(0, PAL_PAD_START);
    // Circle direto (PAL_PAD_CIRCLE), sem mascarar via BUTTON2: evita borda
    // falsa ao soltar Triangle mantendo Circle pressionado.
    p->circle   = PAL_InputDigital(0, PAL_PAD_CIRCLE);
}

static bool pump_quit(void)
{
    SDL_Event ev;
    while (SDL_PollEvent(&ev))
        if (ev.type == SDL_QUIT) return true;
    return false;
}

//-----------------------------------------------------------------------------
// Carrega a ROM escolhida e retorna (o jogo assume a partir daqui).
//-----------------------------------------------------------------------------
static void load_rom(int idx)
{
    snprintf(g_env.Paths.MediaImageFile, sizeof(g_env.Paths.MediaImageFile),
             "%s", s_roms[idx].path);
    MekaPS5_Logf("[sel] carregando ROM: %s", g_env.Paths.MediaImageFile);
    Load_ROM(LOAD_MODE_COMMANDLINE, true);
}

//-----------------------------------------------------------------------------
// Subtela: BIBLIOTECA (lista de ROMs). Fundo liso para legibilidade.
// Retorna: >=0 indice escolhido | -1 voltar (Circle) | -2 sair (Options)
//-----------------------------------------------------------------------------
static int run_rom_list(void)
{
    scan_roms();
    MekaPS5_Logf("[sel] BIBLIOTECA: %d ROM(s)", s_count);

    const int list_y  = 200, row_h = 70, fs = 3;
    const int visible = (FB_H - list_y - 110) / row_h;
    int sel = 0, top = 0;

    // Semeia o estado anterior com a leitura atual: assim o Cross/Options ainda
    // pressionado que ABRIU esta tela nao conta como nova borda (senao a lista
    // confirmaria a 1a ROM no mesmo frame). So aceita apos soltar e repressionar.
    Pad seed; read_pad(&seed);
    int prev_up = seed.up, prev_down = seed.down, prev_cross = seed.cross;
    int prev_tri = seed.triangle, prev_circle = seed.circle, prev_start = seed.start;
    int hold_dir = 0, hold_frames = 0;
    const int REPEAT_DELAY = 24, REPEAT_RATE = 6;

    while (true)
    {
        if (pump_quit()) return -2;

        Pad pad; read_pad(&pad);

        // Triangle = re-escanear (apos copiar ROMs por FTP).
        if (pad.triangle && !prev_tri)
        {
            MekaPS5_Logf("[sel] BIBLIOTECA: atualizar");
            scan_roms();
            if (sel >= s_count) sel = s_count - 1;
            if (sel < 0) sel = 0;
            top = 0;
        }
        // Circle = voltar para a HOME.
        if (pad.circle && !prev_circle) { prev_circle = pad.circle; return -1; }
        // Options = sair do app.
        if (pad.start && !prev_start) return -2;

        if (s_count > 0)
        {
            int step = 0;
            if (pad.up && !prev_up)        { step = -1; hold_dir = -1; hold_frames = 0; }
            else if (pad.down && !prev_down){ step = +1; hold_dir = +1; hold_frames = 0; }
            else if ((hold_dir < 0 && pad.up) || (hold_dir > 0 && pad.down))
            {
                if (++hold_frames >= REPEAT_DELAY
                    && ((hold_frames - REPEAT_DELAY) % REPEAT_RATE) == 0)
                    step = hold_dir;
            }
            else hold_dir = 0;

            if (step) sel += step;
            if (sel < 0) sel = s_count - 1;
            if (sel >= s_count) sel = 0;
            if (sel < top) top = sel;
            if (sel >= top + visible) top = sel - visible + 1;

            if (pad.cross && !prev_cross)
            {
                MekaPS5_Logf("[sel] BIBLIOTECA: escolhido %d (%s)", sel, s_roms[sel].name);
                return sel;
            }
        }

        prev_up = pad.up; prev_down = pad.down; prev_cross = pad.cross;
        prev_tri = pad.triangle; prev_circle = pad.circle; prev_start = pad.start;

        // Desenho
        fill(C_BG);
        draw_text(60, 46, "BIBLIOTECA", C_CYAN, 5);
        if (s_count == 0)
        {
            draw_text(60, 240, "NENHUMA ROM ENCONTRADA", C_TITLE, 4);
            draw_text(60, 330, "Copie ROMs por FTP para:", C_TEXT, 3);
            draw_text(60, 390, ROMS_DIR_DATA, C_CYAN, 3);
            draw_text(60, 470, "(.sms .gg .sg .col .zip ...)", C_SUB, 2);
            draw_text(60, FB_H - 70, "Triangle: atualizar    Circle: voltar", C_SUB, 3);
        }
        else
        {
            draw_text(60, 140, ROMS_DIR_DATA, C_SUB, 2);
            for (int i = 0; i < visible && (top + i) < s_count; i++)
            {
                int idx = top + i;
                int y = list_y + i * row_h;
                if (idx == sel)
                {
                    fill_rect(40, y - 10, FB_W - 80, row_h - 8, C_SEL_BG);
                    rect_outline(40, y - 10, FB_W - 80, row_h - 8, 2, C_CYAN);
                    draw_text(70, y, s_roms[idx].name, C_TITLE, fs);
                }
                else
                {
                    draw_text(70, y, s_roms[idx].name, C_TEXT, fs);
                }
            }
            draw_text(60, FB_H - 70,
                      "Cross: jogar   Triangle: atualizar   Circle: voltar", C_SUB, 3);
        }

        present();
        SDL_Delay(16);
    }
}

//-----------------------------------------------------------------------------
// Subtela generica de informacao (SOBRE / "em breve"). Circle/Cross volta.
//-----------------------------------------------------------------------------
// Retorna 0 ao fechar normalmente (Circle/Cross/Options) ou -2 em SDL_QUIT.
static int info_screen(const char* title, const char* const* lines, int nlines)
{
    // Semeia com a leitura atual: o Cross que abriu a tela nao a fecha na hora.
    Pad seed; read_pad(&seed);
    int prev_circle = seed.circle, prev_cross = seed.cross, prev_start = seed.start;
    while (true)
    {
        if (pump_quit()) return -2;
        Pad pad; read_pad(&pad);
        if ((pad.circle && !prev_circle) || (pad.cross && !prev_cross)
            || (pad.start && !prev_start))
            return 0;
        prev_circle = pad.circle; prev_cross = pad.cross; prev_start = pad.start;

        fill(C_BG);
        draw_text(60, 46, title, C_CYAN, 5);
        for (int i = 0; i < nlines; i++)
            draw_text(60, 180 + i * 56, lines[i] ? lines[i] : "", C_TEXT, 3);
        draw_text(60, FB_H - 70, "Circle: voltar", C_SUB, 3);
        present();
        SDL_Delay(16);
    }
}

static int screen_sobre(void)
{
    static const char* const lines[] = {
        "MEKAPS5 - v0.9 beta (build 13)",
        "",
        "Nucleo: MEKA (SMS / GG / SG-1000 / ColecoVision)",
        "Plataforma: PS5 (etaHEN) - FSELF nativo",
        "Video: sceVideoOut 1920x1080 RGBA8",
        "Entrada: DualSense (scePad)",
        "titleId: PPSA99923",
        "ROMs: /data/MekaPS5/roms (via FTP)",
        "",
        "Porte PS5: Fernando Peralta",
        "Nucleo MEKA: Omar Cornut (Bock) e colaboradores",
    };
    return info_screen("SOBRE", lines, (int)(sizeof(lines) / sizeof(lines[0])));
}

static int screen_soon(const char* title)
{
    static const char* const lines[] = {
        "Esta secao ainda esta em desenvolvimento.",
        "",
        "Em breve: ajustes de video/audio/controles",
        "e gerenciamento de saves/states.",
    };
    return info_screen(title, lines, (int)(sizeof(lines) / sizeof(lines[0])));
}

//-----------------------------------------------------------------------------
// HOME: fundo assado + realce do item selecionado. Dispatch das acoes.
//-----------------------------------------------------------------------------
enum { MI_INICIAR = 0, MI_BIBLIOTECA, MI_OPCOES, MI_SALVAMENTOS, MI_SOBRE, MI_SAIR, MI_COUNT };

// Retangulos dos cards (medidos no mockup 1920x1080): x=48 w=512 h=87, y=360+i*100
#define CARD_X 48
#define CARD_W 512
#define CARD_H 87
#define CARD_Y0 360
#define CARD_PITCH 100

static void draw_home(int sel)
{
    blit_bg();
    int x = CARD_X, y = CARD_Y0 + sel * CARD_PITCH;
    uint16_t c = (sel == MI_SAIR) ? C_RED : C_CYAN;
    rect_outline(x - 5, y - 5, CARD_W + 10, CARD_H + 10, 3, C_CYAN_DIM);
    rect_outline(x - 1, y - 1, CARD_W + 2,  CARD_H + 2,  5, c);
}

int MekaPS5_SelectAndLoadROM(void)
{
    MekaPS5_Logf("[sel] MekaPS5_SelectAndLoadROM inicio (HOME tematica)");

    if (!ensure_buffers())
        return 1;

    // Garante a saida de video do PAL antes de apresentar.
    VideoSDL2_EnsureDisplay();
    PAL_VideoSetSourceSize(FB_W, FB_H, PAL_PIXFMT_RGB565);
    MekaPS5_Logf("[sel] source %dx%d; entrando na HOME", FB_W, FB_H);

    int sel = MI_INICIAR;
    int prev_up = 0, prev_down = 0, prev_cross = 0, prev_start = 0;
    int hold_dir = 0, hold_frames = 0;
    const int REPEAT_DELAY = 24, REPEAT_RATE = 7;

    while (true)
    {
        if (pump_quit()) return 1;

        Pad pad; read_pad(&pad);

        int step = 0;
        if (pad.up && !prev_up)         { step = -1; hold_dir = -1; hold_frames = 0; }
        else if (pad.down && !prev_down){ step = +1; hold_dir = +1; hold_frames = 0; }
        else if ((hold_dir < 0 && pad.up) || (hold_dir > 0 && pad.down))
        {
            if (++hold_frames >= REPEAT_DELAY
                && ((hold_frames - REPEAT_DELAY) % REPEAT_RATE) == 0)
                step = hold_dir;
        }
        else hold_dir = 0;

        if (step)
        {
            sel += step;
            if (sel < 0) sel = MI_COUNT - 1;
            if (sel >= MI_COUNT) sel = 0;
        }

        const bool confirm = (pad.cross && !prev_cross);
        const bool quick_exit = (pad.start && !prev_start);

        prev_up = pad.up; prev_down = pad.down; prev_cross = pad.cross; prev_start = pad.start;

        if (quick_exit)
            return 1;

        if (confirm)
        {
            MekaPS5_Logf("[sel] HOME confirmou item %d", sel);
            switch (sel)
            {
            case MI_INICIAR:
            {
                scan_roms();
                if (s_count > 0) { load_rom(0); return 0; }
                // sem ROMs: abre a BIBLIOTECA (mostra onde copiar por FTP)
                int r = run_rom_list();
                if (r >= 0) { load_rom(r); return 0; }
                if (r == -2) return 1;
                break;
            }
            case MI_BIBLIOTECA:
            {
                int r = run_rom_list();
                if (r >= 0) { load_rom(r); return 0; }
                if (r == -2) return 1;
                break; // -1: volta para HOME
            }
            case MI_OPCOES:
                if (screen_soon("OPCOES") == -2) return 1;
                break;
            case MI_SALVAMENTOS:
                if (screen_soon("SALVAMENTOS") == -2) return 1;
                break;
            case MI_SOBRE:
                if (screen_sobre() == -2) return 1;
                break;
            case MI_SAIR:
                return 1;
            }
            // Ao voltar de uma subtela, reaplica o tamanho de origem da HOME.
            PAL_VideoSetSourceSize(FB_W, FB_H, PAL_PIXFMT_RGB565);
        }

        draw_home(sel);
        present();
        SDL_Delay(16);
    }
}

#endif // MEKA_SDL2
