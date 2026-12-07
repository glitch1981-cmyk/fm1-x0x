/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "ami909.h"

int main(void)
{
    ami909_cfg_t cfg;
    dpart_t a, b, refs[AMI_NSTYLES];
    uint32_t seed, rng;
    unsigned style, voice, word;
    uint32_t seen = 0;
    unsigned varied[AMI_NSTYLES] = {0};

    ami909_defaults(&cfg);
    cfg.groove = 12;
    cfg.density = 112;
    cfg.evolution = 110;
    for (style = 0; style < AMI_NSTYLES; ++style) {
        cfg.style = (uint8_t)style;
        for (seed = 1; seed <= 64; ++seed) {
            memset(&a, 0, sizeof a);
            memset(&b, 0, sizeof b);
            a.len = b.len = NSTEPS;
            ami909_generate(&a, &cfg, seed);
            ami909_generate(&b, &cfg, seed);
            assert(a.len == NSTEPS);
            assert(memcmp(&a, &b, sizeof a) == 0);
            if (seed == 1u) refs[style] = a;
            else if (memcmp(a.hit, refs[style].hit, sizeof a.hit) != 0) varied[style] = 1u;
            for (voice = 0; voice < NDRUM; ++voice)
                for (word = 0; word < NSW; ++word)
                    if (a.hit[voice][word]) seen |= 1u << voice;
        }
        assert(varied[style]);
    }
    assert(seen == ((1u << NDRUM) - 1u));

    /* Same seed, different STYLE character should change accompaniment. */
    for (style = 0; style < AMI_NSTYLES; ++style)
        for (voice = style + 1u; voice < AMI_NSTYLES; ++voice)
            assert(memcmp(refs[style].hit, refs[voice].hit, sizeof refs[style].hit) != 0);

    /* GROOVE endpoints: low is strongly anchored; high introduces offbeat kick events. */
    {
        dpart_t straight, broken;
        unsigned step, straight_anchor = 0, broken_offbeat = 0;
        cfg.style = AMI_TIGHT; cfg.density = 70; cfg.evolution = 0;
        cfg.groove = 0; straight.len = NSTEPS;
        ami909_generate(&straight, &cfg, 0x31415926u);
        cfg.groove = 127; broken.len = NSTEPS;
        ami909_generate(&broken, &cfg, 0x31415926u);
        for (step = 0; step < NSTEPS; ++step) {
            if (sm_get(straight.hit[0], (int)step) && (step % 4u) == 0u) straight_anchor++;
            if (sm_get(broken.hit[0], (int)step) && (step % 4u) != 0u) broken_offbeat++;
        }
        assert(straight_anchor >= 12u);
        assert(broken_offbeat > 0u);
        {
            unsigned broken_anchor = 0u;
            for (step = 0; step < NSTEPS; step += 4u)
                if (sm_get(broken.hit[0], (int)step)) broken_anchor++;
            assert(broken_anchor >= 6u);
        }
    }

    cfg.style = AMI_POLYRHYTHM;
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
            cfg.style = AMI_TIGHT; cfg.groove = 96; cfg.density = 108; cfg.evolution = 112;
            memset(&original, 0, sizeof original);
            original.len = (uint8_t)len;
            ami909_generate(&original, &cfg, 0x2468ACE1u);
            assert(original.len == len);
            for (v = 0; v < NDRUM; ++v)
                for (w = 0; w < NSW; ++w) {
                    unsigned valid = w * 32u >= len ? 0u :
                        (len - w * 32u >= 32u ? 32u : len - w * 32u);
                    uint32_t mask = valid == 32u ? 0xFFFFFFFFu :
                        valid == 0u ? 0u : ((1u << valid) - 1u);
                    assert((original.hit[v][w] & ~mask) == 0u);
                }
            {
                dpart_t mutated = original;
                uint32_t mrng = 0x10203040u;
                ami909_mutate(&mutated, &cfg, &mrng);
                assert(mutated.len == len);
            }
            x = original; y = original;
            ami909_breakdown(&x, &cfg, &rx);
            ami909_breakdown(&y, &cfg, &ry);
            assert(x.len == len && memcmp(&x, &y, sizeof x) == 0 && rx == ry);
            for (v = 0; v < NDRUM; ++v)
                for (w = 0; w < NSW; ++w)
                    if (w * 32u < opening) {
                        uint32_t mask = (opening % 32u == 0u || w < opening / 32u) ?
                            0xFFFFFFFFu : ((1u << (opening & 31u)) - 1u);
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

    {
        dpart_t low, high;
        cfg.style = AMI_TIGHT; cfg.groove = 24; cfg.density = 58;
        cfg.evolution = 0; low.len = 16u;
        ami909_generate(&low, &cfg, 0x55AA1234u);
        cfg.evolution = 127; high.len = 16u;
        ami909_generate(&high, &cfg, 0x55AA1234u);
        assert(memcmp(low.hit, high.hit, sizeof low.hit) != 0);
    }


    /* Live lane generation must touch only the selected voice. */
    {
        dpart_t live, before;
        ami909_live_cfg_t lc = {48u, 96u, 0, 24u};
        memset(&live, 0, sizeof live);
        live.len = 64u;
        for (voice = 0; voice < NDRUM; ++voice)
            live.hit[voice][0] = 0xA5A5A5A5u ^ (voice * 0x11111111u);
        before = live;
        ami909_live_generate(&live, 7, &lc, 0xAABBCCDDu);
        assert(live.len == 64u);
        for (voice = 0; voice < NDRUM; ++voice)
            if (voice != 7)
                assert(memcmp(live.hit[voice], before.hit[voice], sizeof live.hit[voice]) == 0);
        lc.density = 0u;
        ami909_live_generate(&live, 7, &lc, 0xAABBCCDDu);
        assert(live.hit[7][0] == 0u && live.hit[7][1] == 0u);
        lc.density = 110u;
        ami909_live_generate(&live, 7, &lc, 0xAABBCCDDu);
        assert(sm_any(live.hit[7]));
        {
            dpart_t straight = live, shifted = live;
            lc.shift = 0;
            ami909_live_generate(&straight, 7, &lc, 0x10293847u);
            lc.shift = 3;
            ami909_live_generate(&shifted, 7, &lc, 0x10293847u);
            assert(memcmp(straight.hit[7], shifted.hit[7], sizeof straight.hit[7]) != 0);
        }
        before = live;
        ami909_live_generate(&before, 7, &lc, 0x10293847u);
        {
            unsigned old_density = lc.density;
            ami909_live_breakdown(&live, 7, &lc, 0x10293847u);
            assert(lc.density == (old_density > 24u ? old_density - 24u : 0u));
        }
        assert(live.len == before.len);
        assert((live.hit[7][0] & ~before.hit[7][0]) == 0u);
        assert((live.hit[7][1] & ~before.hit[7][1]) == 0u);
    }


    /* Every 909 voice has its own live rhythm vocabulary and remains isolated. */
    {
        unsigned v, other;
        for (v = 0; v < NDRUM; ++v) {
            dpart_t lane;
            ami909_live_cfg_t lc = {72u, 127u, 0, 48u};
            memset(&lane, 0, sizeof lane);
            lane.len = 64u;
            ami909_live_generate(&lane, (int)v, &lc, 0x76543210u + v);
            assert(sm_any(lane.hit[v]));
            for (other = 0; other < NDRUM; ++other)
                if (other != v)
                    assert(!sm_any(lane.hit[other]));
        }
    }

    /* DENSITY is tiered: with the same seed, lower density is a subset,
     * rather than a newly randomized arrangement. */
    {
        dpart_t low, high;
        ami909_live_cfg_t lc = {64u, 38u, 0, 36u};
        unsigned w;
        memset(&low, 0, sizeof low);
        memset(&high, 0, sizeof high);
        low.len = high.len = 64u;
        ami909_live_generate(&low, 10, &lc, 0xABCDEF01u);
        lc.density = 104u;
        ami909_live_generate(&high, 10, &lc, 0xABCDEF01u);
        for (w = 0; w < NSW; ++w)
            assert((low.hit[10][w] & ~high.hit[10][w]) == 0u);
    }

    puts("AMI 909: legacy and per-voice live generation, density, shift and breakdown OK");
    return 0;
}
