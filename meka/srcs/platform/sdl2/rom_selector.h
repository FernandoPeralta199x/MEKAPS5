//-----------------------------------------------------------------------------
// MEKA PS5 - platform/sdl2/rom_selector.h
// Seletor minimo de ROM (menu SDL2) para o player PS5.
// Mostrado no boot quando nao ha ROM por linha de comando.
//-----------------------------------------------------------------------------
#ifndef ROM_SELECTOR_H
#define ROM_SELECTOR_H

#ifdef __cplusplus
extern "C" {
#endif

// Mostra a lista de ROMs em /app0/assets/roms, deixa o usuario escolher
// (D-pad + Cross, ou setas + Enter) e carrega a ROM selecionada.
// Retorna 0 se uma ROM foi carregada; !=0 se nada foi selecionado.
int MekaPS5_SelectAndLoadROM(void);

#ifdef __cplusplus
}
#endif

#endif // ROM_SELECTOR_H
