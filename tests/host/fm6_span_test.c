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
    uint32_t i, chunk;

    for (i = 0; i < FM6_SPAN_FRAME; ++i)
        full[i] = fm6_span_gain_next(&gain, delta);

    /* Recreate every possible fixed chunk size from an absolute frame offset. */
    for (chunk = 1; chunk <= FM6_SPAN_FRAME; ++chunk) {
        uint32_t offset;
        for (offset = 0; offset < FM6_SPAN_FRAME; offset += chunk) {
            uint32_t count = chunk;
            uint32_t j;
            int32_t segmented;
            if (count > FM6_SPAN_FRAME - offset)
                count = FM6_SPAN_FRAME - offset;
            segmented = fm6_span_gain_seek(start, delta, offset);
            for (j = 0; j < count; ++j)
                assert(fm6_span_gain_next(&segmented, delta) == full[offset + j]);
        }
    }

    /* Every one-sample offset is independently addressable. */
    for (i = 0; i < FM6_SPAN_FRAME; ++i) {
        int32_t at = fm6_span_gain_seek(start, delta, i);
        assert(fm6_span_gain_next(&at, delta) == full[i]);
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
