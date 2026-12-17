/* SPDX-License-Identifier: GPL-3.0-only */
/* Selected-voice 909 shared-LFO adapter tests. */
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "drum909.h"

#define N 8192u
static drum909_t base, mod, other, other_ref;
static float ref[N], out[N], other_out[N], other_ref_out[N];

static void set_drive_max(drum909_t *d, int voice)
{
    for (int i = 0; i < drum909_nparams(voice); ++i) {
        const x0x_param_t *p = drum909_param(voice, i);
        if (p && strcmp(p->name, "Drive") == 0) {
            drum909_set(d, voice, i, p->max);
            return;
        }
    }
}

static void setup(drum909_t *d, int voice)
{
    drum909_init(d);
    set_drive_max(d, voice);
    drum909_trigger(d, voice, 1.0f);
}

static void render_all(drum909_t *d, float *dst)
{
    uint32_t pos = 0;
    while (pos < N) {
        uint32_t n = N - pos < 256u ? N - pos : 256u;
        drum909_render(d, dst + pos, 0, 0, (int)n);
        pos += n;
    }
}

static int differs(const float *a, const float *b)
{
    for (uint32_t i = 0; i < N; ++i)
        if (a[i] != b[i])
            return 1;
    return 0;
}

static void test_zero_depth_is_exact_noop(void)
{
    for (int voice = 0; voice < DR_NUM; ++voice) {
        setup(&base, voice);
        memset(ref, 0, sizeof ref);
        render_all(&base, ref);
        for (unsigned dest = X0X_LFO_PITCH; dest <= X0X_LFO_AMP; ++dest) {
            setup(&mod, voice);
            drum909_mod_lfo_set(&mod, voice, 127u, 0u, X0X_LFO_SQUARE,
                                (uint8_t)dest, 1u);
            memset(out, 0, sizeof out);
            render_all(&mod, out);
            assert(memcmp(ref, out, sizeof ref) == 0);
        }
    }
}

static void test_selected_voice_destinations(void)
{
    for (int voice = 0; voice < DR_NUM; ++voice) {
        setup(&base, voice);
        memset(ref, 0, sizeof ref);
        render_all(&base, ref);
        for (unsigned dest = X0X_LFO_PITCH; dest <= X0X_LFO_AMP; ++dest) {
            setup(&mod, voice);
            drum909_mod_lfo_set(&mod, voice, 127u, 127u, X0X_LFO_SINE,
                                (uint8_t)dest, 1u);
            memset(out, 0, sizeof out);
            render_all(&mod, out);
            assert(differs(ref, out));
            for (uint32_t i = 0; i < N; ++i)
                assert(isfinite(out[i]));
        }
    }
}

static void test_lfo_does_not_broadcast(void)
{
    setup(&base, DR_SD);
    setup(&mod, DR_SD);
    drum909_mod_lfo_set(&mod, DR_BD, 127u, 127u, X0X_LFO_SINE,
                        X0X_LFO_AMP, 1u);
    memset(ref, 0, sizeof ref);
    memset(out, 0, sizeof out);
    render_all(&base, ref);
    render_all(&mod, out);
    assert(memcmp(ref, out, sizeof ref) == 0);
}

static void test_instances_are_independent(void)
{
    setup(&mod, DR_BD);
    setup(&other, DR_SD);
    setup(&other_ref, DR_SD);
    drum909_mod_lfo_set(&mod, DR_BD, 127u, 127u, X0X_LFO_TRIANGLE,
                        X0X_LFO_PITCH, 1u);
    drum909_mod_lfo_set(&other, DR_SD, 41u, 91u, X0X_LFO_SQUARE,
                        X0X_LFO_AMP, 1u);
    drum909_mod_lfo_set(&other_ref, DR_SD, 41u, 91u, X0X_LFO_SQUARE,
                        X0X_LFO_AMP, 1u);
    memset(out, 0, sizeof out);
    drum909_render(&mod, out, 0, 0, 4096);
    memset(other_out, 0, sizeof other_out);
    memset(other_ref_out, 0, sizeof other_ref_out);
    drum909_render(&other, other_out, 0, 0, 4096);
    drum909_render(&other_ref, other_ref_out, 0, 0, 4096);
    assert(memcmp(other_out, other_ref_out, 4096u * sizeof(float)) == 0);
    assert(other.mod_lfo.phase == other_ref.mod_lfo.phase);
}

int main(void)
{
    test_zero_depth_is_exact_noop();
    test_selected_voice_destinations();
    test_lfo_does_not_broadcast();
    test_instances_are_independent();
    puts("TR-909 shared LFO: selected voice, Tune/Drive/Amp, zero-depth identity: ok");
    return 0;
}
