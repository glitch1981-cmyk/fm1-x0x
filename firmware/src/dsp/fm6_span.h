/* SPDX-License-Identifier: GPL-3.0-only
 * FM6 arbitrary-span gain ramp helpers for X0X.
 *
 * The original FM6 kernel increments gain before rendering each sample.
 * Keep seek as repeated addition so segmented rendering has exactly the
 * same integer sequence as the original 32-sample loop.
 */
#ifndef X0X_FM6_SPAN_H
#define X0X_FM6_SPAN_H

#include <stdint.h>

#define FM6_SPAN_FRAME 32u
#define FM6_SPAN_SHIFT 5u

static inline int32_t fm6_span_gain_delta(int32_t start, int32_t target)
{
    return (target - start + (FM6_SPAN_FRAME >> 1)) >> FM6_SPAN_SHIFT;
}

static inline int32_t fm6_span_gain_seek(int32_t start, int32_t delta, uint32_t offset)
{
    uint32_t i;
    int32_t gain = start;
    if (offset > FM6_SPAN_FRAME)
        offset = FM6_SPAN_FRAME;
    for (i = 0; i < offset; ++i)
        gain += delta;
    return gain;
}

static inline int32_t fm6_span_gain_next(int32_t *gain, int32_t delta)
{
    *gain += delta;
    return *gain;
}

#endif
