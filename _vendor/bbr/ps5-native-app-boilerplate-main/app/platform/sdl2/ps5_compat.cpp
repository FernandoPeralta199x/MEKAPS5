//-----------------------------------------------------------------------------
// MEKA PS5 - platform/sdl2/ps5_compat.cpp
// Simbolos de libc que o shim do PS5 (libc.prx) nao exporta mas que a libiconv
// (puxada pelo SDL2) referencia. O player nao usa conversao de locale, entao
// stubs mínimos bastam. So compila sob -DMEKA_SDL2.
//-----------------------------------------------------------------------------
#ifdef MEKA_SDL2

#include <stddef.h>
#include <stdio.h>
#include <stdarg.h>
#include <sys/stat.h>

#include "ps5_log.h"

extern "C" {

// -----------------------------------------------------------------------------
// Logger de diagnostico em arquivo. Sem klog/TCP disponivel, gravamos o progresso
// do boot num arquivo no diretorio gravavel (/data/MekaPS5), que o usuario baixa
// por FTP. Append + flush/close por linha: o log sobrevive a hang ou crash.
// -----------------------------------------------------------------------------
void MekaPS5_Logf(const char* fmt, ...)
{
    FILE* f = fopen("/data/MekaPS5/mekaps5_log.txt", "a");
    if (!f)
    {
        // Pode ser chamado antes de Filenames_Init criar o diretorio: tenta criar.
        mkdir("/data/MekaPS5", 0777);
        f = fopen("/data/MekaPS5/mekaps5_log.txt", "a");
    }
    if (!f)
        return;
    va_list ap;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fputc('\n', f);
    fflush(f);
    fclose(f);
}

// libiconv (loop_wchar.h) usa MB_CUR_MAX == ___mb_cur_max. Sem multibyte: 1.
size_t ___mb_cur_max = 1;

// libiconv (localcharset.c) chama nl_langinfo(CODESET). Devolvemos vazio;
// a conversao de charset nao e usada no caminho do emulador.
char* nl_langinfo(int /*item*/)
{
    static char empty[1] = { 0 };
    return empty;
}

// SDL2 (SDL_ps5video.c) chama PS5_CreateDevice() -> PS5_OSMesa_InitDevice()
// incondicionalmente ao criar o device de video. No pipeline FSELF nativo o
// slot de GOT desse simbolo (vindo de SDL_ps5osmesa.c.o da libSDL2.a) nao e
// resolvido em runtime -> call para 0x0 -> SIGSEGV (RIP=0, backtrace=PS5_CreateDevice).
// O player usa apenas renderer de software (framebuffer), nunca OpenGL/OSMesa.
// Definindo o simbolo aqui, o linker resolve a referencia do SDL_ps5video.c.o
// para esta versao (GOT resolvido como o resto do app), NAO puxa o objeto
// OSMesa, e PS5_CreateDevice chama este no-op. O caller ignora o retorno.
int PS5_OSMesa_InitDevice(void* /*device*/)
{
    return 0; // sem GL; renderer de software cuida do framebuffer
}

// -----------------------------------------------------------------------------
// Teclado/IME do SDL (SDL_ps5keyboard.c de libSDL2.a) importa sceKeyboard*,
// sceImeDialog* e sceUserServiceInitialize -- modulos de firmware que NAO sao
// carregados/resolvidos num titulo nativo FSELF (GOT=0 -> salto para 0x0).
// PS5_CreateDevice chama PS5_Keyboard_Init/Open ao criar o device de video, o
// que crashava o boot. O player nao usa teclado (input e via scePad em
// pal_input.cpp). Definindo os 8 simbolos exportados por SDL_ps5keyboard.c.o,
// o linker resolve as referencias para estes no-ops, NAO puxa aquele objeto, e
// nenhum import de teclado/IME e referenciado. (Assinaturas: os chamados usam
// (void); os armazenados como callbacks no device sao ABI-compativeis -- args
// extras ignorados na SysV x86-64; os bool retornam 0 = SDL_FALSE.)
void PS5_Keyboard_Init(void)       {}
void PS5_Keyboard_Open(void)       {}
void PS5_Keyboard_Close(void)      {}
void PS5_Keyboard_PumpEvents(void) {}
int  PS5_HasScreenKeyboardSupport(void) { return 0; }
void PS5_ShowScreenKeyboard(void)  {}
void PS5_HideScreenKeyboard(void)  {}
int  PS5_IsScreenKeyboardShown(void)    { return 0; }

} // extern "C"

#endif // MEKA_SDL2
