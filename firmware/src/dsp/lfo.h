/* SPDX-License-Identifier: GPL-3.0-only */
/* Small reusable modulation LFO. Each instrument owns its own state/configuration. */
#ifndef X0X_LFO_H
#define X0X_LFO_H

#include <stdint.h>
#include "fastmath.h"

#define X0X_LFO_SAMPLE_RATE 44100u

enum { X0X_LFO_SINE, X0X_LFO_TRIANGLE, X0X_LFO_SQUARE };
enum { X0X_LFO_PITCH, X0X_LFO_TIMBRE, X0X_LFO_AMP };

typedef struct {
    uint32_t phase;
    uint32_t delta;
    uint8_t rate;
    uint8_t depth;
    uint8_t waveform;
    uint8_t destination;
    uint8_t enabled;
    uint8_t reserved[3];
} x0x_lfo_t;

/* Rate 0..127 spans 0.05..12.75 Hz in 0.1 Hz steps. The phase increment is
 * per audio sample, so arbitrary render chunk sizes preserve phase exactly. */
static inline uint32_t x0x_lfo_rate_delta(uint8_t rate)
{
    uint64_t millihz;
    if (rate > 127u)
        rate = 127u;
    millihz = 50u + (uint64_t)rate * 100u;
    return (uint32_t)((millihz << 32) /
                      ((uint64_t)1000u * X0X_LFO_SAMPLE_RATE));
}

static inline void x0x_lfo_config(x0x_lfo_t *lfo, uint8_t rate,
                                  uint8_t depth, uint8_t waveform,
                                  uint8_t destination, uint8_t enabled)
{
    if (rate > 127u) rate = 127u;
    if (depth > 127u) depth = 127u;
    if (waveform > X0X_LFO_SQUARE) waveform = X0X_LFO_SINE;
    if (destination > X0X_LFO_AMP) destination = X0X_LFO_PITCH;
    lfo->rate = rate;
    lfo->depth = depth;
    lfo->waveform = waveform;
    lfo->destination = destination;
    lfo->enabled = (uint8_t)(enabled != 0u);
    lfo->delta = x0x_lfo_rate_delta(rate);
}

static inline void x0x_lfo_init(x0x_lfo_t *lfo, uint8_t rate,
                                uint8_t depth, uint8_t waveform,
                                uint8_t destination, uint8_t enabled)
{
    lfo->phase = 0;
    lfo->reserved[0] = lfo->reserved[1] = lfo->reserved[2] = 0;
    x0x_lfo_config(lfo, rate, depth, waveform, destination, enabled);
}

/* Bipolar Q15 modulation at an arbitrary phase. Disabled and Depth=0 are exact zero operations. */
static inline int32_t x0x_lfo_value_at(const x0x_lfo_t *lfo, uint32_t phase)
{
    int32_t value;
    if (!lfo->enabled || !lfo->depth)
        return 0;
    switch (lfo->waveform) {
    case X0X_LFO_TRIANGLE: {
        uint32_t p = phase >> 15;
        value = p < 65536u ? (int32_t)p - 32768
                           : 98303 - (int32_t)p;
        break;
    }
    case X0X_LFO_SQUARE:
        value = (phase & 0x80000000u) ? -32768 : 32767;
        break;
    default:
        value = (int32_t)(fm_sin_turns((float)phase *
                                      (1.0f / 4294967296.0f)) * 32767.0f);
        break;
    }
    return (value * (int32_t)lfo->depth) / 127;
}

static inline int32_t x0x_lfo_value(const x0x_lfo_t *lfo)
{
    return x0x_lfo_value_at(lfo, lfo->phase);
}

static inline void x0x_lfo_advance(x0x_lfo_t *lfo, uint32_t samples)
{
    lfo->phase += (uint32_t)((uint64_t)lfo->delta * samples);
}

#endif
