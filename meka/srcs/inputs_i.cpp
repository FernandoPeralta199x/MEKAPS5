//-----------------------------------------------------------------------------
// MEKA - inputs_i.c
// Inputs Initialization - Code
//-----------------------------------------------------------------------------

#include "shared.h"
#include "inputs_i.h"
#include "inputs_f.h"
#include "inputs_u.h"
#include "lightgun.h"
#include "periph.h"
#include "rapidfir.h"
#ifdef MEKA_SDL2
#include "platform/sdl2/pal_input.h"
#include <string.h>
#endif

//-----------------------------------------------------------------------------
// Forward declaration
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Functions
//-----------------------------------------------------------------------------

void    Inputs_Init()
{
    // Keyboard
    Inputs.KeyPressedQueue = NULL;

    // Sources
    Inputs_Sources_Init();

    // Peripheral
    Peripherals_Init();

    // Load Inputs Sources List
    Load_Inputs_Src_List();
}

#ifdef MEKA_SDL2

// PS5/SDL2: inicializa o DualSense e garante 2 sources de joypad (sem meka.inp).
void    Inputs_Joystick_Init()
{
    PAL_InputInit();

    int pad_count = 0;
    for (int i = 0; i < Inputs.Sources_Max; i++)
        if (Inputs.Sources[i]->type == INPUT_SRC_TYPE_JOYPAD)
            pad_count++;

    for (int p = pad_count; p < 2; p++)
    {
        char* name = (char*)malloc(16);
        snprintf(name, 16, "SDL Pad %d", p + 1);

        t_input_src* src = Inputs_Sources_Add(name);
        src->type                = INPUT_SRC_TYPE_JOYPAD;
        src->flags               = INPUT_SRC_FLAGS_DIGITAL;
        src->enabled             = TRUE;
        src->player              = p;              // 0 = jogador 1, 1 = jogador 2
        src->Connection_Port     = p;
        src->Connected_and_Ready = TRUE;
    }
}

void    Inputs_Joystick_Close()
{
    PAL_InputShutdown();
}

#endif // MEKA_SDL2

#if defined(MEKA_JOYPAD) && !defined(MEKA_SDL2)

void    Inputs_Joystick_Init()
{
    int     i;
    int     num_joy;
    bool    found = FALSE;

    for (i = 0; i < Inputs.Sources_Max; i++)
    {
        t_input_src *src = Inputs.Sources[i];
        if (src->type == INPUT_SRC_TYPE_JOYPAD)
        {
            found = TRUE;
            break;
        }
    }
    if (found == FALSE)
        return;

    // There is at least one joypad so we'll launch initialization
    ConsolePrint(Msg_Get(MSG_Inputs_Joy_Init));

    if (!al_install_joystick() || ((num_joy = al_get_num_joysticks()) == 0))
    {
        ConsolePrint(Msg_Get(MSG_Inputs_Joy_Init_None));
        ConsolePrint("\n");
        return;
    }
    ConsolePrintf (Msg_Get(MSG_Inputs_Joy_Init_Found), num_joy);
    ConsolePrint("\n");

    // Flag available devices "connected and ready"
    for (i = 0; i < Inputs.Sources_Max; i++)
    {
        t_input_src *src = Inputs.Sources[i];
        if (src->type == INPUT_SRC_TYPE_JOYPAD)
            if (src->Connection_Port < num_joy)
                src->Connected_and_Ready = TRUE;
    }
}

void    Inputs_Joystick_Close()
{
    al_uninstall_joystick();
}

#endif // MEKA_JOYPAD

//-----------------------------------------------------------------------------

