#ifndef AUDIO_GRAPH_CLOCK_H
#define AUDIO_GRAPH_CLOCK_H
#include <stdint.h>
#include <spa/utils/dll.h>

typedef struct
{
	struct spa_dll dll;
	uint64_t next;
	uint64_t position;
	uint32_t quantum;
	uint32_t rate;
	double correction;
} graph_clock_t;

void graph_clock_reset(graph_clock_t *__clock);
void graph_clock_step(graph_clock_t *__clock, uint64_t __now, uint32_t __quantum, uint32_t __rate, double __error);
#endif
