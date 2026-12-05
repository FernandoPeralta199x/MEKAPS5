//-----------------------------------------------------------------------------
// MEKA - fskipper.c
// Frame Skipper - Code
//-----------------------------------------------------------------------------

#include "shared.h"
#include "fskipper.h"
#ifdef MEKA_SDL2
#include <SDL.h>
#endif

//-----------------------------------------------------------------------------
// Data
//-----------------------------------------------------------------------------

t_fskipper              fskipper;
#ifdef MEKA_SDL2
static double           s_frame_period_ms = 1000.0 / 60.0;  // periodo do frame alvo
static double           s_next_due_ms = 0.0;                // quando o proximo frame "vence"
static Uint32           s_fps_last_ms = 0;                  // marca do contador de 1s
#else
ALLEGRO_TIMER*          g_timer_throttle = NULL;
ALLEGRO_EVENT_QUEUE*    g_timer_throttle_event_queue = NULL;
ALLEGRO_TIMER*          g_timer_seconds = NULL;
ALLEGRO_EVENT_QUEUE*    g_timer_seconds_event_queue = NULL;
#endif

//-----------------------------------------------------------------------------
// Functions
//-----------------------------------------------------------------------------

void    Frame_Skipper_Init_Values()
{
    fskipper.Mode                       = FRAMESKIP_MODE_THROTTLED;
    fskipper.Throttled_Speed            = 60;
    fskipper.Throttled_Frame_Elapsed    = 0;
    fskipper.Unthrottled_Frameskip      = 1;
    fskipper.Unthrottled_Counter        = 0;
    fskipper.Show_Current_Frame         = TRUE;
    fskipper.FPS                        = 0.0f;
    fskipper.FPS_Display                = FALSE;
    fskipper.FPS_SecondsElapsed         = 0;
    fskipper.FPS_FrameCountAccumulator  = 0;
}

#ifdef MEKA_SDL2

void    Frame_Skipper_Init()
{
    s_frame_period_ms = 1000.0 / (double)fskipper.Throttled_Speed;
    s_next_due_ms     = (double)SDL_GetTicks();
    s_fps_last_ms     = SDL_GetTicks();
}

bool Frame_Skipper()
{
    if (fskipper.Mode == FRAMESKIP_MODE_THROTTLED)
    {
        const double period = s_frame_period_ms;

        // Bloqueia ate o proximo frame "vencer" (pacing na velocidade alvo).
        double now = (double)SDL_GetTicks();
        if (now < s_next_due_ms)
        {
            const double wait = s_next_due_ms - now;
            if (wait > 0.0)
                SDL_Delay((Uint32)wait);
            now = (double)SDL_GetTicks();
        }

        // Quantos periodos de frame ja venceram (estamos atrasados?).
        int elapsed = (int)((now - s_next_due_ms) / period) + 1;
        if (elapsed < 1) elapsed = 1;
        if (elapsed > 15) { elapsed = 1; s_next_due_ms = now; } // atraso enorme: nao congela
        s_next_due_ms += period * elapsed;

        fskipper.Throttled_Frame_Elapsed = elapsed;
        if (fskipper.Throttled_Frame_Elapsed-- > 1)
            return FALSE; // pula este frame (atrasados)
    }
    else
    {
        if (fskipper.Unthrottled_Counter < fskipper.Unthrottled_Frameskip)
        {
            fskipper.Unthrottled_Counter ++;
            return FALSE;
        }
        fskipper.Unthrottled_Counter = 1;
    }

    // Contador de FPS (1 em 1 segundo)
    const Uint32 now_fps = SDL_GetTicks();
    while ((Uint32)(now_fps - s_fps_last_ms) >= 1000)
    {
        fskipper.FPS_SecondsElapsed++;
        s_fps_last_ms += 1000;
    }

    fskipper.FPS_FrameCountAccumulator++;
    if (fskipper.FPS_SecondsElapsed > 0)
    {
        fskipper.FPS = (float)fskipper.FPS_FrameCountAccumulator / (float)fskipper.FPS_SecondsElapsed;
        fskipper.FPS_SecondsElapsed = 0;
        fskipper.FPS_FrameCountAccumulator = 0;
    }
    return TRUE;
}

#else

void    Frame_Skipper_Init()
{
    // Throttle
    g_timer_throttle = al_create_timer(1.0f/(float)fskipper.Throttled_Speed);
    g_timer_throttle_event_queue = al_create_event_queue();
    al_register_event_source(g_timer_throttle_event_queue, al_get_timer_event_source(g_timer_throttle));
    al_start_timer(g_timer_throttle);

    // FPS Counter
    g_timer_seconds = al_create_timer(1.0f);
    g_timer_seconds_event_queue = al_create_event_queue();
    al_register_event_source(g_timer_seconds_event_queue, al_get_timer_event_source(g_timer_seconds));
    al_start_timer(g_timer_seconds);
}

bool Frame_Skipper()
{
    if (fskipper.Mode == FRAMESKIP_MODE_THROTTLED)
    {
        // Auto frame-skipping
        ALLEGRO_EVENT timer_event;
        while (al_get_next_event(g_timer_throttle_event_queue, &timer_event))
            if (timer_event.type == ALLEGRO_EVENT_TIMER)
                fskipper.Throttled_Frame_Elapsed++;

        while (fskipper.Throttled_Frame_Elapsed == 0)
        {
            // Blocking
            al_wait_for_event(g_timer_throttle_event_queue, &timer_event);
            if (timer_event.type == ALLEGRO_EVENT_TIMER)
                fskipper.Throttled_Frame_Elapsed++;
        }

        // If retard is too high, force drawing a frame so it doesn't freeze
        // It is also good since huge delay (+1/4th second) will not be catched
        if (fskipper.Throttled_Frame_Elapsed > 15)
        {
            fskipper.Throttled_Frame_Elapsed = 1;
        }

        // Skip next frame if we have more than one to go (we're late)
        // Else don't skip
        if (fskipper.Throttled_Frame_Elapsed -- > 1)
            return FALSE;
    }
    else
    {
        // Skip Standard_Counter-1 frames every Standard_Counter frames
        if (fskipper.Unthrottled_Counter < fskipper.Unthrottled_Frameskip)
        {
            fskipper.Unthrottled_Counter ++;
            return FALSE;
        }
        fskipper.Unthrottled_Counter = 1;
    }

    // Poll FPS timer
    ALLEGRO_EVENT timer_event;
    while (al_get_next_event(g_timer_seconds_event_queue, &timer_event))
    {
        switch (timer_event.type)
        {
        case ALLEGRO_EVENT_TIMER:
            if (timer_event.timer.source == g_timer_seconds)
            {
                fskipper.FPS_SecondsElapsed ++;
                break;
            }
            break;
        }
    }

    // Compute FPS if a new second has elapsed
    fskipper.FPS_FrameCountAccumulator++;
    if (fskipper.FPS_SecondsElapsed > 0)
    {
        //int elapsed = (int)(cycle_current - fskipper.FPS_LastComputedTime);
        //int fps = (fskipper.Frame_Rendered * cycle_per_second + (cycle_per_second / 2)) / elapsed;
        //fskipper.FPS = fps;
        //Msg(MSGT_DEBUG, "Frame_Rendered = %d, FPS = %d", fskipper.Frame_Rendered, fskipper.FPS);
        fskipper.FPS = (float)fskipper.FPS_FrameCountAccumulator / (float)fskipper.FPS_SecondsElapsed;
        fskipper.FPS_SecondsElapsed = 0;
        fskipper.FPS_FrameCountAccumulator = 0;
    }

    // Will show next frame
    return TRUE;
}

#endif // MEKA_SDL2

void Frame_Skipper_Switch()
{
    if (fskipper.Mode == FRAMESKIP_MODE_THROTTLED)
    {
        fskipper.Mode = FRAMESKIP_MODE_UNTHROTTLED;
        fskipper.Unthrottled_Counter = 1;
    }
    else
    {
        fskipper.Mode = FRAMESKIP_MODE_THROTTLED;
        fskipper.Throttled_Frame_Elapsed = 0;
    }
    Frame_Skipper_Show();
}

void Frame_Skipper_Configure (int v)
{
    switch (fskipper.Mode)
    {
    case FRAMESKIP_MODE_THROTTLED:
        {
            fskipper.Throttled_Speed += (v * 10);
            fskipper.Throttled_Speed = Clamp(fskipper.Throttled_Speed, 10, 400);            // Range 10->400 Hz
#ifdef MEKA_SDL2
            s_frame_period_ms = 1000.0 / (double)fskipper.Throttled_Speed;
#else
            al_set_timer_speed(g_timer_throttle, 1.0f/(float)fskipper.Throttled_Speed);
#endif
            Sound_UpdateClockSpeed();
            break;
        }
    case FRAMESKIP_MODE_UNTHROTTLED:
        {
            fskipper.Unthrottled_Frameskip += v;
            fskipper.Unthrottled_Frameskip = Clamp(fskipper.Unthrottled_Frameskip, 1, 9);   // Range 1/1 to 1/9
            break;
        }
    }
    Frame_Skipper_Show();
}

void    Frame_Skipper_Show()
{
    if (fskipper.Mode == FRAMESKIP_MODE_THROTTLED)
        Msg(MSGT_USER, Msg_Get(MSG_Frameskip_Auto), fskipper.Throttled_Speed);
    else
        Msg(MSGT_USER, Msg_Get(MSG_Frameskip_Standard), fskipper.Unthrottled_Frameskip);
}

void    Frame_Skipper_Switch_FPS_Counter()
{
    fskipper.FPS_Display = !fskipper.FPS_Display;
    if (fskipper.FPS_Display)
        Msg(MSGT_USER, "%s", Msg_Get(MSG_FPS_Counter_Enabled));
    else
        Msg(MSGT_USER, "%s", Msg_Get(MSG_FPS_Counter_Disabled));
}

//-----------------------------------------------------------------------------

