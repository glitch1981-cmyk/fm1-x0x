/* SPDX-License-Identifier: GPL-3.0-only */
/* The shared 303 LFO is a transient adapter: Depth=0 must preserve the native engine
 * sample-for-sample, each destination must modulate, and one 303 instance must not
 * advance another instance's phase. */
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "bass303.h"

#define N 8192u
static bass303_t base, test_a, test_b, test_ref;
static float ref[N], out[N], other[N], other_ref[N];

static void setup(bass303_t *b)
{
    bass303_init(b);
    bass303_set(b, BASS303_CUTOFF, 48);
    bass303_set(b, BASS303_RESO, 100);
    bass303_set(b, BASS303_ENVMOD, 85);
    bass303_set(b, BASS303_DECAY, 127);
    bass303_set(b, BASS303_TUNE, 64);
    bass303_note_on(b, 45, 0, 0);
}

static void render_one(bass303_t *b, float *dst, int chunked)
{
    uint32_t pos = 0;
    static const uint16_t chunks[] = {17, 31, 64, 7, 113, 29, 256, 43};
    unsigned ci = 0;
    while (pos < N) {
        uint32_t n = chunked ? chunks[ci++ % (sizeof chunks / sizeof chunks[0])] : 256u;
        if (n > N - pos) n = N - pos;
        bass303_render(b, dst + pos, (int)n);
        pos += n;
    }
}

static int differs(const float *a, const float *b)
{
    uint32_t i;
    for (i = 0; i < N; ++i)
        if (a[i] != b[i])
            return 1;
    return 0;
}

static void test_depth_zero_is_exact_noop(void)
{
    unsigned dest;
    setup(&base);
    render_one(&base, ref, 1);
    for (dest = X0X_LFO_PITCH; dest <= X0X_LFO_AMP; ++dest) {
        setup(&test_a);
        bass303_mod_lfo_set(&test_a, 127u, 0u, X0X_LFO_SQUARE,
                            (uint8_t)dest, 1u);
        render_one(&test_a, out, 1);
        assert(memcmp(ref, out, sizeof ref) == 0);
    }
}

static void test_each_destination_modulates(void)
{
    unsigned dest;
    for (dest = X0X_LFO_PITCH; dest <= X0X_LFO_AMP; ++dest) {
        setup(&test_a);
        bass303_mod_lfo_set(&test_a, 127u, 127u, X0X_LFO_SINE,
                            (uint8_t)dest, 1u);
        render_one(&test_a, out, 1);
        assert(differs(ref, out));
        for (uint32_t i = 0; i < N; ++i)
            assert(isfinite(out[i]));
    }
}

static void test_instances_are_independent(void)
{
    setup(&test_a);
    setup(&test_b);
    setup(&test_ref);
    bass303_mod_lfo_set(&test_a, 91u, 127u, X0X_LFO_TRIANGLE,
                        X0X_LFO_TIMBRE, 1u);
    bass303_mod_lfo_set(&test_b, 37u, 88u, X0X_LFO_SQUARE,
                        X0X_LFO_PITCH, 1u);
    bass303_mod_lfo_set(&test_ref, 37u, 88u, X0X_LFO_SQUARE,
                        X0X_LFO_PITCH, 1u);
    /* Rendering the first instance must not affect the second one's phase or output. */
    bass303_render(&test_a, out, 4096);
    bass303_render(&test_b, other, 4096);
    bass303_render(&test_ref, other_ref, 4096);
    assert(memcmp(other, other_ref, 4096u * sizeof(float)) == 0);
    assert(test_b.mod_lfo.phase == test_ref.mod_lfo.phase);
}

int main(void)
{
    test_depth_zero_is_exact_noop();
    test_each_destination_modulates();
    test_instances_are_independent();
    puts("303 shared LFO: Pitch/Filter/Amp, zero-depth identity, independent phase: ok");
    return 0;
}
