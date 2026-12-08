/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "ami909.h"

enum { BD, SD, LT, MT, HT, RS, CP, CH, OH, CR, RD };

static unsigned count(const uint32_t *mask, unsigned len)
{
    unsigned n = 0, s;
    for (s = 0; s < len; ++s) n += (unsigned)sm_get(mask, (int)s);
    return n;
}

int main(void)
{
    dpart_t live, before, low, high;
    ami909_cfg_t defaults;
    ami909_live_cfg_t cfg;
    unsigned voice, other, len, step, w;

    ami909_defaults(&defaults);
    assert(defaults.groove == 24u && defaults.density == 58u);
    assert(ami909_new_seed(0u) != 0u);
    assert(ami909_new_seed(123u) == ami909_new_seed(123u));

    /* All voices have a distinct vocabulary and only the selected lane changes. */
    for (voice = 0; voice < NDRUM; ++voice) {
        dpart_t lane;
        ami909_live_cfg_t c = {72u, 127u, 0, 48u};
        memset(&lane, 0, sizeof lane);
        lane.len = 64u;
        ami909_live_generate(&lane, (int)voice, &c, 0x76543210u + voice);
        assert(sm_any(lane.hit[voice]));
        for (other = 0; other < NDRUM; ++other)
            if (other != voice) assert(!sm_any(lane.hit[other]));
    }

    /* Density is monotonic with a fixed seed: low-density events are retained. */
    memset(&low, 0, sizeof low);
    memset(&high, 0, sizeof high);
    low.len = high.len = 64u;
    cfg.groove = 64u; cfg.density = 38u; cfg.shift = 0; cfg.feel = 36u;
    ami909_live_generate(&low, RD, &cfg, 0xABCDEF01u);
    cfg.density = 104u;
    ami909_live_generate(&high, RD, &cfg, 0xABCDEF01u);
    for (w = 0; w < NSW; ++w)
        assert((low.hit[RD][w] & ~high.hit[RD][w]) == 0u);

    /* A kick at restrained settings stays on quarter-note anchors. */
    memset(&live, 0, sizeof live);
    live.len = 64u;
    cfg.groove = 0u; cfg.density = 58u; cfg.shift = 0; cfg.feel = 0u;
    ami909_live_generate(&live, BD, &cfg, 0x31415926u);
    for (step = 0; step < 64u; ++step)
        if (sm_get(live.hit[BD], (int)step)) assert((step & 3u) == 0u);
    assert(count(live.hit[BD], 64u) >= 12u);
    assert(count(live.hit[BD], 64u) <= 16u);

    /* Groove/feel may introduce offbeats, but do not erase the kick foundation. */
    memset(&live, 0, sizeof live);
    live.len = 64u;
    cfg.groove = 127u; cfg.density = 100u; cfg.shift = 0; cfg.feel = 127u;
    ami909_live_generate(&live, BD, &cfg, 0x31415926u);
    {
        unsigned anchors = 0u, offbeats = 0u;
        for (step = 0; step < 64u; ++step) {
            if (!sm_get(live.hit[BD], (int)step)) continue;
            if ((step & 3u) == 0u) ++anchors;
            else ++offbeats;
        }
        assert(anchors >= 12u);
        assert(offbeats > 0u);
    }

    /* Every lane at 16/32/64 steps: non-empty, deterministic, bounded, isolated. */
    for (len = 16u; len <= 64u; len *= 2u) {
        for (voice = 0; voice < NDRUM; ++voice) {
            dpart_t again;
            memset(&live, 0, sizeof live);
            memset(&again, 0, sizeof again);
            live.len = again.len = (uint8_t)len;
            cfg.groove = 72u; cfg.density = 110u; cfg.shift = 0; cfg.feel = 48u;
            ami909_live_generate(&live, (int)voice, &cfg, 0x12345678u + voice);
            ami909_live_generate(&again, (int)voice, &cfg, 0x12345678u + voice);
            assert(live.len == len);
            assert(sm_any(live.hit[voice]));
            assert(memcmp(live.hit[voice], again.hit[voice], sizeof live.hit[voice]) == 0);
            for (other = 0; other < NDRUM; ++other) {
                if (other != voice) assert(!sm_any(live.hit[other]));
                for (step = len; step < NSTEPS; ++step)
                    assert(!sm_get(live.hit[other], (int)step));
            }
        }
    }

    /* Zero density clears only the selected lane, not accents or other voices. */
    memset(&live, 0, sizeof live);
    live.len = 64u;
    for (voice = 0; voice < NDRUM; ++voice)
        live.hit[voice][0] = 0xA5A5A5A5u ^ (voice * 0x11111111u);
    live.accent[0] = 0x55AA55AAu;
    before = live;
    cfg.groove = 40u; cfg.density = 0u; cfg.shift = 0; cfg.feel = 0u;
    ami909_live_generate(&live, CH, &cfg, 0xAABBCCDDu);
    assert(live.hit[CH][0] == 0u && live.hit[CH][1] == 0u);
    assert(memcmp(live.hit[BD], before.hit[BD], sizeof live.hit[BD]) == 0);
    assert(memcmp(live.accent, before.accent, sizeof live.accent) == 0);

    /* Breakdown reduces density in predictable tiers and never adds events. */
    memset(&live, 0, sizeof live);
    live.len = 64u;
    cfg.groove = 72u; cfg.density = 110u; cfg.shift = 0; cfg.feel = 48u;
    ami909_live_generate(&live, CH, &cfg, 0x10293847u);
    before = live;
    ami909_live_breakdown(&live, CH, &cfg, 0x10293847u);
    assert(cfg.density == 86u);
    for (w = 0; w < NSW; ++w)
        assert((live.hit[CH][w] & ~before.hit[CH][w]) == 0u);
    ami909_live_breakdown(&live, CH, &cfg, 0x10293847u);
    assert(cfg.density == 62u);
    ami909_live_breakdown(&live, CH, &cfg, 0x10293847u);
    ami909_live_breakdown(&live, CH, &cfg, 0x10293847u);
    assert(cfg.density == 14u);
    ami909_live_breakdown(&live, CH, &cfg, 0x10293847u);
    assert(cfg.density == 0u && !sm_any(live.hit[CH]));

    puts("AMI 909: per-voice generation, musical kick anchors, density and breakdown OK");
    return 0;
}
