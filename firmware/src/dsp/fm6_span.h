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

/* Render one operator over a subrange of its original 32-sample control frame.
 * The sine table contains 1025 Q15 entries; phase is Q24 cycles. The caller
 * supplies local input/output arrays of length count. */
static inline int32_t fm6_span_sine(const int16_t *sine, uint32_t phase)
{
    const int16_t *s = &sine[(phase >> 14) & 1023u];
    return s[0] + (((s[1] - s[0]) * (int32_t)(phase & 0x3FFFu)) >> 14);
}

static inline void fm6_span_op_run(int32_t *out, const int32_t *in,
                                   int32_t phase, int32_t freq,
                                   int32_t gain_start, int32_t gain_target,
                                   uint32_t frame_offset, uint32_t count,
                                   int add, const int16_t *sine)
{
    int32_t delta, gain;
    uint32_t i;
    if (frame_offset > FM6_SPAN_FRAME)
        frame_offset = FM6_SPAN_FRAME;
    if (count > FM6_SPAN_FRAME - frame_offset)
        count = FM6_SPAN_FRAME - frame_offset;
    delta = fm6_span_gain_delta(gain_start, gain_target);
    gain = fm6_span_gain_seek(gain_start, delta, frame_offset);
    phase = (int32_t)((uint32_t)phase + (uint32_t)freq * frame_offset);
    for (i = 0; i < count; ++i) {
        int32_t p;
        gain += delta;
        p = (int32_t)((uint32_t)phase + (in ? (uint32_t)in[i] : 0u));
        {
            int32_t sample = (int32_t)(((int64_t)fm6_span_sine(sine, (uint32_t)p) * gain) >> 15);
            out[i] = add ? out[i] + sample : sample;
        }
        phase = (int32_t)((uint32_t)phase + (uint32_t)freq);
    }
}


/* Feedback operator subrange. fb[0:2] is the live two-sample delay line and
 * must be carried from one sequential call to the next. Unlike phase/gain,
 * feedback cannot be reconstructed from frame_offset without rendering the
 * preceding samples. Arithmetic and update order mirror fm6_op_fb(). */
static inline void fm6_span_op_fb_run(int32_t *out, int32_t phase, int32_t freq,
                                      int32_t gain_start, int32_t gain_target,
                                      int32_t *fb, int32_t shift,
                                      uint32_t frame_offset, uint32_t count,
                                      int add, const int16_t *sine)
{
    int32_t delta, gain;
    uint32_t i;
    if (frame_offset > FM6_SPAN_FRAME)
        frame_offset = FM6_SPAN_FRAME;
    if (count > FM6_SPAN_FRAME - frame_offset)
        count = FM6_SPAN_FRAME - frame_offset;
    delta = fm6_span_gain_delta(gain_start, gain_target);
    gain = fm6_span_gain_seek(gain_start, delta, frame_offset);
    phase = (int32_t)((uint32_t)phase + (uint32_t)freq * frame_offset);
    for (i = 0; i < count; ++i) {
        int32_t s = (fb[0] + fb[1]) >> (shift + 1);
        int32_t y;
        gain += delta;
        y = (int32_t)(((int64_t)fm6_span_sine(
            sine, (uint32_t)((uint32_t)phase + (uint32_t)s)) * gain) >> 15);
        out[i] = add ? out[i] + y : y;
        fb[0] = fb[1];
        fb[1] = y;
        phase = (int32_t)((uint32_t)phase + (uint32_t)freq);
    }
}
#endif
