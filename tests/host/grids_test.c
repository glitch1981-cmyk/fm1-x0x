/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../../firmware/src/seq/grids.h"

static int fails;
#define CHECK(c, msg) do { if (!(c)) { ++fails; printf("FAIL: %s\n", msg); } } while (0)

static unsigned count_bits(const uint32_t *v)
{
    unsigned n = 0;
    int i;
    for (i = 0; i < GRIDS_WORDS; ++i) {
        uint32_t x = v[i];
        while (x) {
            x &= x - 1u;
            ++n;
        }
    }
    return n;
}

int main(void)
{
    grids_settings_t s;
    grids_pattern_t a, b, c;
    unsigned p;

    memset(&s, 0, sizeof(s));
    s.x = 128;
    s.y = 128;
    s.randomness = 0;
    s.swing = 0;
    s.seed = 0x13579BDFu;
    s.density[0] = 255;
    s.density[1] = 255;
    s.density[2] = 255;

    grids_generate(&s, &a, 64);
    grids_generate(&s, &b, 64);
    CHECK(memcmp(&a, &b, sizeof(a)) == 0, "same seed/settings must be deterministic");
    CHECK(count_bits(a.hit[0]) > 0, "kick map should produce hits at full density");
    CHECK(count_bits(a.hit[1]) > 0, "snare map should produce hits at full density");
    CHECK(count_bits(a.hit[2]) > 0, "hat map should produce hits at full density");

    /* Original Grids' swing switch disables map perturbation, regardless of
     * the randomness knob. With randomness at zero both modes are identical. */
    s.randomness = 255;
    s.swing = 1;
    grids_generate(&s, &b, 64);
    s.randomness = 0;
    s.swing = 0;
    grids_generate(&s, &c, 64);
    CHECK(memcmp(&b, &c, sizeof(b)) == 0, "Grids swing switch must suppress perturbation");

    s.density[0] = 255;
    s.density[1] = 0;
    s.density[2] = 0;
    grids_generate(&s, &c, 64);
    CHECK(count_bits(c.hit[0]) > 0, "enabled kick lane should produce hits");
    CHECK(count_bits(c.hit[1]) == 0, "zero-density snare lane should be silent");
    CHECK(count_bits(c.hit[2]) == 0, "zero-density hat lane should be silent");

    for (p = 0; p < GRIDS_PARTS; ++p)
        CHECK(count_bits(c.accent[p]) <= count_bits(c.hit[p]), "accents must be a subset of hits");

    grids_generate(&s, &c, 0);
    CHECK(count_bits(c.hit[0]) == 0, "zero steps should produce no events");
    grids_generate(&s, &c, 64);
    CHECK(count_bits(c.hit[0]) <= 64, "64-step output must stay in bounds");

    printf("Grids core: %s\n", fails ? "FAILED" : "PASS");
    return fails ? 1 : 0;
}
