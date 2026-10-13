#include "../include/playback_buffer.h"
#include <assert.h>
#include <stdio.h>

int main(void)
{
	playback_buffer_t _buffer;
	playback_buffer_init(&_buffer, 96, 1536, 192, 2);
	assert(playback_buffer_observe(&_buffer, 2) == 0);
	assert(playback_buffer_observe(&_buffer, -1) == 0);
	assert(playback_buffer_observe(&_buffer, 3) == 288);
	/* A failed device resize must not pretend that the size changed. */
	assert(_buffer.size == 192);
	assert(playback_buffer_observe(&_buffer, 3) == 0);
	_buffer.size = 288;
	assert(playback_buffer_observe(&_buffer, 100) == 384);
	_buffer.size = 1500;
	assert(playback_buffer_observe(&_buffer, 101) == 1536);
	_buffer.size = 1536;
	assert(playback_buffer_observe(&_buffer, 102) == 0);
	assert(playback_buffer_observe(&_buffer, 0) == 0);
	puts("PASS native playback tuning: burst increments, capacity, unsupported and reset counters, applied-size ownership");
	return 0;
}
