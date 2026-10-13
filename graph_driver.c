#define _GNU_SOURCE
#include "include/graph_driver.h"
#include <stdio.h>
#include <string.h>

static void _graph_driver_arm(graph_driver_t *__driver, uint64_t __time)
{
	struct timespec _deadline = {(time_t)(__time / UINT64_C(1000000000)), (long)(__time % UINT64_C(1000000000))};
	pw_loop_update_timer(__driver->loop, __driver->timer, &_deadline, NULL, true);
	__driver->armed = 1;
}

static void _graph_driver_tick(void *__context, uint64_t __expirations)
{
	(void)__expirations;
	graph_driver_t *_driver = __context;
	_driver->armed = 0;
	if (!_driver->active || !pw_stream_is_driving(_driver->stream) || !transport_live(_driver->transport))
	{
		return;
	}
	uint32_t _rate = _driver->transport->rate;
	uint32_t _quantum = 256;
	if (_driver->position != NULL)
	{
		struct spa_io_clock *_position = &_driver->position->clock;
		if (_position->target_duration != 0 && _position->target_duration <= 8192)
		{
			_quantum = (uint32_t)_position->target_duration;
		}
		else if (_position->duration != 0 && _position->duration <= 8192)
		{
			_quantum = (uint32_t)_position->duration;
		}
		if (_position->target_rate.num == 1 && _position->target_rate.denom != 0)
		{
			_rate = _position->target_rate.denom;
		}
	}
	uint64_t _now = protocol_now();
	uint32_t _deviceRate = _driver->transport->rate;
	uint32_t _deviceFrames = (uint32_t)(((uint64_t)_quantum * _deviceRate + _rate - 1) / _rate);
	uint64_t _produced = __atomic_load_n(_driver->produced, __ATOMIC_ACQUIRE);
	uint64_t _accepted = __atomic_load_n(&_driver->transport->acceptedFrames, __ATOMIC_ACQUIRE);
	if (!_driver->transport->writeCredit)
	{
		_accepted = __atomic_load_n(&_driver->transport->playedFrames, __ATOMIC_ACQUIRE);
	}
	double _queued = (double)_produced - (double)_accepted;
	double _target = (double)_deviceRate / 50;
	double _error = _queued - _target;
	if (_driver->capture)
	{
		_queued = (double)ring_available(&_driver->transport->ring) / (_driver->transport->channels * _driver->transport->sampleBytes);
		_target = _driver->transport->prefillFrames;
		_error = _target - _queued;
		if (!__atomic_load_n(&_driver->transport->ready, __ATOMIC_ACQUIRE) || _queued < _deviceFrames)
		{
			/* Resume on real producer progress. Never invent captured PCM. */
			_driver->timing.next = 0;
			return;
		}
	}
	else if (_queued >= _target + _deviceFrames)
	{
		/* Device backpressure survives stalls and route transitions. */
		_driver->timing.next = 0;
		return;
	}
	uint64_t _position = _driver->timing.position;
	graph_clock_step(&_driver->timing, _now, _quantum, _rate, _error * _rate / _deviceRate);
	if (_driver->clock != NULL)
	{
		/* Only the data loop writes clock IO, before it triggers the graph. */
		_driver->clock->nsec = _driver->timing.next - (uint64_t)((double)_quantum * 1000000000.0 / (_rate * _driver->timing.correction));
		_driver->clock->rate = SPA_FRACTION(1, _rate);
		_driver->clock->position = _position;
		_driver->clock->duration = _quantum;
		_driver->clock->rate_diff = _driver->timing.correction;
		_driver->clock->next_nsec = _driver->timing.next;
		double _delay = _queued;
		if (!_driver->capture)
		{
			_delay = (double)_produced - (double)__atomic_load_n(&_driver->transport->playedFrames, __ATOMIC_ACQUIRE);
		}
		if (_delay < 0)
		{
			_delay = 0;
		}
		_driver->clock->delay = (int64_t)(_delay * _rate / _deviceRate);
	}
	/* Completion of an async client does not gate trigger_done. Each client
	 * gets a full device-clock quantum even when the FIFO has spare room. */
	pw_stream_trigger_process(_driver->stream);
	_graph_driver_arm(_driver, _driver->timing.next);
}

static int32_t _graph_driver_update(struct spa_loop *__loop, bool __async, uint32_t __sequence, const void *__data, size_t __size, void *__context)
{
	(void)__loop;
	(void)__async;
	(void)__sequence;
	(void)__size;
	graph_driver_t *_driver = __context;
	uint8_t _operation = *(const uint8_t *)__data;
	if (_operation == 1)
	{
		if (_driver->timer == NULL)
		{
			_driver->timer = pw_loop_add_timer(_driver->loop, _graph_driver_tick, _driver);
		}
		if (_driver->timer == NULL)
		{
			transport_fail_reason(_driver->transport, 14);
			return -1;
		}
		_driver->active = 1;
		if (!_driver->armed)
		{
			_graph_driver_arm(_driver, protocol_now() + 1);
		}
	}
	else
	{
		_driver->active = 0;
		_driver->armed = 0;
		if (_driver->timer != NULL)
		{
			pw_loop_update_timer(_driver->loop, _driver->timer, NULL, NULL, false);
			if (_operation == 2)
			{
				pw_loop_destroy_source(_driver->loop, _driver->timer);
				_driver->timer = NULL;
			}
		}
		uint64_t _position = _driver->timing.position;
		graph_clock_reset(&_driver->timing);
		_driver->timing.position = _position;
	}
	return 0;
}

typedef struct
{
	uint32_t id;
	void *data;
} graph_driver_io_t;

static int32_t _graph_driver_set_io(struct spa_loop *__loop, bool __async, uint32_t __sequence, const void *__data, size_t __size, void *__context)
{
	(void)__loop;
	(void)__async;
	(void)__sequence;
	(void)__size;
	graph_driver_t *_driver = __context;
	const graph_driver_io_t *_io = __data;
	if (_io->id == SPA_IO_Clock)
	{
		_driver->clock = _io->data;
		if (_driver->clock != NULL)
		{
			snprintf(_driver->clock->name, sizeof(_driver->clock->name), "api.android.%u", _driver->clock->id);
		}
	}
	else if (_io->id == SPA_IO_Position)
	{
		_driver->position = _io->data;
	}
	return 0;
}

static void _graph_driver_io(void *__context, uint32_t __id, void *__area, uint32_t __size)
{
	graph_driver_t *_driver = __context;
	if (__id != SPA_IO_Clock && __id != SPA_IO_Position)
	{
		return;
	}
	graph_driver_io_t _io = {__id, __area};
	if ((__id == SPA_IO_Clock && __size < sizeof(struct spa_io_clock)) || (__id == SPA_IO_Position && __size < sizeof(struct spa_io_position)))
	{
		_io.data = NULL;
	}
	struct pw_loop *_loop = pw_stream_get_data_loop(_driver->stream);
	if (_loop != NULL)
	{
		pw_loop_invoke(_loop, _graph_driver_set_io, 0, &_io, sizeof(_io), true, _driver);
	}
	else
	{
		_graph_driver_set_io(NULL, false, 0, &_io, sizeof(_io), _driver);
	}
}

static const struct pw_stream_events _graph_driver_events = {.version = PW_VERSION_STREAM_EVENTS, .io_changed = _graph_driver_io};

void graph_driver_init(graph_driver_t *__driver, struct pw_stream *__stream, transport_t *__transport, uint64_t *__produced, uint8_t __capture)
{
	memset(__driver, 0, sizeof(*__driver));
	__driver->stream = __stream;
	__driver->transport = __transport;
	__driver->produced = __produced;
	__driver->capture = __capture;
	graph_clock_reset(&__driver->timing);
	pw_stream_add_listener(__stream, &__driver->listener, &_graph_driver_events, __driver);
}

void graph_driver_wake(graph_driver_t *__driver)
{
	if (__driver->loop == NULL)
	{
		__driver->loop = pw_stream_get_data_loop(__driver->stream);
	}
	if (__driver->loop != NULL)
	{
		uint8_t _operation = 1;
		pw_loop_invoke(__driver->loop, _graph_driver_update, 0, &_operation, sizeof(_operation), false, __driver);
	}
}

void graph_driver_stop(graph_driver_t *__driver)
{
	if (__driver->loop != NULL)
	{
		uint8_t _operation = 0;
		pw_loop_invoke(__driver->loop, _graph_driver_update, 0, &_operation, sizeof(_operation), true, __driver);
	}
}

void graph_driver_destroy(graph_driver_t *__driver)
{
	if (__driver->loop != NULL)
	{
		uint8_t _operation = 2;
		pw_loop_invoke(__driver->loop, _graph_driver_update, 0, &_operation, sizeof(_operation), true, __driver);
	}
	spa_hook_remove(&__driver->listener);
}
