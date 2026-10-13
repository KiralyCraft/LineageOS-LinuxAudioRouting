#define _GNU_SOURCE
#include "../include/graph_clock.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

int main(void)
{
	graph_clock_t _clock;
	graph_clock_reset(&_clock);
	uint64_t _now = UINT64_C(10000000000);
	for (uint32_t _index = 0; _index < 10000; ++_index)
	{
		graph_clock_step(&_clock, _now, 256, 48000, 0);
		assert(_clock.position == (uint64_t)(_index + 1) * 256);
		assert(_clock.next > _now + UINT64_C(5000000));
		_now = _clock.next;
	}
	/* A long delayed wake must not replay all of the missed cycles. */
	_now += UINT64_C(1000000000);
	graph_clock_step(&_clock, _now, 256, 48000, 0);
	assert(_clock.next > _now + UINT64_C(5000000));
	graph_clock_reset(&_clock);
	/* Simulate a faster independent DAC with coarsely batched observations.
	 * Queue occupancy must remain bounded over minutes, not drift to zero. */
	double _queued = 960.0;
	double _minimum = _queued;
	double _maximum = _queued;
	_now = UINT64_C(10000000000);
	for (uint32_t _index = 0; _index < 100000; ++_index)
	{
		double _observed = _queued + 48.0 * sin((double)_index);
		graph_clock_step(&_clock, _now, 256, 48000, _observed - 960.0);
		_queued += 256.0 - (_clock.next - _now) * 48000.0 * 1.0002 / 1000000000.0;
		assert(_clock.correction >= 0.995 && _clock.correction <= 1.005);
		assert(_queued > 480 && _queued < 1440);
		if (_queued < _minimum)
		{
			_minimum = _queued;
		}
		if (_queued > _maximum)
		{
			_maximum = _queued;
		}
		_now = _clock.next;
	}
	/* A rate/quantum change rebuilds the controller and keeps position. */
	uint64_t _position = _clock.position;
	graph_clock_step(&_clock, _now, 128, 44100, 0);
	assert(_clock.position == _position + 128);
	assert(_clock.rate == 44100 && _clock.quantum == 128);
	graph_clock_reset(&_clock);
	assert(_clock.next == 0 && _clock.position == 0 && _clock.correction == 1.0);
	printf("PASS paced clock, stall recovery, epoch reset, rate change and 200ppm device drift; queue %.2f..%.2f frames\n", _minimum, _maximum);
	return 0;
}
