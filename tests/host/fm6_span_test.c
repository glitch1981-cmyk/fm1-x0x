/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <math.h>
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


static int16_t sine_table[1025];

static void test_operator_partition(void)
{
    int32_t input[32], reference[32], segmented[32];
    uint32_t i, split;
    for (i = 0; i <= 1024; ++i)
        sine_table[i] = (int16_t)lrint(sin((double)i * 6.283185307179586 / 1024.0) * 32767.0);
    for (i = 0; i < 32; ++i) {
        input[i] = (int32_t)((i * 7919u) & 0x1ffffu) - 65536;
        reference[i] = segmented[i] = (int32_t)(i * 12345u);
    }
    {
        int32_t gain = 120000, delta = fm6_span_gain_delta(120000, 900000);
        uint32_t phase = 0x12345678u, freq = 0x00123456u;
        for (i = 0; i < 32; ++i) {
            int32_t p, s;
            gain += delta;
            p = (int32_t)(phase + (uint32_t)input[i]);
            s = (int32_t)(((int64_t)fm6_span_sine(sine_table, (uint32_t)p) * gain) >> 15);
            reference[i] += s;
            phase += freq;
        }
    }
    for (split = 0; split <= 32; ++split) {
        for (i = 0; i < 32; ++i)
            segmented[i] = (int32_t)(i * 12345u);
        fm6_span_op_run(segmented, input, 0x12345678, 0x00123456,
                        120000, 900000, 0, split, 1, sine_table);
        fm6_span_op_run(segmented + split, input + split, 0x12345678, 0x00123456,
                        120000, 900000, split, 32 - split, 1, sine_table);
        for (i = 0; i < 32; ++i)
            assert(segmented[i] == reference[i]);
    }
    for (split = 1; split <= 32; ++split) {
        uint32_t offset = 0;
        for (i = 0; i < 32; ++i)
            segmented[i] = (int32_t)(i * 12345u);
        while (offset < 32) {
            uint32_t count = split;
            if (count > 32 - offset)
                count = 32 - offset;
            fm6_span_op_run(segmented + offset, input + offset,
                            0x12345678, 0x00123456, 120000, 900000,
                            offset, count, 1, sine_table);
            offset += count;
        }
        for (i = 0; i < 32; ++i)
            assert(segmented[i] == reference[i]);
    }
}


static void test_feedback_partition(void)
{
    int32_t reference[32], segmented[32];
    int32_t ref_fb[2] = { -123456, 789012 };
    int32_t seg_fb[2];
    uint32_t i, chunk;
    const int32_t phase = (int32_t)0x76543210u;
    const int32_t freq = 0x000f1234;
    const int32_t gain_start = 230000, gain_target = 910000;
    const int32_t shift = 3;
    int32_t gain = gain_start;
    int32_t delta = fm6_span_gain_delta(gain_start, gain_target);
    int32_t p = phase;

    for (i = 0; i <= 1024; ++i)
        sine_table[i] = (int16_t)lrint(sin((double)i * 6.283185307179586 / 1024.0) * 32767.0);

    /* Independent full-frame reference: upstream fm6_op_fb update order. */
    for (i = 0; i < 32; ++i) {
        int32_t mod = (ref_fb[0] + ref_fb[1]) >> (shift + 1);
        int32_t y;
        gain += delta;
        y = (int32_t)(((int64_t)fm6_span_sine(
            sine_table, (uint32_t)((uint32_t)p + (uint32_t)mod)) * gain) >> 15);
        reference[i] = (int32_t)(i * 4321u) + y;
        ref_fb[0] = ref_fb[1];
        ref_fb[1] = y;
        p = (int32_t)((uint32_t)p + (uint32_t)freq);
    }

    for (chunk = 1; chunk <= 32; ++chunk) {
        uint32_t offset = 0;
        seg_fb[0] = -123456;
        seg_fb[1] = 789012;
        for (i = 0; i < 32; ++i)
            segmented[i] = (int32_t)(i * 4321u);
        while (offset < 32) {
            uint32_t count = chunk;
            if (count > 32 - offset)
                count = 32 - offset;
            fm6_span_op_fb_run(segmented + offset, phase, freq,
                               gain_start, gain_target, seg_fb, shift,
                               offset, count, 1, sine_table);
            offset += count;
        }
        for (i = 0; i < 32; ++i)
            assert(segmented[i] == reference[i]);
        assert(seg_fb[0] == ref_fb[0]);
        assert(seg_fb[1] == ref_fb[1]);
    }
}


/* Independent full-frame reference based on Felucca fm6_core.c's
 * fm6_core_render(), fm6_op_run() and fm6_op_fb(). */
static const uint8_t reference_alg[32][6] = {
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

static int32_t reference_sine(uint32_t phase)
{
    const int16_t *p = &sine_table[(phase >> 14) & 1023u];
    return p[0] + (((p[1] - p[0]) * (int32_t)(phase & 0x3fffu)) >> 14);
}

static int reference_core_run(int32_t out[32],
                              const fm6_span_operator_t op[6],
                              uint32_t alg, int32_t fb[2], int32_t fb_shift)
{
    int32_t bus1[32], bus2[32];
    uint8_t has[3] = {0, 0, 0};
    uint32_t k, i;
    const uint8_t *route = reference_alg[alg & 31u];

    for (k = 0; k < 6; ++k) {
        uint32_t flags = route[k];
        uint32_t inbus = (flags >> 4) & 3u;
        uint32_t outbus = flags & 3u;
        int add = (flags & 4u) != 0;
        int32_t *dst = outbus == 0 ? out : outbus == 1 ? bus1 : bus2;
        int32_t gain = op[k].gain_start;
        int32_t delta = (op[k].gain_target - op[k].gain_start + 16) >> 5;
        if (op[k].gain_start >= 1120 || op[k].gain_target >= 1120) {
            if (!has[outbus])
                add = 0;
            if (inbus == 0 || !has[inbus]) {
                if ((flags & 0xc0u) == 0xc0u && fb_shift < 16) {
                    int32_t y0 = fb[0], y = fb[1];
                    uint32_t phase = (uint32_t)op[k].phase;
                    for (i = 0; i < 32; ++i) {
                        int32_t mod = (y0 + y) >> (fb_shift + 1);
                        gain += delta;
                        y0 = y;
                        y = (int32_t)(((int64_t)reference_sine(
                            phase + (uint32_t)mod) * gain) >> 15);
                        dst[i] = add ? dst[i] + y : y;
                        phase += (uint32_t)op[k].freq;
                    }
                    fb[0] = y0;
                    fb[1] = y;
                } else {
                    uint32_t phase = (uint32_t)op[k].phase;
                    for (i = 0; i < 32; ++i) {
                        gain += delta;
                        {
                            int32_t y = (int32_t)(((int64_t)reference_sine(phase) * gain) >> 15);
                            dst[i] = add ? dst[i] + y : y;
                        }
                        phase += (uint32_t)op[k].freq;
                    }
                }
            } else {
                const int32_t *mod = inbus == 1 ? bus1 : bus2;
                uint32_t phase = (uint32_t)op[k].phase;
                for (i = 0; i < 32; ++i) {
                    int32_t y;
                    gain += delta;
                    y = (int32_t)(((int64_t)reference_sine(
                        phase + (uint32_t)mod[i]) * gain) >> 15);
                    dst[i] = add ? dst[i] + y : y;
                    phase += (uint32_t)op[k].freq;
                }
            }
            has[outbus] = 1;
        } else if (!add) {
            has[outbus] = 0;
        }
    }
    return has[0] != 0;
}

static void test_algorithm_partition(void)
{
    fm6_span_operator_t ops[6];
    int32_t full[32], part[32], fb_full[2], fb_part[2];
    uint32_t alg, i, chunk;
    for (i = 0; i <= 1024; ++i)
        sine_table[i] = (int16_t)lrint(sin((double)i * 6.283185307179586 / 1024.0) * 32767.0);
    for (i = 0; i < 6; ++i) {
        ops[i].phase = (int32_t)(0x10203040u + i * 0x1234567u);
        ops[i].freq = (int32_t)(0x00032111u + i * 0x00017321u);
        ops[i].gain_start = 400000 + (int32_t)i * 50000;
        ops[i].gain_target = 850000 - (int32_t)i * 40000;
    }
    for (alg = 0; alg < 32; ++alg) {
        fb_full[0] = fb_part[0] = -98765;
        fb_full[1] = fb_part[1] = 123456;
        for (i = 0; i < 32; ++i)
            full[i] = part[i] = 0;
        reference_core_run(full, ops, alg, fb_full, 3);
        for (chunk = 1; chunk <= 32; ++chunk) {
            uint32_t offset = 0;
            fb_part[0] = -98765;
            fb_part[1] = 123456;
            for (i = 0; i < 32; ++i)
                part[i] = 0;
            while (offset < 32) {
                uint32_t count = chunk;
                if (count > 32 - offset)
                    count = 32 - offset;
                fm6_span_core_run(part + offset, ops, alg, fb_part, 3,
                                  offset, count, sine_table);
                offset += count;
            }
            for (i = 0; i < 32; ++i)
                assert(part[i] == full[i]);
            assert(fb_part[0] == fb_full[0]);
            assert(fb_part[1] == fb_full[1]);
        }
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
    /* A negative ramp must stay negative; unsigned promotion here used to
     * turn -39 into 134217689 and explode FM6 feedback on the next frame. */
    assert(fm6_span_gain_delta(741455, 740201) == -39);
    assert(fm6_span_gain_delta(32767, 65535) > 0);
    assert(fm6_span_gain_delta(65535, 32767) < 0);
    test_operator_partition();
    test_feedback_partition();
    test_algorithm_partition();
    puts("FM6 span gain ramp, operator, feedback and algorithm partitions: ok");
    return 0;
}
