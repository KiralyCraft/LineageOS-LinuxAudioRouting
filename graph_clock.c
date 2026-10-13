#define _GNU_SOURCE
#include "include/graph_clock.h"
#include <string.h>

void graph_clock_reset(graph_clock_t *__clock)
{
	memset(__clock, 0, sizeof(*__clock));
	spa_dll_init(&__clock->dll);
	__clock->correction = 1.0;
}

void graph_clock_step(graph_clock_t *__clock, uint64_t __now, uint32_t __quantum, uint32_t __rate, double __error)
{
	if (__quantum == 0 || __rate == 0)
	{
		return;
	}
	if (__clock->quantum != __quantum || __clock->rate != __rate)
	{
		spa_dll_init(&__clock->dll);
		spa_dll_set_bw(&__clock->dll, SPA_DLL_BW_MAX, __quantum, __rate);
		__clock->quantum = __quantum;
		__clock->rate = __rate;
	}
	/* The device consumes/produces the FIFO at its own rate. Follow that
	 * clock with PipeWire's DLL, rather than running several graph cycles
	 * immediately whenever a batched hardware notification arrives. */
	if (__error > (double)__quantum)
	{
		__error = __quantum;
	}
	else if (__error < -(double)__quantum)
	{
		__error = -(double)__quantum;
	}
	__clock->correction = spa_dll_update(&__clock->dll, __error);
	if (__clock->correction < 0.995)
	{
		__clock->correction = 0.995;
	}
	else if (__clock->correction > 1.005)
	{
		__clock->correction = 1.005;
	}
	/* Bound integral windup during startup, a stopped device or starvation. */
	__clock->dll.z3 = 1.0 - __clock->correction - __clock->dll.z2;
	uint64_t _period = (uint64_t)((double)__quantum * 1000000000.0 / (__rate * __clock->correction));
	if (__clock->next == 0 || __now > __clock->next + _period / 2)
	{
		/* Missed cycles are not a license to burst/replay stale deadlines. */
		__clock->next = __now;
	}
	__clock->next += _period;
	__clock->position += __quantum;
}
