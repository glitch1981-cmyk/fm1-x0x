/* SPDX-License-Identifier: GPL-3.0-only */
/* Regression checks for the original Break player plus the separate Dub layer. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../../firmware/src/dsp/breaks.c"

static int fails;
#define CHECK(x, msg) do { if (!(x)) { printf("FAIL: %s\\n", msg); fails++; } } while (0)

static uint8_t loop_data[512];

static void test_chord_transition_is_smooth(void)
{
    breaks_t b;
    float old_freq;
    breaks_init(&b);
    b.bar = 0;
    b.dub_env = 0.82f;
    b.dub_attack = 1.0f;
    b.dub_freq[0] = 0.010f;
    b.dub_target_freq[0] = 0.010f;
    old_freq = b.dub_freq[0];
    b.bar = 1;
    brk_dub_chord(&b, 0, 0, -1);
    CHECK(b.dub_env == 0.82f, "chord change must not reset active amplitude envelope");
    CHECK(b.dub_attack == 1.0f, "chord change must not restart attack");
    CHECK(b.dub_target_freq[0] != old_freq, "new chord updates target frequency");
    CHECK(b.dub_freq[0] == old_freq, "new chord frequency is glided, not stepped");
}

static void test_original_player_and_dub_mix(void)
{
    breaks_t b;
    float out[256], sp16 = (float)BRK_FS * 60.0f / 120.0f / 4.0f;
    int step, i, nonzero = 0, bad = 0;
    brk_loop_t loop = {loop_data, 1024u, 22050u, 1u};
    memset(loop_data, 0x77, sizeof(loop_data));
    breaks_init(&b);
    breaks_set_loop(&b, 0, &loop);
    breaks_set(&b, BRK_LEVEL, 127);
    for (step = 0; step < 16; step++) {
        int left = (int)(sp16 + 0.5f);
        breaks_step(&b, step, 0, sp16, 1);
        while (left > 0) {
            int n = left > 256 ? 256 : left;
            breaks_render(&b, out, n);
            for (i = 0; i < n; i++) {
                if (!isfinite(out[i])) bad = 1;
                if (fabsf(out[i]) > 0.00001f) nonzero++;
            }
            left -= n;
        }
    }
    CHECK(b.bank[0].valid, "loop A is decoded and prepared");
    CHECK(b.v[0].on || b.v[1].on, "original ADPCM sample voice is active");
    CHECK(nonzero > 100, "sample player and Dub layer produce audio");
    CHECK(!bad, "mixed output remains finite");
}

int main(void)
{
    test_chord_transition_is_smooth();
    test_original_player_and_dub_mix();
    if (fails) return 1;
    puts("Dub + original Break: all ok");
    return 0;
}
