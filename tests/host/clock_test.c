/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <math.h>
#include "clock.h"
int main(void)
{
    master_clock_t c;
    int i;
    clock_init(&c);
    assert(fabsf(clock_tempo(&c) - 125.0f) < 0.01f);
    assert(clock_tempo_steady(&c) == 125.0f);
    c.bpm = 98.0f;
    assert(fabsf(clock_tempo(&c) - 98.0f) < 0.01f);
    for (i = 0; i < 24; i++) {
        clock_advance(&c, 919);
        clock_external_tick(&c);
        assert(clock_advance(&c, 0) == 0);
        assert(clock_take_ticks(&c) == 1);
        clock_consume_tick(&c);
    }
    assert(c.external);
    assert(fabsf(clock_tempo(&c) - 120.0f) < 1.0f);
    assert(fabsf(clock_tempo_steady(&c) - 120.0f) < 1.0f);
    assert(clock_advance(&c, 22050) == 0);
    assert(clock_advance(&c, 1) == 1);
    assert(!c.external);
    assert(fabsf(clock_tempo(&c) - 98.0f) < 0.01f);
    assert(fabsf(clock_tempo_steady(&c) - 98.0f) < 0.01f);
    return 0;
}
