#ifndef AUDIO_GRAPH_DRIVER_H
#define AUDIO_GRAPH_DRIVER_H
#include "graph_clock.h"
#include "transport.h"
#include <pipewire/pipewire.h>
#include <spa/node/io.h>

typedef struct
{
	struct pw_stream *stream;
	struct pw_loop *loop;
	struct spa_source *timer;
	struct spa_io_clock *clock;
	struct spa_io_position *position;
	struct spa_hook listener;
	transport_t *transport;
	uint64_t *produced;
	graph_clock_t timing;
	uint8_t active;
	uint8_t capture;
	uint8_t armed;
} graph_driver_t;

void graph_driver_init(graph_driver_t *__driver, struct pw_stream *__stream, transport_t *__transport, uint64_t *__produced, uint8_t __capture);
void graph_driver_wake(graph_driver_t *__driver);
void graph_driver_stop(graph_driver_t *__driver);
void graph_driver_destroy(graph_driver_t *__driver);
#endif
