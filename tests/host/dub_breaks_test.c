/* SPDX-License-Identifier: GPL-3.0-only */
/* Host checks for the deterministic Dub Techno replacement of the Break audio core. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../../firmware/src/dsp/breaks.c"

static int fails;
#define CHECK(x, msg) do { if (!(x)) { printf("FAIL: %s\n", msg); fails++; } } while (0)

static uint8_t loop_data[128]; /* 256 silent ADPCM frames; only the legacy loop metadata path uses it. */

static void test_progression(void)
{
    breaks_t b;
    float out[256], sp16 = (float)BRK_FS * 60.0f / 120.0f / 4.0f;
    int bar, step;
    breaks_init(&b);
    {
        brk_loop_t loop = {loop_data, 256u, 22050u, 1u};
        breaks_set_loop(&b, 0, &loop);
        breaks_set_loop(&b, 1, &loop);
    }
    breaks_set(&b, BRK_LEVEL, 127);
    for (bar = 0; bar < 4; bar++) {
        for (step = 0; step < 16; step++) {
            int left = (int)(sp16 + 0.5f);
            breaks_step(&b, step, bar, sp16, 1);
            while (left > 0) {
                int n = left > 256 ? 256 : left;
                breaks_render(&b, out, n);
                left -= n;
            }
        }
        CHECK(b.dub_chord == bar, "four-bar harmony follows Dm9/Bbmaj9/Fmaj9/Cadd9");
    }
}

static void test_pinned_degree(void)
{
    breaks_t b;
    float out[256], sp16 = (float)BRK_FS * 60.0f / 120.0f / 4.0f;
    int i, left = (int)(sp16 + 0.5f);
    brk_loop_t loop = {loop_data, 256u, 22050u, 1u};
    breaks_init(&b);
    breaks_set_loop(&b, 0, &loop);
    breaks_pin(&b, 2);
    breaks_step(&b, 0, 0, sp16, 1);
    while (left > 0) {
        int n = left > 256 ? 256 : left;
        breaks_render(&b, out, n);
        left -= n;
    }
    i = b.dub_chord;
    CHECK(i == 2, "per-step pin selects the requested chord degree");
}

static void test_live_release(void)
{
    breaks_t b;
    float out[256];
    int i;
    breaks_init(&b);
    breaks_live(&b, 3, 1);
    breaks_render(&b, out, 256);
    CHECK(b.dub_env > 0.0f, "live key starts the chord voice");
    breaks_live(&b, 3, 0);
    breaks_render(&b, out, 256);
    CHECK(b.dub_env == 0.0f && b.dub_bass_env == 0.0f, "last live key release kills held synth tails");
    for (i = 0; i < BRK_FS / 20; i += 256)
        breaks_render(&b, out, 256);
    CHECK(b.gate_to == 0.0f, "live release closes the output gate");
}

static uint32_t render_hash(int pitch, int *bad, float *peak, float *energy)
{
    breaks_t b;
    float out[256];
    uint32_t hash = 2166136261u;
    float sp16 = (float)BRK_FS * 60.0f / 120.0f / 4.0f;
    int bar, step, i;
    breaks_init(&b);
    {
        brk_loop_t loop = {loop_data, 256u, 22050u, 1u};
        breaks_set_loop(&b, 0, &loop);
        breaks_set_loop(&b, 1, &loop);
    }
    breaks_set(&b, BRK_LEVEL, 127);
    breaks_set(&b, BRK_PITCH, pitch);
    for (bar = 0; bar < 4; bar++) {
        for (step = 0; step < 16; step++) {
            int left = (int)(sp16 + 0.5f);
            breaks_step(&b, step, bar, sp16, 1);
            while (left > 0) {
                int n = left > 256 ? 256 : left;
                breaks_render(&b, out, n);
                for (i = 0; i < n; i++) {
                    union { float f; uint32_t u; } bits;
                    float a = out[i];
                    if (!isfinite(a)) *bad = 1;
                    if (fabsf(a) > *peak) *peak = fabsf(a);
                    *energy += a * a;
                    bits.f = a;
                    hash ^= bits.u;
                    hash *= 16777619u;
                }
                left -= n;
            }
        }
    }
    return hash;
}

int main(void)
{
    test_progression();
    test_pinned_degree();
    test_live_release();
    int bad_a = 0, bad_b = 0;
    float peak_a = 0.0f, peak_b = 0.0f, energy_a = 0.0f, energy_b = 0.0f;
    uint32_t a = render_hash(12, &bad_a, &peak_a, &energy_a);
    uint32_t b = render_hash(12, &bad_b, &peak_b, &energy_b);
    uint32_t c = render_hash(13, &bad_b, &peak_b, &energy_b);
    CHECK(!bad_a && !bad_b, "render output is finite");
    CHECK(a == b, "same transport and controls produce identical audio");
    CHECK(a != c, "Pitch transposes the generated sequence");
    CHECK(peak_a > 0.001f, "synth produces audible output");
    CHECK(peak_a < 0.95f, "output has headroom");
    CHECK(energy_a > 0.01f, "four-bar phrase has non-zero energy");
    printf("Dub Break: hash=%08x peak=%.5f energy=%.3f pitch_hash=%08x\n",
           a, (double)peak_a, (double)energy_a, c);
    if (fails) return 1;
    puts("dub breaks: all ok");
    return 0;
}
