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
    dpart_t style_ref[AMI_NSTYLES];
    unsigned style_different[AMI_NSTYLES] = {0};

    ami909_defaults(&cfg);
    for (style = 0; style < AMI_NSTYLES; ++style) {
        cfg.style = (uint8_t)style;
        cfg.groove = 92;
        cfg.density = 112;
        cfg.evolution = 110;
        for (seed = 1; seed <= 64; ++seed) {
            memset(&a, 0, sizeof a);
            memset(&b, 0, sizeof b);
            a.len = b.len = NSTEPS;
            ami909_generate(&a, &cfg, seed);
            ami909_generate(&b, &cfg, seed);
            assert(a.len == NSTEPS);
            if (seed == 1u) style_ref[style] = a;
            else if (memcmp(&a.hit, &style_ref[style].hit, sizeof a.hit) != 0)
                style_different[style] = 1u;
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
        assert(style_different[style]);
    }

    /* A fixed seed must produce different phrase fingerprints across styles. */
    for (style = 0; style < AMI_NSTYLES; ++style)
        for (voice = style + 1u; voice < AMI_NSTYLES; ++voice)
            assert(memcmp(style_ref[style].hit, style_ref[voice].hit,
                          sizeof style_ref[style].hit) != 0);

    cfg.style = AMI_IDM;
    a.len = NSTEPS;
    ami909_generate(&a, &cfg, 0x12345678u);
    rng = 0x87654321u;
    ami909_mutate(&a, &cfg, &rng);
    assert(a.len == NSTEPS);

    /* All three supported pattern lengths survive generation, mutation and breakdown. */
    {
        static const uint8_t lengths[] = {16u, 32u, 64u};
        unsigned li, v, w;
        for (li = 0; li < sizeof lengths; ++li) {
            dpart_t original, x, y;
            uint32_t rx = 0x13579BDFu, ry = 0x13579BDFu;
            unsigned len = lengths[li], opening = len == 16u ? 8u : 16u;
            int changed = 0;
            cfg.style = AMI_TECHNO;
            cfg.groove = 96;
            cfg.density = 108;
            cfg.evolution = 112;
            memset(&original, 0, sizeof original);
            original.len = (uint8_t)len;
            ami909_generate(&original, &cfg, 0x2468ACE1u);
            assert(original.len == len);
            for (v = 0; v < NDRUM; ++v)
                for (w = 0; w < NSW; ++w) {
                    unsigned first_invalid = w * 32u >= len ? 0u :
                        (len - w * 32u >= 32u ? 32u : len - w * 32u);
                    uint32_t valid_mask = first_invalid == 32u ? 0xFFFFFFFFu :
                        first_invalid == 0u ? 0u : ((1u << first_invalid) - 1u);
                    assert((original.hit[v][w] & ~valid_mask) == 0u);
                }
            {
                dpart_t mutated = original;
                uint32_t mrng = 0x10203040u;
                ami909_mutate(&mutated, &cfg, &mrng);
                assert(mutated.len == len);
            }
            x = original;
            y = original;
            ami909_breakdown(&x, &cfg, &rx);
            ami909_breakdown(&y, &cfg, &ry);
            assert(x.len == len);
            assert(memcmp(&x, &y, sizeof x) == 0);
            assert(rx == ry);
            for (v = 0; v < NDRUM; ++v)
                for (w = 0; w < NSW; ++w)
                    if (w * 32u < opening) {
                        uint32_t mask = w == opening / 32u ? ((1u << (opening & 31u)) - 1u) : 0xFFFFFFFFu;
                        if (opening % 32u == 0u || w < opening / 32u) mask = 0xFFFFFFFFu;
                        assert((x.hit[v][w] & mask) == (original.hit[v][w] & mask));
                    }
            for (w = 0; w < NSW; ++w)
                assert((x.hit[0][w] & ~original.hit[0][w]) == 0u);
            for (v = 0; v < NDRUM; ++v)
                for (w = 0; w < NSW; ++w)
                    if (x.hit[v][w] != original.hit[v][w]) changed = 1;
            assert(changed);
        }
    }

    puts("AMI 909: 11 voices, five styles, deterministic groove and breakdown OK");
    return 0;
}
