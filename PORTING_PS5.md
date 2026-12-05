# MEKA → PS5 (homebrew ELF) — Plano de Porte

Alvo: **player mínimo** do Meka rodando como ELF no **PS5 desbloqueado**
(carregado por etaHEN / ps5-payload-sdk). "Só jogar": escolher ROM, tela,
DualSense e som. Sem debugger, editor de memória, nem GUI do Meka.

## Decisões travadas
- **Backend:** SDL2 nativo dentro do Meka (fora o Allegro 5).
- **Toolchain:** `ps5-payload-sdk` já pronto (clang cross + SDL2 do pacbrew).
- **Arquitetura:** o SDL2 fica isolado em `meka/srcs/platform/sdl2/` numa
  camada PAL (Platform Abstraction Layer). O núcleo de emulação não é tocado.

## O que é portável (não mexer)
Z80 (`z80marat/`), VDP/vídeo lógico (`video_m2/m5.cpp`, `vdp.cpp`),
som PSG/FM (`sound/`, EMU2413), mappers, mquinas (`sg1ksc3k`, `coleco`, `sf7000`),
carregamento de ROM/DB. Tudo C++ x86-64 puro → compila direto no PS5.

## O que é "casca de PC" (a reescrever/descartar)
| Área | Hoje (Allegro) | No PS5 (SDL2 / PAL) |
|------|----------------|---------------------|
| Display + present | `g_display`, `Blit_Fullscreen()` | `SDL_Window`+`SDL_Renderer`+`SDL_Texture` |
| Framebuffer | `screenbuffer` = `ALLEGRO_BITMAP` u16, lock/unlock | buffer u16 cru (malloc), lock/unlock = no-op |
| Eventos | `al_get_next_event` | `SDL_PollEvent` |
| Input | `inputs_u.cpp` (teclado/joystick Allegro) | `SDL_GameController` (DualSense) |
| Áudio | `al_audio_stream` em `sound/sound.cpp` | `SDL_AudioDevice`/queue |
| Timing | timer Allegro, `fskipper.cpp` | `SDL_GetTicks`/contador + frameskip existente |
| Fonte/GUI/debugger | `g_*`,`app_*`,`skin*`,`desktop`,TTF | **compilado fora** |

## Fluxo de vídeo real (confirmado no código)
- VDP escreve pixels u16 em `g_screenbuffer_locked_region->data` (pitch).
- `Video_RefreshScreen()` → `Blit_Fullscreen()` copia `screenbuffer` → display e dá flip.
- `screenbuffer_1/2` fazem double-buffer com swap em `Video_RefreshScreen`.
- **Seam do porte:** representar `screenbuffer` como buffer u16 próprio e
  trocar `Blit_Fullscreen()` por `PAL_VideoPresent(pixels,w,h,pitch)`.

## Fatias de trabalho (ordem)
1. **PAL vídeo** — `platform/sdl2/pal_video.{h,cpp}`: janela/renderer/texture,
   `PAL_VideoPresent`. *(em andamento)*
2. **Representar screenbuffer sem Allegro** — buffer u16 + lock/unlock no-op;
   ligar `Blit_Fullscreen`/`Video_RefreshScreen` ao PAL.
3. **PAL input** — `SDL_GameController` → mapeamento para os ports do Meka.
4. **PAL áudio** — stream SDL2 alimentado pelo mixer PSG/FM.
5. **PAL timing/eventos** — `SDL_PollEvent`, quit, tempo de frame.
6. **Build PS5** — Makefile novo com lista reduzida de objetos (sem GUI/debugger),
   flags do ps5-payload-sdk, link SDL2 → `eboot.elf` + empacotar Data/ROM.

## Como testar
Cada fatia do PAL compila no host (SDL2 desktop) antes de cross-compilar,
para validar lógica sem precisar do PS5 a cada passo. Build final = ELF no SDK.

> **Como compilar (Fatia 6):**
> ```sh
> export PS5_PAYLOAD_SDK=/opt/ps5-payload-sdk   # ajuste ao seu SDK
> cd meka/srcs && make -f Makefile.ps5
> ```
> Traga os `undefined reference` do primeiro link — eles definem a Fatia 7.

## Estado
- [x] Exploração e arquitetura
- [x] Fatia 1 (PAL vídeo) — `platform/sdl2/pal_video.{h,cpp}` (backend SDL2 isolado)
- [x] Fatia 2 — PAL ligado ao Meka (vídeo):
      - `platform/sdl2/pal_framebuffer.h` — `screenbuffer` vira buffer u16 (RGB565); lock/unlock = no-op.
      - `platform/sdl2/compat_sdl2.h` — camada de migração: expõe os nomes de tipo/enum do Allegro ainda usados pelo núcleo (palette/VDP) sem a lib.
      - `platform/sdl2/video_sdl2.{h,cpp}` — display, present e eventos de quit via SDL2.
      - `system.h` — sob `MEKA_SDL2`, inclui PAL/compat em vez do Allegro.
      - `video.cpp` / `blit.cpp` — corpos Allegro guardados por `#ifndef MEKA_SDL2`; versões SDL2 sob `#ifdef MEKA_SDL2`. `Blit_Fullscreen → VideoSDL2_Present`.
      - Build **sem** `MEKA_SDL2` (Allegro no PC) permanece idêntico e compilável.
- [x] Fatia 3 — input DualSense (`SDL_GameController`):
      - `platform/sdl2/pal_input.{h,cpp}` — abre controles, mapeia DualSense → índices `INPUT_MAP_*` (D-pad/analógico, Cross=B1, Circle=B2, Options=Start, Share=Reset), hot-plug.
      - `inputs_u.cpp` — `Inputs_Sources_Update` SDL2 preenche `Map[].current_value` dos pads; teclado/mouse fora. `Inputs_Emulation_Update` (Map→bits) intacto.
      - `inputs_i.cpp` — `Inputs_Joystick_Init/Close` SDL2: cria 2 sources de pad (sem `meka.inp`) e inicia o PAL.
      - `compat_sdl2.h` — +`ALLEGRO_KEY_MAX`/`ALLEGRO_MOUSE_STATE` (globais do núcleo só compilam).
- [x] Fatia 4 — áudio PSG/FM via SDL2:
      - `platform/sdl2/pal_audio.{h,cpp}` — device SDL2 em modo fila (`SDL_QueueAudio`), s16 intercalado, teto de fila (~0,15 s) contra latência.
      - `sound/sound.cpp` — só a metade de **saída** era Allegro: `Sound_Init/Close`, `SoundStream_Create/Destroy/Update` guardados; ring buffer + render/pop intactos. Os 2 fluxos (PSG+FM) são **mixados em software** (`Sound_SDL2_MixOutput`, clamp s16) e enfileirados 1×/frame. Campos Allegro da struct e o `SoundDebugApp` (GUI) guardados.
      - `sound/sound_logging.cpp` — 3 chamadas de filesystem do Allegro trocadas por `stat`/`mkdir` sob SDL2.
      - Geradores (`psg.cpp`, `fmunit.cpp`, `s_misc.cpp`, `emu2413/*`, `vgm.cpp`, `wav.cpp`) são portáveis, sem mudança.
- [x] Fatia 5 — init/main loop/timing via SDL2:
      - `meka.cpp` — `Init_Allegro` SDL2 (`SDL_Init(EVENTS|TIMER)`, sem mouse, `g_display_event_queue=NULL`, imprime versão SDL); `Close_Allegro` → `SDL_Quit`; `Inputs_Joystick_Init` chamado sob `MEKA_JOYPAD || MEKA_SDL2`. Cores (`COLOR_BLACK/WHITE/DEBUG_BACKDROP`) via `al_map_rgb_f` (compat).
      - `fskipper.cpp` — timing SDL2: `SDL_GetTicks`/`SDL_Delay` para pacing na velocidade alvo, frameskip quando atrasado (teto 15) e contador de FPS por segundo. Globais/timers do Allegro guardados.
      - `misc.cpp` — `al_get_time()` → `SDL_GetTicks()/1000.0`; `al_destroy_display(g_display)` (Quit/Quit_Msg) → `VideoSDL2_ShutdownDisplay()`.
      - `mainloop.cpp` — linhas de debug `al_get_allegro_version`/`al_get_num_joysticks` guardadas (versão SDL via `SDL_GetVersion`); clear final de tela → `PAL_VideoClear(0,0,0)`.
- [x] Fatia 6 — Makefile PS5 (`meka/srcs/Makefile.ps5`):
      - Toolchain do `ps5-payload-sdk` (clang cross), `-DMEKA_SDL2 -D__PS5__ -DARCH_UNIX`, SDL2 via pkg-config (fallback `-lSDL2`), link `-lz -lm`.
      - Lista de objetos **reduzida** (player): núcleo portátil + casca SDL2 (PAL).
      - **Excluídos** (Allegro/GUI): `gui*`, `g_*`, `desktop`, `skin*`, `textbox`, `app_*`; debugger (`debug`, `debugger`, `debughelper`, `datadump`); `sound/fmeditor`; `allegro4to5`.
      - Saída: `meka_ps5.elf` em `obj_ps5/`.
- [x] Fatia 7 — resolver acoplamento restante com GUI/debugger — **ELF LINKADO**:
      - O núcleo retido chamava ~62 símbolos de GUI/debugger (ex.: `gamebox_resize_all`, `MemoryViewers_MediaReload`, `Debugger_Hook`, `menu_add_item`). Resolvidos em `platform/sdl2/stubs_gui.cpp` (stubs no-op + lógica não-GUI preservada, ex.: `Inputs_CFG_Peripheral_Change`).
      - Ambiente de build: **Docker** (`Dockerfile.ps5-sdk` → imagem `meka-ps5-sdk:latest`, Ubuntu 24.04 + clang/lld-18 + ps5-payload-sdk + SDL2 pacbrew), projeto montado de `X:`.
      - Comando: `MSYS_NO_PATHCONV=1 docker run --rm -v "X:/MEKA PS5":/work -w /work/meka/srcs meka-ps5-sdk:latest bash -c 'make -f Makefile.ps5 2>&1 | tee /work/build_ps5.log'`
      - **Saída: `meka_ps5.elf`** (3,6 MB) — ELF64 x86-64 DYN (shared object), entry point definido. Copiado para a raiz `X:\MEKA PS5\meka_ps5.elf`.
- [x] Fatia 8 — empacotar como **título de home PS5 (FSELF)** — **PACOTE GERADO**:
      - Rota escolhida: título nativo na home (ícone + fundo de seleção `pic0` + tela de loading `pic1`), não o loader websrv. Pipeline **BlackBearRevived** (`ps5-native-app-boilerplate`, vendorizado em `_vendor/bbr/`): Clang/lld-18 + gravador de FSELF próprio, gera `libc.prx` (sem SDK proprietário da Sony), SDL2+zlib via PacBrew.
      - Imagem Docker: `meka-ps5-fself:latest` (`Dockerfile.ps5-fself` = base + ninja/ccache/git).
      - Fontes do player copiados para `_vendor/bbr/.../app/` (whitelist, 79 `.cpp`); `.env` define `APP_SOURCE_DIR`, `PACBREW_PACKAGES="sdl2 zlib"`, `TITLE_ID=PPSA99923`, defines `MEKA_SDL2 __PS5__ ARCH_UNIX SDL_MAIN_HANDLED NDEBUG`.
      - Ajustes no núcleo: `sdsc.cpp` (`NULL`→`'\0'`), `file.cpp` (caminhos PS5: dados em `/app0/assets/meka`, graváveis em `/data/MekaPS5`), `meka.cpp` (`SDL_SetMainReady` + chama o seletor), novos `platform/sdl2/ps5_compat.cpp` (stubs `___mb_cur_max`/`nl_langinfo` p/ libiconv) e `platform/sdl2/rom_selector.cpp` (**menu SDL2 de ROM**, fonte 8x8 embutida).
      - **Saída: `out_ps5/PPSA99923/`** (`eboot.bin` 2,6 MB assinado + `sce_module/libc.prx` + `sce_sys` + `assets` com 3 ROMs e dados) e **`out_ps5/MekaPS5-PPSA99923.zip`** (15,7 MB). Integridade do FSELF: válida; assets BC7 validados.
      - Instalação: ver [`INSTALL_PS5.md`](INSTALL_PS5.md) (FTP → `/data/homebrew/PPSA99923/` + ShadowMountPlus).
- [ ] Fatia 9 — **teste em runtime no PS5** (não há console nesta máquina):
      - Verificar boot, seletor de ROM, vídeo/entrada/som; e se stubs que retornam ponteiro (`Skins_GetCurrentSkin()`→NULL) são desreferenciados. Usar klog (TCP 3232) em caso de crash.

> Nota: vídeo + input + áudio + init/loop/timing já convertidos. O build
> `MEKA_SDL2` agora cobre toda a casca de PC; falta só o Makefile PS5 (Fatia 6)
> montar a lista de objetos e linkar. Excluir do build do player (usam
> Allegro/GUI): `sound/fmeditor.cpp` e os módulos GUI (`app_*`, `skin*`, `desktop`, etc.).

## Fontes novas (para o Makefile PS5 da Fatia 6)
```
platform/sdl2/pal_video.cpp
platform/sdl2/video_sdl2.cpp
platform/sdl2/pal_input.cpp
platform/sdl2/pal_audio.cpp
```
(headers: pal_video.h, pal_framebuffer.h, compat_sdl2.h, video_sdl2.h, pal_input.h, pal_audio.h)

Arquivos do núcleo alterados (guardados por `MEKA_SDL2`, build Allegro intacto):
`system.h`, `video.cpp`, `blit.cpp`, `inputs_u.cpp`, `inputs_i.cpp`,
`sound/sound.cpp`, `sound/sound_logging.cpp`, `meka.cpp`, `fskipper.cpp`,
`misc.cpp`, `mainloop.cpp`.
