/* SPDX-License-Identifier: GPL-3.0-only
 * Part-shared FM6 LFO clock. The audio adapter splits work at its 32-sample
 * boundaries independently of each voice's own control-frame origin.
 */
#ifndef X0X_FM6_PART_CLOCK_H
#define X0X_FM6_PART_CLOCK_H

#include <stdint.h>
#include "fm6_lfo.h"
#include "fm6_span.h"

typedef struct {
    fm6_lfo_t lfo;
    int32_t value;
    int32_t delay;
    uint8_t pos;
    uint8_t rsv[3];
} fm6_part_clock_t;

static inline void fm6_part_clock_tick(fm6_part_clock_t *clock,
                                       const int16_t *sine)
{
    clock->value = fm6_lfo_sample(&clock->lfo, sine);
    clock->delay = fm6_lfo_delay(&clock->lfo);
}

static inline void fm6_part_clock_init(fm6_part_clock_t *clock,
                                       const uint8_t *patch,
                                       const uint32_t lfo_delta[100],
                                       uint32_t lfo_unit,
                                       const int16_t *sine)
{
    clock->pos = 0;
    fm6_lfo_reset(&clock->lfo, patch, lfo_delta, lfo_unit);
    fm6_part_clock_tick(clock, sine);
}

/* Samples remaining until the next shared LFO/control tick. */
static inline uint32_t fm6_part_clock_remaining(const fm6_part_clock_t *clock)
{
    return FM6_SPAN_FRAME - clock->pos;
}

/* Advance by no more than the remaining part-frame samples. The caller must
 * split rendering at remaining() before calling this function. */
static inline void fm6_part_clock_advance(fm6_part_clock_t *clock,
                                          uint32_t samples,
                                          const int16_t *sine)
{
    uint32_t remaining = fm6_part_clock_remaining(clock);
    if (samples > remaining)
        samples = remaining;
    clock->pos = (uint8_t)(clock->pos + samples);
    if (clock->pos == FM6_SPAN_FRAME) {
        clock->pos = 0;
        fm6_part_clock_tick(clock, sine);
    }
}

/* Felucca's note-on LFO reset is part-wide. Refresh the shared control value
 * immediately; other voices see it on their next voice-frame preparation. */
static inline void fm6_part_clock_key(fm6_part_clock_t *clock,
                                      const int16_t *sine)
{
    fm6_lfo_key(&clock->lfo);
    clock->pos = 0;
    fm6_part_clock_tick(clock, sine);
}

#endif
