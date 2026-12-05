//-----------------------------------------------------------------------------
// MEKA PS5 - platform/sdl2/pal_audio.h
// Camada de plataforma (PAL) de audio, backend SDL2 (saida unica por fila).
// O Meka gera 2 fluxos (PSG + FM); a mistura e feita em software e enfileirada.
//-----------------------------------------------------------------------------
#ifndef PAL_AUDIO_H
#define PAL_AUDIO_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Abre o dispositivo de audio (s16 intercalado). Retorna 0 em sucesso.
int  PAL_AudioInit(int sample_rate, int channels);

// Enfileira 'frame_count' amostras (cada uma com 'channels' s16).
// Descarta se a fila ja estiver cheia (evita latencia em fast-forward).
void PAL_AudioQueue(const int16_t* samples, int frame_count);

// Bytes atualmente na fila de saida.
uint32_t PAL_AudioQueuedBytes(void);

// Esvazia a fila (ex.: ao pausar/mutar).
void PAL_AudioClear(void);

void PAL_AudioShutdown(void);

#ifdef __cplusplus
}
#endif

#endif // PAL_AUDIO_H
