#include "include/playback_buffer.h"

void playback_buffer_init(playback_buffer_t *__buffer, int32_t __burst, int32_t __capacity, int32_t __size, int32_t __xruns)
{
	__buffer->burst = __burst;
	__buffer->capacity = __capacity;
	__buffer->size = __size;
	__buffer->xruns = __xruns;
}

int32_t playback_buffer_observe(playback_buffer_t *__buffer, int32_t __xruns)
{
	if (__xruns < 0 || __buffer->burst <= 0 || __buffer->size <= 0 || __buffer->capacity <= 0)
	{
		return 0;
	}
	int32_t _previous = __buffer->xruns;
	__buffer->xruns = __xruns;
	if (__xruns <= _previous || __buffer->size >= __buffer->capacity)
	{
		return 0;
	}
	int64_t _size = (int64_t)__buffer->size + __buffer->burst;
	if (_size > __buffer->capacity)
	{
		_size = __buffer->capacity;
	}
	return (int32_t)_size;
}
