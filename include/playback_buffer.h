#ifndef AUDIO_PLAYBACK_BUFFER_H
#define AUDIO_PLAYBACK_BUFFER_H
#include <stdint.h>

typedef struct
{
	int32_t burst;
	int32_t capacity;
	int32_t size;
	int32_t xruns;
} playback_buffer_t;

void playback_buffer_init(playback_buffer_t *__buffer, int32_t __burst, int32_t __capacity, int32_t __size, int32_t __xruns);
int32_t playback_buffer_observe(playback_buffer_t *__buffer, int32_t __xruns);
#endif
