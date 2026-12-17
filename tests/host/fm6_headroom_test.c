/* SPDX-License-Identifier: GPL-3.0-only
 * FM6 pre-master headroom regression against the Felucca voice-level ceiling.
 */
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include "fm6.h"

#define FM6_REFERENCE_VOICE_FS 24000.0f
#define FM6_SINGLE_VOICE_LIMIT ((2.0f * FM6_REFERENCE_VOICE_FS) / 32768.0f)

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
    fm6_render(&fm, out, 4096u);
    for (i = 0; i < 4096u; ++i) {
        float a = fabsf(out[i]);
        assert(isfinite(out[i]));
        if (a > peak) peak = a;
        sum += (double)out[i] * out[i];
    }
    printf("  voices=%u velocity=%u peak=%.6f rms=%.6f\n",
           count, velocity, peak, sqrt(sum / 4096.0));
    if (count == 1u)
        assert(peak <= FM6_SINGLE_VOICE_LIMIT);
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
    assert(found == 8u);
    printf("FM6 pre-master headroom: patches=%u worst_single=%.6f limit=%.6f worst_six_voice=%.6f\n",
           found, worst_one, FM6_SINGLE_VOICE_LIMIT, worst_chord);
    return 0;
}
