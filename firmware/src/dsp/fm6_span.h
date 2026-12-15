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

/* Felucca/msfa's 32 DX7 algorithms. Operator 0 is the sixth DX7 operator.
 * Bits encode input bus, output bus, add-to-bus and feedback routing. */
static const uint8_t fm6_span_alg[32][6] = {
    {0xc1,0x11,0x11,0x14,0x01,0x14}, {0x01,0x11,0x11,0x14,0xc1,0x14},
    {0xc1,0x11,0x14,0x01,0x11,0x14}, {0xc1,0x11,0x94,0x01,0x11,0x14},
    {0xc1,0x14,0x01,0x14,0x01,0x14}, {0xc1,0x94,0x01,0x14,0x01,0x14},
    {0xc1,0x11,0x05,0x14,0x01,0x14}, {0x01,0x11,0xc5,0x14,0x01,0x14},
    {0x01,0x11,0x05,0x14,0xc1,0x14}, {0x01,0x05,0x14,0xc1,0x11,0x14},
    {0xc1,0x05,0x14,0x01,0x11,0x14}, {0x01,0x05,0x05,0x14,0xc1,0x14},
    {0xc1,0x05,0x05,0x14,0x01,0x14}, {0xc1,0x05,0x11,0x14,0x01,0x14},
    {0x01,0x05,0x11,0x14,0xc1,0x14}, {0xc1,0x11,0x02,0x25,0x05,0x14},
    {0x01,0x11,0x02,0x25,0xc5,0x14}, {0x01,0x11,0x11,0xc5,0x05,0x14},
    {0xc1,0x14,0x14,0x01,0x11,0x14}, {0x01,0x05,0x14,0xc1,0x14,0x14},
    {0x01,0x14,0x14,0xc1,0x14,0x14}, {0xc1,0x14,0x14,0x14,0x01,0x14},
    {0xc1,0x14,0x14,0x01,0x14,0x04}, {0xc1,0x14,0x14,0x14,0x04,0x04},
    {0xc1,0x14,0x14,0x04,0x04,0x04}, {0xc1,0x05,0x14,0x01,0x14,0x04},
    {0x01,0x05,0x14,0xc1,0x14,0x04}, {0x04,0xc1,0x11,0x14,0x01,0x14},
    {0xc1,0x14,0x01,0x14,0x04,0x04}, {0x04,0xc1,0x11,0x14,0x04,0x04},
    {0xc1,0x14,0x04,0x04,0x04,0x04}, {0xc4,0x04,0x04,0x04,0x04,0x04}
};

#define FM6_SPAN_THRESH 1120
typedef struct {
    int32_t phase, freq, gain_start, gain_target;
} fm6_span_operator_t;

/* Render one algorithm over a portion of a control frame. Operator phases and
 * gain endpoints are frame-origin values; fb is persistent across sequential
 * calls. The two modulation buses are scratch and are rebuilt for this span. */
static inline int fm6_span_core_run(int32_t *out, const fm6_span_operator_t op[6],
                                    uint32_t alg, int32_t fb[2], int32_t fb_shift,
                                    uint32_t frame_offset, uint32_t count,
                                    const int16_t *sine)
{
    int32_t bus1[FM6_SPAN_FRAME], bus2[FM6_SPAN_FRAME];
    uint8_t has[3] = {0, 0, 0};
    const uint8_t *a = fm6_span_alg[alg & 31u];
    uint32_t k, i;
    if (frame_offset > FM6_SPAN_FRAME)
        frame_offset = FM6_SPAN_FRAME;
    if (count > FM6_SPAN_FRAME - frame_offset)
        count = FM6_SPAN_FRAME - frame_offset;
    for (k = 0; k < 6u; ++k) {
        uint32_t f = a[k], inbus = (f >> 4) & 3u, outbus = f & 3u;
        int add = (f & 4u) != 0;
        int32_t *dst = outbus ? (outbus == 1u ? bus1 : bus2) : out;
        int32_t g1 = op[k].gain_start;
        int32_t g2 = op[k].gain_target;
        if (g1 >= FM6_SPAN_THRESH || g2 >= FM6_SPAN_THRESH) {
            if (!has[outbus])
                add = 0;
            if (inbus && has[inbus]) {
                const int32_t *mod = inbus == 1u ? bus1 : bus2;
                fm6_span_op_run(dst, mod, op[k].phase, op[k].freq, g1, g2,
                                frame_offset, count, add, sine);
            } else if ((f & 0xc0u) == 0xc0u && fb_shift < 16) {
                fm6_span_op_fb_run(dst, op[k].phase, op[k].freq, g1, g2,
                                   fb, fb_shift, frame_offset, count, add, sine);
            } else {
                fm6_span_op_run(dst, 0, op[k].phase, op[k].freq, g1, g2,
                                frame_offset, count, add, sine);
            }
            has[outbus] = 1;
        } else if (!add) {
            has[outbus] = 0;
        }
    }
    if (has[0])
        return 1;
    (void)i;
    return 0;
}

#endif
