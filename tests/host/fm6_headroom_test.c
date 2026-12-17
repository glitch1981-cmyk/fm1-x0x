/* SPDX-License-Identifier: GPL-3.0-only
 * Diagnostic headroom sweep for the standalone FM6 renderer.
 * Reports raw FM6 part peaks before the X0X FX/master chain.
 */
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include "fm6.h"
#include "fm6_tables.h"

static float render_peak(uint8_t patch[FM6_FP_SIZE], const uint8_t *notes,
                         uint32_t count, uint32_t velocity)
{
    fm6_t fm;
    float out[4096];
    double sum = 0.0;
    float peak = 0.0f;
    uint32_t i, k;
    fm6_init(&fm);
    fm6_patch_set(&fm, patch);
    for (k = 0; k < count; ++k)
        fm6_note_on(&fm, notes[k], (uint8_t)velocity);
    if (count == 1u && patch[FM6_FP_NAME] == 'T') {
        fm6_t debug;
        int32_t raw[32];
        int32_t raw_peak = 0;
        uint32_t op, j;
        fm6_init(&debug);
        fm6_patch_set(&debug, patch);
        fm6_note_on(&debug, notes[0], (uint8_t)velocity);
        (void)fm6_voice_frame_render(&debug.voice[0].voice,
            &debug.voice[0].frame, debug.effective_alg,
            fm6_voice_fb_shift(debug.effective_fb), raw, 32u, SINE);
        for (j = 0; j < 32u; ++j) {
            int32_t v = raw[j] < 0 ? -raw[j] : raw[j];
            if (v > raw_peak) raw_peak = v;
        }
        printf("  raw first-frame peak=%ld alg=%u operator targets:",
               (long)raw_peak, fm.effective_alg + 1u);
        for (op = 0; op < 6u; ++op)
            printf(" %d/%ld", fm.voice[0].voice.op[op].level_in,
                   (long)fm.voice[0].frame.op[op].gain_target);
        printf("\n");
        {
            fm6_t trace;
            float block[32];
            uint32_t frame;
            fm6_init(&trace);
            fm6_patch_set(&trace, patch);
            fm6_note_on(&trace, notes[0], (uint8_t)velocity);
            for (frame = 0; frame < 128u; ++frame) {
                float block_peak = 0.0f;
                uint32_t q;
                fm6_render(&trace, block, 1u);
                if (frame < 4u) {
                    uint32_t z;
                    printf("  target frame=%u:", frame);
                    for (z = 0; z < 6u; ++z)
                        printf(" %ld/%ld/%ld",
                            (long)trace.voice[0].voice.op[z].level_in,
                            (long)trace.voice[0].frame.op[z].gain_target,
                            (long)trace.voice[0].frame.op[z].gain_start);
                    printf("\\n");
                }
                fm6_render(&trace, block + 1, 31u);
                for (q = 0; q < 32u; ++q)
                    if (fabsf(block[q]) > block_peak) block_peak = fabsf(block[q]);
                if (frame < 4u || block_peak > 1.0f)
                    printf("  frame=%u peak=%.6f fb=%ld,%ld gain=%u/%u\\n",
                           frame, block_peak, (long)trace.voice[0].voice.fb[0],
                           (long)trace.voice[0].voice.fb[1],
                           trace.voice[0].amp_gain, trace.voice[0].amp_left);
                if (block_peak > 100.0f) break;
            }
        }
    }
    fm6_render(&fm, out, 4096u);
    for (i = 0; i < 4096u; ++i) {
        float a = fabsf(out[i]);
        assert(isfinite(out[i]));
        if (a > peak) peak = a;
        sum += (double)out[i] * out[i];
    }
    printf("  voices=%u velocity=%u peak=%.6f rms=%.6f\n",
           count, velocity, peak, sqrt(sum / 4096.0));
    return peak;
}

int main(void)
{
    static const uint8_t notes[6] = {36,48,55,60,64,67};
    uint8_t patch[FM6_FP_SIZE];
    uint32_t p, found = 0;
    float worst_one = 0.0f, worst_chord = 0.0f;
    for (p = 0; p < 16u && fm6_factory_patch_copy(p, patch); ++p) {
        float one, chord;
        printf("factory patch %u:\n", p);
        one = render_peak(patch, notes, 1u, 127u);
        chord = render_peak(patch, notes, 6u, 127u);
        if (one > worst_one) worst_one = one;
        if (chord > worst_chord) worst_chord = chord;
        ++found;
    }
    assert(found != 0u);
    printf("FM6 raw pre-master sweep: patches=%u worst_single=%.6f worst_six_voice=%.6f\n",
           found, worst_one, worst_chord);
    return 0;
}
