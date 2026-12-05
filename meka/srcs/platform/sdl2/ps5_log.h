//-----------------------------------------------------------------------------
// MEKA PS5 - platform/sdl2/ps5_log.h
// Logger simples para arquivo em /data/MekaPS5/mekaps5_log.txt (gravavel).
// Serve para diagnostico sem precisar de klog: o usuario baixa o log por FTP.
// So faz sentido sob MEKA_SDL2.
//-----------------------------------------------------------------------------
#ifndef PS5_LOG_H
#define PS5_LOG_H

#ifdef __cplusplus
extern "C" {
#endif

// Grava uma linha (append) no log, com flush imediato (sobrevive a crash/hang).
void MekaPS5_Logf(const char* fmt, ...);

#ifdef __cplusplus
}
#endif

#endif // PS5_LOG_H
