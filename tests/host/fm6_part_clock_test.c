/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "fm6_part_clock.h"
#include "fm6_pitch.h"

static int16_t sine[1025];

int main(void)
{
    uint8_t patch[FM6_FP_SIZE] = {0};
    uint32_t delta[100] = {0};
    fm6_part_clock_t clock;
    int32_t first;
    delta[0] = 0x40000000u;
    patch[FM6_FP_LFS] = 0;
    patch[FM6_FP_LFD] = 99;
    patch[FM6_FP_LKS] = 1;
    patch[FM6_FP_LFW] = 0;

    memset(&clock, 0, sizeof(clock));
    fm6_part_clock_init(&clock, patch, delta, 10u, sine);
    first = clock.value;
    assert(clock.pos == 0);
    assert(fm6_part_clock_remaining(&clock) == 32u);

    fm6_part_clock_advance(&clock, 16u, sine);
    assert(clock.pos == 16u);
    assert(clock.value == first);
    assert(fm6_part_clock_remaining(&clock) == 16u);

    fm6_part_clock_advance(&clock, 16u, sine);
    assert(clock.pos == 0u);
    assert(clock.value != first);
    assert(fm6_part_clock_remaining(&clock) == 32u);

    fm6_part_clock_advance(&clock, 7u, sine);
    assert(clock.pos == 7u);
    fm6_part_clock_key(&clock, sine);
    assert(clock.pos == 0u);
    assert(clock.lfo.phase == (uint32_t)(0x7fffffffu + delta[0]));
    assert(fm6_part_clock_remaining(&clock) == 32u);

    puts("FM6 part-shared LFO clock and event reset: ok");
    return 0;
}
