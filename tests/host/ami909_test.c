/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "ami909.h"

int main(void)
{
    ami909_cfg_t cfg;
    dpart_t a, b;
    uint32_t seed, rng;
    unsigned style, voice, word;
    uint32_t seen[AMI_NSTYLES] = {0};

    ami909_defaults(&cfg);
    for (style = 0; style < AMI_NSTYLES; ++style) {
        cfg.style = (uint8_t)style;
        cfg.groove = 92;
        cfg.density = 112;
        cfg.evolution = 110;
        for (seed = 1; seed <= 64; ++seed) {
            memset(&a, 0, sizeof a);
            memset(&b, 0, sizeof b);
            ami909_generate(&a, &cfg, seed);
            ami909_generate(&b, &cfg, seed);
            assert(a.len == NSTEPS);
            assert(a.rate == b.rate);
            for (voice = 0; voice < NDRUM; ++voice) {
                for (word = 0; word < NSW; ++word) {
                    assert(a.hit[voice][word] == b.hit[voice][word]);
                    if (a.hit[voice][word]) seen[style] |= 1u << voice;
                }
            }
            for (word = 0; word < NSW; ++word)
                assert(a.accent[word] == b.accent[word]);
        }
        assert(seen[style] == ((1u << NDRUM) - 1u));
    }

    cfg.style = AMI_IDM;
    ami909_generate(&a, &cfg, 0x12345678u);
    rng = 0x87654321u;
    ami909_mutate(&a, &cfg, &rng);
    assert(a.len == NSTEPS);

    /* BREAKDOWN is deterministic, preserves the opening bar and never invents kicks. */
    {
        dpart_t original, x, y;
        uint32_t rx = 0x13579BDFu, ry = 0x13579BDFu;
        unsigned v, w;
        int changed = 0;
        cfg.style = AMI_TECHNO;
        cfg.groove = 96;
        cfg.density = 108;
        cfg.evolution = 112;
        memset(&original, 0, sizeof original);
        ami909_generate(&original, &cfg, 0x2468ACE1u);
        x = original;
        y = original;
        ami909_breakdown(&x, &cfg, &rx);
        ami909_breakdown(&y, &cfg, &ry);
        assert(x.len == NSTEPS);
        assert(memcmp(&x, &y, sizeof x) == 0);
        assert(rx == ry);
        for (v = 0; v < NDRUM; ++v) {
            assert(x.hit[v][0] == original.hit[v][0]);
            assert((x.hit[v][1] & 0x0000FFFFu) == (original.hit[v][1] & 0x0000FFFFu));
        }
        assert(x.accent[0] == original.accent[0]);
        for (w = 0; w < NSW; ++w)
            assert((x.hit[0][w] & ~original.hit[0][w]) == 0u);
        for (v = 0; v < NDRUM; ++v)
            for (w = 0; w < NSW; ++w)
                if (x.hit[v][w] != original.hit[v][w]) changed = 1;
        assert(changed);
    }

    puts("AMI 909: 11 voices, five styles, deterministic groove and breakdown OK");
    return 0;
}
