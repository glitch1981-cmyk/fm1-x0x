/* SPDX-License-Identifier: GPL-3.0-only */
/* Paired-render endpoint: the pinned upstream wrapper/voice manager, with
 * the same 155-byte patch and note timeline as the X0X renderer. */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define main felucca_hostsim_unused_main
#include "hostsim.c"
#undef main

int main(int argc, char **argv)
{
    uint8_t patch[FP_SIZE + 1u];
    int32_t block[CTL];
    uint32_t samples = 44160u, release_at = 22048u, at, i;
    uint32_t note = getenv("FM6_NOTE") ? (uint32_t)strtoul(getenv("FM6_NOTE"), 0, 10) : 60u;
    uint32_t velocity = getenv("FM6_VELOCITY") ? (uint32_t)strtoul(getenv("FM6_VELOCITY"), 0, 10) : 100u;
    FILE *p, *out;

    const char *mode = argc > 3 ? argv[3] : "single";
    int chord = strcmp(mode, "chord") == 0;
    int retrigger = strcmp(mode, "retrigger") == 0;
    int steal = strcmp(mode, "steal") == 0;
    static const uint8_t chord_notes[6] = {60, 64, 67, 71, 74, 77};
    if (argc < 3 || argc > 4 || (!chord && !retrigger && !steal && strcmp(mode, "single"))) {
        fprintf(stderr, "usage: %s PATCH.bin OUTPUT.i32 [chord|retrigger|steal]\n", argv[0]);
        return 2;
    }
    p = fopen(argv[1], "rb");
    if (!p || fread(patch, 1, FP_SIZE, p) != FP_SIZE) {
        fprintf(stderr, "cannot read complete 155-byte patch\n");
        if (p) fclose(p);
        return 2;
    }
    fclose(p);

    memset(trk, 0, sizeof trk);
    memset(eng_mem, 0, sizeof eng_mem);
    memset(fm6_eff, 0, sizeof fm6_eff);
    memset(fm6_lfo, 0, sizeof fm6_lfo);
    host_tracks_init();
    host_preset(&trk[0], ENGI_FM6, 0);
    for (i = 0; i < 8u; ++i)
        trk[0].p[P_E0 + i] = 0;
    trk[0].p[P_E7] = FM6_OWN;
    fm6_set_patch(0, patch);
    fm6_slot[0] = FM6_OWN;
    trk[0].p[P_VOICE] = V_POLY;
    trk[0].p[P_CHOR] = trk[0].p[P_DLY] = trk[0].p[P_REV] = 0;
    trk[0].p[P_LEVEL] = 127;
    if (chord || steal) {
        for (i = 0; i < 6u; ++i)
            trk_note_on(&trk[0], chord_notes[i], 100);
    } else {
        trk_note_on(&trk[0], note, velocity);
    }

    out = fopen(argv[2], "wb");
    if (!out) {
        perror(argv[2]);
        return 2;
    }
    for (at = 0; at < samples; at += CTL) {
        if (retrigger && at == 11008u)
            trk_note_on(&trk[0], note, velocity);
        if (steal && at == 11008u)
            trk_note_on(&trk[0], 79, 100);
        if (at == release_at) {
            if (chord || steal) {
                for (i = 0; i < 6u; ++i)
                    trk_note_off(&trk[0], chord_notes[i]);
                if (steal)
                    trk_note_off(&trk[0], 79);
            } else {
                trk_note_off(&trk[0], note);
            }
        }
        track_render(&trk[0], block, CTL);
        if (fwrite(block, sizeof block[0], CTL, out) != CTL) {
            fclose(out);
            return 2;
        }
    }
    fclose(out);
    return 0;
}
