/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "fm6_pitch.h"

static void test_log_frequency(void)
{
    assert(fm6_note_logfreq(0, 0) == FM6_LOGF0);
    assert(fm6_note_logfreq(16, 0) > FM6_LOGF0);
    assert(fm6_note_logfreq(32, 0) > fm6_note_logfreq(16, 0));
    assert(fm6_note_logfreq(16, 100) > fm6_note_logfreq(16, 0));
}

static void test_exp2_and_frequency(void)
{
    uint32_t table[1025] = {0};
    unsigned i;
    for (i = 0; i <= 1024; ++i)
        table[i] = (uint32_t)(((uint64_t)(1u << 30) * i) / 2048u);
    assert(fm6_exp2(0, table) == (1 << 24));
    assert(fm6_exp2(1 << 24, table) == (1 << 25));
    assert(fm6_freq(-1, table, 24932282u) == 0);
    assert(fm6_freq(0, table, 24932282u) > 0);
}

static void test_operator_pitch_modes(void)
{
    uint8_t op[FM6_FP_OP] = {0};
    uint16_t detune[128];
    int32_t fine[100];
    unsigned i;
    for (i = 0; i < 128; ++i)
        detune[i] = 100;
    for (i = 0; i < 100; ++i)
        fine[i] = 200;

    op[FM6_FP_MODE] = 0;
    op[FM6_FP_DET] = 8;
    op[FM6_FP_FC] = 1;
    op[FM6_FP_FF] = 1;
    assert(fm6_osc_base(op, 60, 50, detune, fine) == 350);

    op[FM6_FP_MODE] = 1;
    op[FM6_FP_DET] = 8;
    op[FM6_FP_FC] = 2;
    op[FM6_FP_FF] = 3;
    assert(fm6_osc_base(op, 60, 50, detune, fine) ==
           ((4458616 * 203) >> 3) + 13457);
}

static void test_scaling_helpers(void)
{
    uint8_t op[FM6_FP_OP] = {0};
    int32_t lo, hi;
    op[FM6_FP_BP] = 60;
    op[FM6_FP_LD] = 20;
    op[FM6_FP_RD] = 20;
    op[FM6_FP_LC] = 0;
    op[FM6_FP_RC] = 3;
    lo = fm6_scale_level(24, op);
    hi = fm6_scale_level(96, op);
    assert(lo != hi);
    assert(fm6_scale_rate(60, 7) >= 0);
    assert(fm6_scale_vel(0, 7) <= fm6_scale_vel(127, 7));
}

int main(void)
{
    test_log_frequency();
    test_exp2_and_frequency();
    test_operator_pitch_modes();
    test_scaling_helpers();
    puts("FM6 fixed-point pitch and operator scaling helpers: ok");
    return 0;
}
