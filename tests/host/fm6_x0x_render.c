/* SPDX-License-Identifier: GPL-3.0-only */
/* Paired-render endpoint for the X0X FM6 adapter. */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "fm6.h"

int main(int argc, char **argv)
{
    fm6_t fm;
    uint8_t patch[FM6_FP_SIZE];
    float block[32];
    uint32_t samples = 44160u, release_at = 22048u, at, i;
    uint32_t note = getenv("FM6_NOTE") ? (uint32_t)strtoul(getenv("FM6_NOTE"), 0, 10) : 60u;
    uint32_t velocity = getenv("FM6_VELOCITY") ? (uint32_t)strtoul(getenv("FM6_VELOCITY"), 0, 10) : 100u;
    unsigned index;
    FILE *p, *out;

    const char *mode = argc > 4 ? argv[4] : "single";
    int chord = strcmp(mode, "chord") == 0;
    int retrigger = strcmp(mode, "retrigger") == 0;
    int steal = strcmp(mode, "steal") == 0;
    static const uint8_t chord_notes[6] = {60, 64, 67, 71, 74, 77};
    if (argc < 4 || argc > 5 || (!chord && !retrigger && !steal && strcmp(mode, "single"))) {
        fprintf(stderr, "usage: %s FACTORY_INDEX PATCH.bin OUTPUT.f32 [chord|retrigger|steal]\n", argv[0]);
        return 2;
    }
    index = (unsigned)strtoul(argv[1], 0, 10);
    if (!fm6_factory_patch_copy(index, patch)) {
        fprintf(stderr, "factory patch index out of range\n");
        return 2;
    }
    /* Felucca's patch LFO is replaced by the shared X0X LFO. Neutralize
     * pitch and amplitude LFO depths for the engine-only baseline. */
    patch[FM6_FP_LPMD] = 0;
    patch[FM6_FP_LAMD] = 0;
    p = fopen(argv[2], "wb");
    if (!p || fwrite(patch, 1, sizeof patch, p) != sizeof patch) {
        fprintf(stderr, "cannot write patch\n");
        if (p) fclose(p);
        return 2;
    }
    fclose(p);

    fm6_init(&fm);
    fm6_patch_set(&fm, patch);
    if (chord || steal) {
        for (i = 0; i < 6u; ++i)
            fm6_note_on(&fm, chord_notes[i], 100);
    } else {
        fm6_note_on(&fm, (uint8_t)note, (uint8_t)velocity);
    }
    out = fopen(argv[3], "wb");
    if (!out) {
        perror(argv[3]);
        return 2;
    }
    for (at = 0; at < samples; at += 32u) {
        if (retrigger && at == 11008u)
            fm6_note_on(&fm, (uint8_t)note, (uint8_t)velocity);
        if (steal && at == 11008u)
            fm6_note_on(&fm, 79, 100);
        if (at == release_at) {
            if (chord || steal) {
                for (i = 0; i < 6u; ++i)
                    fm6_note_off(&fm, chord_notes[i]);
                if (steal)
                    fm6_note_off(&fm, 79);
            } else {
                fm6_note_off(&fm, (uint8_t)note);
            }
        }
        fm6_render(&fm, block, 32u);
        for (i = 0; i < 32u; ++i) {
            if (fwrite(&block[i], sizeof block[i], 1, out) != 1) {
                fclose(out);
                return 2;
            }
        }
    }
    fclose(out);
    return 0;
}
