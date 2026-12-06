//-----------------------------------------------------------------------------
// MEKA PS5 - platform/sdl2/pal_input.cpp
// Input via scePad CRU (nativo), nao via SDL_GameController.
//
// Motivo: o backend de joystick do SDL (PacBrew) importa sceUserService* e
// scePad* assim como o de teclado; num titulo nativo FSELF esses modulos de
// firmware nao resolvem em runtime pelo SDL (GOT=0 -> salto para 0x0). O
// caminho validado (device-tested) para input nativo e usar scePad direto:
//   sceUserServiceInitialize -> sceUserServiceGetInitialUser
//   -> scePadInit -> scePadOpen(user, STANDARD, 0, NULL)
//   -> por frame: scePadReadState(handle, &data)
//
// Mapeamento para um controle SMS/GG (2 botoes):
//   Direcoes : D-pad OU analogico esquerdo (com zona morta)
//   BUTTON1  : Cross       [tambem Square]
//   BUTTON2  : Circle      [tambem Triangle]
//   START    : Options
//   RESET    : L1+R1 (combinacao; nao ha "Share" no scePad padrao)
//-----------------------------------------------------------------------------
#ifdef MEKA_SDL2

#include "pal_input.h"
#include "ps5_log.h"
#include <SDL.h>
#include <stdint.h>
#include <string.h>

//=============================================================================
// Declaracoes scePad / sceUserService (o SDK nao traz headers; ABI publica).
//=============================================================================
extern "C" {
    int sceUserServiceInitialize(const void* params);
    int sceUserServiceTerminate(void);
    int sceUserServiceGetInitialUser(int32_t* userId);
    int scePadInit(void);
    int scePadOpen(int32_t userId, int32_t type, int32_t index, const void* param);
    int scePadClose(int32_t handle);
    int scePadReadState(int32_t handle, void* data);
}

// Mascaras de botao (ScePadButtonDataOffset - PS4/PS5)
#define SCE_PAD_BTN_L3        0x00000002u
#define SCE_PAD_BTN_R3        0x00000004u
#define SCE_PAD_BTN_OPTIONS   0x00000008u
#define SCE_PAD_BTN_UP        0x00000010u
#define SCE_PAD_BTN_RIGHT     0x00000020u
#define SCE_PAD_BTN_DOWN      0x00000040u
#define SCE_PAD_BTN_LEFT      0x00000080u
#define SCE_PAD_BTN_L2        0x00000100u
#define SCE_PAD_BTN_R2        0x00000200u
#define SCE_PAD_BTN_L1        0x00000400u
#define SCE_PAD_BTN_R1        0x00000800u
#define SCE_PAD_BTN_TRIANGLE  0x00001000u
#define SCE_PAD_BTN_CIRCLE    0x00002000u
#define SCE_PAD_BTN_CROSS     0x00004000u
#define SCE_PAD_BTN_SQUARE    0x00008000u

#define SCE_PAD_PORT_TYPE_STANDARD  0

#define PAL_STICK_CENTER   128
#define PAL_STICK_DEADZONE 48   // ~threshold em torno do centro (0..255)

namespace {

bool     s_user_service_owned = false;
int32_t  s_user_id  = -1;
int32_t  s_pad      = -1;    // handle do scePadOpen (<0 = invalido)

// Buffer generoso para ScePadData (struct real ~ 100 bytes); evita overflow.
alignas(16) uint8_t s_state[256];
uint32_t s_buttons = 0;
uint8_t  s_lx = PAL_STICK_CENTER, s_ly = PAL_STICK_CENTER;

inline bool Btn(uint32_t mask) { return (s_buttons & mask) != 0; }

} // namespace

void PAL_InputInit(void)
{
    // 1) User Service -> usuario logado
    MekaPS5_Logf("[pad] PAL_InputInit inicio");
    int r = sceUserServiceInitialize(NULL);
    // r==0: inicializamos; outro codigo pode significar "ja inicializado" -> ok.
    s_user_service_owned = (r == 0);
    MekaPS5_Logf("[pad] sceUserServiceInitialize -> 0x%08X", (unsigned)r);
    SDL_Log("[PAL/pad] sceUserServiceInitialize -> 0x%08X", (unsigned)r);

    s_user_id = -1;
    r = sceUserServiceGetInitialUser(&s_user_id);
    MekaPS5_Logf("[pad] sceUserServiceGetInitialUser -> 0x%08X (user=%d)", (unsigned)r, (int)s_user_id);
    SDL_Log("[PAL/pad] sceUserServiceGetInitialUser -> 0x%08X (user=%d)", (unsigned)r, (int)s_user_id);

    // 2) Pad
    r = scePadInit();
    MekaPS5_Logf("[pad] scePadInit -> 0x%08X", (unsigned)r);
    SDL_Log("[PAL/pad] scePadInit -> 0x%08X", (unsigned)r);

    s_pad = scePadOpen(s_user_id, SCE_PAD_PORT_TYPE_STANDARD, 0, NULL);
    MekaPS5_Logf("[pad] scePadOpen(user=%d) -> handle 0x%08X", (int)s_user_id, (unsigned)s_pad);
    SDL_Log("[PAL/pad] scePadOpen(user=%d) -> handle 0x%08X", (int)s_user_id, (unsigned)s_pad);

    memset(s_state, 0, sizeof(s_state));
    s_buttons = 0;
    s_lx = s_ly = PAL_STICK_CENTER;
}

void PAL_InputUpdate(void)
{
    if (s_pad < 0)
    {
        s_buttons = 0;
        s_lx = s_ly = PAL_STICK_CENTER;
        return;
    }

    memset(s_state, 0, sizeof(s_state));
    int r = scePadReadState(s_pad, s_state);
    if (r == 0)
    {
        // ScePadData: buttons@0 (u32), leftStick.x@4, leftStick.y@5
        memcpy(&s_buttons, s_state + 0, sizeof(uint32_t));
        s_lx = s_state[4];
        s_ly = s_state[5];
    }
    else
    {
        s_buttons = 0;
        s_lx = s_ly = PAL_STICK_CENTER;
    }
}

int PAL_InputDigital(int player, int map_index)
{
    // So ha um pad (player 0) no player "so jogar".
    if (player != 0 || s_pad < 0)
        return 0;

    const int lx = (int)s_lx - PAL_STICK_CENTER;
    const int ly = (int)s_ly - PAL_STICK_CENTER;

    switch (map_index)
    {
    case PAL_PAD_UP:
        return (Btn(SCE_PAD_BTN_UP)    || ly < -PAL_STICK_DEADZONE) ? 1 : 0;
    case PAL_PAD_DOWN:
        return (Btn(SCE_PAD_BTN_DOWN)  || ly >  PAL_STICK_DEADZONE) ? 1 : 0;
    case PAL_PAD_LEFT:
        return (Btn(SCE_PAD_BTN_LEFT)  || lx < -PAL_STICK_DEADZONE) ? 1 : 0;
    case PAL_PAD_RIGHT:
        return (Btn(SCE_PAD_BTN_RIGHT) || lx >  PAL_STICK_DEADZONE) ? 1 : 0;
    case PAL_PAD_BUTTON1:
        return (Btn(SCE_PAD_BTN_CROSS)  || Btn(SCE_PAD_BTN_SQUARE))   ? 1 : 0;
    case PAL_PAD_BUTTON2:
        return (Btn(SCE_PAD_BTN_CIRCLE) || Btn(SCE_PAD_BTN_TRIANGLE)) ? 1 : 0;
    case PAL_PAD_START:
        return Btn(SCE_PAD_BTN_OPTIONS) ? 1 : 0;
    case PAL_PAD_RESET:
        return (Btn(SCE_PAD_BTN_L1) && Btn(SCE_PAD_BTN_R1)) ? 1 : 0;
    case PAL_PAD_TRIANGLE:
        return Btn(SCE_PAD_BTN_TRIANGLE) ? 1 : 0;
    case PAL_PAD_CIRCLE:
        return Btn(SCE_PAD_BTN_CIRCLE) ? 1 : 0;
    default:
        return 0;
    }
}

int PAL_InputNumControllers(void)
{
    return (s_pad >= 0) ? 1 : 0;
}

void PAL_InputShutdown(void)
{
    if (s_pad >= 0)
    {
        scePadClose(s_pad);
        s_pad = -1;
    }
    if (s_user_service_owned)
    {
        sceUserServiceTerminate();
        s_user_service_owned = false;
    }
}

#endif // MEKA_SDL2
