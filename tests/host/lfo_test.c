/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "lfo.h"

static void test_rate_and_phase(void)
{
    x0x_lfo_t slow, fast;
    x0x_lfo_init(&slow, 0, 127, X0X_LFO_SINE, X0X_LFO_PITCH, 1);
    x0x_lfo_init(&fast, 127, 127, X0X_LFO_SINE, X0X_LFO_PITCH, 1);
    assert(slow.delta > 0u);
    assert(fast.delta > slow.delta);
    x0x_lfo_advance(&slow, 44100u);
    x0x_lfo_advance(&fast, 44100u);
    assert(slow.phase != 0u);
    assert(fast.phase != slow.phase);
}

static void test_waveforms(void)
{
    x0x_lfo_t lfo;
    uint32_t i;
    for (uint8_t wave = X0X_LFO_SINE; wave <= X0X_LFO_SQUARE; ++wave) {
        int32_t lo = 32767, hi = -32768;
        x0x_lfo_init(&lfo, 64, 127, wave, X0X_LFO_PITCH, 1);
        for (i = 0; i < 1024u; ++i) {
            int32_t v;
            lfo.phase = i << 22;
            v = x0x_lfo_value(&lfo);
            if (v < lo) lo = v;
            if (v > hi) hi = v;
        }
        assert(lo < -30000);
        assert(hi > 30000);
    }
}

static void test_depth_disable_and_clamp(void)
{
    x0x_lfo_t lfo;
    x0x_lfo_init(&lfo, 255u, 0u, 255u, 255u, 1u);
    assert(lfo.rate == 127u);
    assert(lfo.depth == 0u);
    assert(lfo.waveform == X0X_LFO_SINE);
    assert(lfo.destination == X0X_LFO_PITCH);
    assert(x0x_lfo_value(&lfo) == 0);
    lfo.depth = 127u;
    lfo.enabled = 0u;
    assert(x0x_lfo_value(&lfo) == 0);
    x0x_lfo_config(&lfo, 64u, 127u, X0X_LFO_SINE, X0X_LFO_AMP, 1u);
    assert(lfo.destination == X0X_LFO_AMP);
    assert(x0x_lfo_value_at(&lfo, lfo.phase) == x0x_lfo_value(&lfo));
    lfo.enabled = 1u;
    x0x_lfo_advance(&lfo, 1234u);
    assert(x0x_lfo_value(&lfo) != 0);
}

static void test_independent_instances_and_chunking(void)
{
    x0x_lfo_t a, b, whole, split;
    x0x_lfo_init(&a, 32, 127, X0X_LFO_TRIANGLE, X0X_LFO_PITCH, 1);
    x0x_lfo_init(&b, 96, 64, X0X_LFO_SQUARE, X0X_LFO_TIMBRE, 1);
    x0x_lfo_init(&whole, 55, 127, X0X_LFO_SINE, X0X_LFO_PITCH, 1);
    split = whole;
    x0x_lfo_advance(&a, 441u);
    assert(b.phase == 0u);
    assert(b.destination == X0X_LFO_TIMBRE);
    x0x_lfo_advance(&whole, 257u);
    x0x_lfo_advance(&split, 31u);
    x0x_lfo_advance(&split, 128u);
    x0x_lfo_advance(&split, 98u);
    assert(whole.phase == split.phase);
    assert(x0x_lfo_value(&whole) == x0x_lfo_value(&split));
}

int main(void)
{
    test_rate_and_phase();
    test_waveforms();
    test_depth_disable_and_clamp();
    test_independent_instances_and_chunking();
    puts("shared LFO utility: ok");
    return 0;
}
