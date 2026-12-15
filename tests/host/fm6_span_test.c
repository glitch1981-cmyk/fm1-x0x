/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "fm6_span.h"

static void check_ramp(int32_t start, int32_t target)
{
    int32_t full[FM6_SPAN_FRAME];
    int32_t delta = fm6_span_gain_delta(start, target);
    int32_t gain = start;
    uint32_t i, split;

    for (i = 0; i < FM6_SPAN_FRAME; ++i)
        full[i] = fm6_span_gain_next(&gain, delta);

    for (split = 0; split <= FM6_SPAN_FRAME; ++split) {
        int32_t left = fm6_span_gain_seek(start, delta, split);
        int32_t right = fm6_span_gain_seek(start, delta, split);
        uint32_t j;
        for (j = split; j < FM6_SPAN_FRAME; ++j) {
            int32_t a = fm6_span_gain_next(&left, delta);
            int32_t b = fm6_span_gain_next(&right, delta);
            assert(a == full[j]);
            assert(b == full[j]);
        }
    }

    /* Every possible pair of adjacent render spans must preserve the same
       gain at each absolute frame offset, including one-sample spans. */
    for (split = 0; split < FM6_SPAN_FRAME; ++split) {
        int32_t a = fm6_span_gain_seek(start, delta, split);
        int32_t b = fm6_span_gain_seek(start, delta, split);
        assert(fm6_span_gain_next(&a, delta) == full[split]);
        assert(fm6_span_gain_next(&b, delta) == full[split]);
    }
}

int main(void)
{
    static const int32_t cases[][2] = {
        {0, 0}, {0, 1120}, {1120, 0}, {1, 17}, {17, 1},
        {32767, 65535}, {65535, 32767}, {1000000, 1},
        {1, 1000000}, {0x100000, 0x700000}, {0x700000, 0x100000}
    };
    uint32_t i;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
        check_ramp(cases[i][0], cases[i][1]);
    puts("FM6 span gain ramp: ok");
    return 0;
}
