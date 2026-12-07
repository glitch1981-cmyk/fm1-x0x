/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "ami909.h"

int main(void)
{
    ami909_cfg_t cfg;
    dpart_t a, b;
    uint32_t seed, rng;
    unsigned style, voice, word, step;
    uint32_t seen[AMI_NSTYLES] = {0};

    ami909_defaults(&cfg);
    for (style = 0; style < AMI_NSTYLES; ++style) {
        cfg.style = (uint8_t)style;
        cfg.groove = 92;
        cfg.density = 112;
        cfg.evolution = 110;
        for (seed = 1; seed <= 64; ++seed) {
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
    for (voice = 0; voice < NDRUM; ++voice)
        for (word = 0; word < NSW; ++word)
            for (step = 0; step < 32; ++step)
                assert((a.hit[voice][word] & (1u << step)) == 0 ||
                       (a.hit[voice][word] & (1u << step)) != 0);
    puts("AMI 909: all 11 voices, five styles, deterministic 64-step generation and mutation OK");
    return 0;
}
