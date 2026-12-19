/* SPDX-License-Identifier: GPL-3.0-only */
/* Paired-render endpoint for the X0X FM6 adapter. */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include "fm6.h"

int main(int argc, char **argv)
{
    fm6_t fm;
    uint8_t patch[FM6_FP_SIZE];
    float block[32];
    uint32_t samples = 44160u, release_at = 22048u, at, i;
    unsigned index;
    FILE *p, *out;

    if (argc != 4) {
        fprintf(stderr, "usage: %s FACTORY_INDEX PATCH.bin OUTPUT.f32\n", argv[0]);
        return 2;
    }
    index = (unsigned)strtoul(argv[1], 0, 10);
    if (!fm6_factory_patch_copy(index, patch)) {
        fprintf(stderr, "factory patch index out of range\n");
        return 2;
    }
    /* Felucca's patch LFO is replaced by the shared X0X LFO. Neutralize
     * pitch and amplitude LFO depths for the engine-only baseline. */
    patch[137] = 0; /* FP_LPMD */
    patch[138] = 0; /* FP_LAMD */
    p = fopen(argv[2], "wb");
    if (!p || fwrite(patch, 1, sizeof patch, p) != sizeof patch) {
        fprintf(stderr, "cannot write patch\n");
        if (p) fclose(p);
        return 2;
    }
    fclose(p);

    fm6_init(&fm);
    fm6_patch_set(&fm, patch);
    fm6_note_on(&fm, 60, 100);
    out = fopen(argv[3], "wb");
    if (!out) {
        perror(argv[3]);
        return 2;
    }
    for (at = 0; at < samples; at += 32u) {
        if (at == release_at)
            fm6_note_off(&fm, 60);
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
