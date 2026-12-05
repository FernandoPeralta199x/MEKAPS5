//-----------------------------------------------------------------------------
// MEKA PS5 - platform/sdl2/pal_audio.cpp
// Audio via SDL2, modo fila (SDL_QueueAudio). Saida s16 intercalada.
// A mistura PSG+FM e feita no sound.cpp; aqui so abrimos o device e enfileiramos.
//-----------------------------------------------------------------------------
#ifdef MEKA_SDL2

#include "pal_audio.h"
#include <SDL.h>

namespace {

SDL_AudioDeviceID s_dev = 0;
int  s_channels = 2;
int  s_sample_rate = 44100;

// Teto da fila (~0,15 s) para limitar latencia; acima disso, descartamos.
uint32_t s_queue_cap_bytes = 0;

} // namespace

int PAL_AudioInit(int sample_rate, int channels)
{
    if (SDL_WasInit(SDL_INIT_AUDIO) == 0)
    {
        if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0)
        {
            SDL_Log("[PAL] SDL_InitSubSystem(AUDIO) falhou: %s", SDL_GetError());
            return 1;
        }
    }

    SDL_AudioSpec want, have;
    SDL_zero(want);
    want.freq     = sample_rate;
    want.format   = AUDIO_S16SYS;
    want.channels = (Uint8)channels;
    want.samples  = 1024;        // tamanho do buffer do device
    want.callback = NULL;        // modo fila (push)

    s_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (s_dev == 0)
    {
        SDL_Log("[PAL] SDL_OpenAudioDevice falhou: %s", SDL_GetError());
        return 2;
    }

    s_channels     = have.channels;
    s_sample_rate  = have.freq;
    s_queue_cap_bytes = (uint32_t)(s_sample_rate * s_channels * (int)sizeof(int16_t) * 15 / 100);

    SDL_PauseAudioDevice(s_dev, 0); // comeca a tocar
    return 0;
}

void PAL_AudioQueue(const int16_t* samples, int frame_count)
{
    if (s_dev == 0 || samples == NULL || frame_count <= 0)
        return;

    // Evita crescer latencia: se a fila ja esta cheia, descarta este bloco.
    if (SDL_GetQueuedAudioSize(s_dev) > s_queue_cap_bytes)
        return;

    const Uint32 bytes = (Uint32)frame_count * s_channels * (Uint32)sizeof(int16_t);
    SDL_QueueAudio(s_dev, samples, bytes);
}

uint32_t PAL_AudioQueuedBytes(void)
{
    return (s_dev != 0) ? SDL_GetQueuedAudioSize(s_dev) : 0;
}

void PAL_AudioClear(void)
{
    if (s_dev != 0)
        SDL_ClearQueuedAudio(s_dev);
}

void PAL_AudioShutdown(void)
{
    if (s_dev != 0)
    {
        SDL_CloseAudioDevice(s_dev);
        s_dev = 0;
    }
}

#endif // MEKA_SDL2
