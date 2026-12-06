//-----------------------------------------------------------------------------
// MEKA PS5 - platform/sdl2/pal_input.h
// Camada de plataforma (PAL) de input, backend SDL_GameController (DualSense).
// Entrega o estado digital ja no formato dos indices INPUT_MAP_* do Meka.
//-----------------------------------------------------------------------------
#ifndef PAL_INPUT_H
#define PAL_INPUT_H

#ifdef __cplusplus
extern "C" {
#endif

// Indices digitais, iguais aos INPUT_MAP_* do Meka (inputs.h):
//   0 UP, 1 DOWN, 2 LEFT, 3 RIGHT, 4 BUTTON1, 5 BUTTON2, 6 PAUSE/START, 7 RESET
#define PAL_PAD_UP        0
#define PAL_PAD_DOWN      1
#define PAL_PAD_LEFT      2
#define PAL_PAD_RIGHT     3
#define PAL_PAD_BUTTON1   4
#define PAL_PAD_BUTTON2   5
#define PAL_PAD_START     6
#define PAL_PAD_RESET     7
#define PAL_PAD_MAP_MAX   8

// Botoes extra, so para a UI do player (seletor). Fora do range INPUT_MAP_*
// usado pelo core, para nao colidir.
#define PAL_PAD_TRIANGLE  100
#define PAL_PAD_CIRCLE    101

// Inicializa o subsistema de controle e abre os controles conectados.
void PAL_InputInit(void);

// Atualiza estado dos controles e trata conectar/desconectar (hot-plug).
// Chamar uma vez por frame, antes de ler o estado.
void PAL_InputUpdate(void);

// Estado digital de um botao mapeado (0/1) para o jogador (0 ou 1).
// map_index: um dos PAL_PAD_* acima. Jogador sem controle retorna 0.
int  PAL_InputDigital(int player, int map_index);

// Quantos controles estao atualmente conectados.
int  PAL_InputNumControllers(void);

void PAL_InputShutdown(void);

#ifdef __cplusplus
}
#endif

#endif // PAL_INPUT_H
