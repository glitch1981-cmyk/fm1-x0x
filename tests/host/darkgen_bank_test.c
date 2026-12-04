/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "darkgen_bank.h"

int main(void)
{
    darkgen_bank_t a, b;
    const darkgen_step_t *playing;
    uint32_t before;
    int p;

    darkgen_bank_init(&a, 0x12345678u);
    darkgen_bank_init(&b, 0x12345678u);

    /* While stopped, repeated edits must rebuild both buffers without waiting
     * for a step-zero callback that cannot occur. */
    {
        darkgen_cfg_t cfg = a.cfg[0];
        cfg.density = 71;
        darkgen_bank_configure(&a, 0, &cfg);
        darkgen_bank_service(&a);
        assert(a.active[0] == 1u && a.prepare_req[0] == 0u);
        cfg.density = 83;
        darkgen_bank_configure(&a, 0, &cfg);
        darkgen_bank_service(&a);
        assert(a.active[0] == 0u && a.prepare_req[0] == 0u);
    }

    /* Stopping during a bar releases the old buffer so a pending full rebuild
     * can finish even though no further step-zero callback will occur. */
    {
        darkgen_cfg_t cfg = a.cfg[0];
        (void)darkgen_bank_step(&a, 0, 0);
        (void)darkgen_bank_step(&a, 0, 8);
        darkgen_bank_service(&a);
        assert(a.active[0] != a.playing_buffer);
        cfg.complexity = 77;
        darkgen_bank_configure(&a, 0, &cfg);
        darkgen_bank_service(&a);
        assert(a.prepare_req[0] == 2u);
        darkgen_bank_stop(&a);
        darkgen_bank_service(&a);
        assert(a.prepare_req[0] == 0u);
        assert(a.playing_pattern == 0xFFu);
        /* Continue may resume mid-bar: the first callback must relatch safely. */
        assert(darkgen_bank_step(&a, 5, 7) == &a.pattern[5][a.active[5]].step[7]);
        assert(a.playing_pattern == 5);
    }

    /* All 32 patterns retain deterministic, independent configured seeds.
     * Compare cfg seeds rather than generated RNG tails: pattern 0 above has
     * intentionally been rebuilt with different Density settings. */
    for (p = 0; p < NPAT; ++p) {
        assert(a.cfg[p].seed == b.cfg[p].seed);
        assert(a.pattern[p][0].generation == 1);
        if (p)
            assert(a.cfg[p].seed != a.cfg[p - 1].seed);
    }

    /* Latch pattern 3. Request/evolve at step 8 without touching the buffer
     * currently read by audio; publication is visible only next bar. */
    playing = darkgen_bank_step(&a, 3, 0);
    assert(playing == &a.pattern[3][0].step[0]);
    before = a.pattern[3][0].generation;
    (void)darkgen_bank_step(&a, 3, 8);
    darkgen_bank_service(&a);
    assert(a.active[3] == 1);
    assert(a.pattern[3][0].generation == before);
    assert(a.pattern[3][1].generation == before + 1);
    /* Even if a different pattern ID is presented mid-bar, the audio side keeps
     * the pattern and buffer latched at step zero until the next bar. */
    assert(darkgen_bank_step(&a, 11, 9) == &a.pattern[3][0].step[9]);
    assert(a.playing_pattern == 3 && a.playing_buffer == 0);

    /* A bar-boundary pattern switch latches that pattern's own current buffer. */
    (void)darkgen_bank_step(&a, 11, 0);
    assert(a.playing_pattern == 11);
    assert(a.playing_buffer == a.active[11]);
    assert(darkgen_bank_step(&a, 11, 8) == &a.pattern[11][a.playing_buffer].step[8]);
    darkgen_bank_service(&a);
    assert(a.active[11] == 1);
    assert(a.active[3] == 1);
    /* Switching back on a new bar picks pattern 3's newly published buffer. */
    (void)darkgen_bank_step(&a, 3, 0);
    assert(a.playing_pattern == 3 && a.playing_buffer == a.active[3]);
    assert(darkgen_bank_step(&a, 3, 1) == &a.pattern[3][a.active[3]].step[1]);

    /* Regression: after an evolution is published mid-bar, the old buffer
     * remains latched by audio. A second config change must wait until the
     * next bar instead of overwriting that still-playing buffer. */
    {
        darkgen_cfg_t cfg = a.cfg[3];
        uint32_t latched_generation = a.pattern[3][a.playing_buffer].generation;
        (void)darkgen_bank_step(&a, 3, 8);
        darkgen_bank_service(&a); /* publishes the evolved peer mid-bar */
        assert(a.active[3] != a.playing_buffer);
        latched_generation = a.pattern[3][a.playing_buffer].generation;
        cfg.density = (uint8_t)((cfg.density + 17u) % 101u);
        darkgen_bank_configure(&a, 3, &cfg);
        assert(a.prepare_req[3] == 2u);
        darkgen_bank_service(&a);
        assert(a.prepare_req[3] == 2u);
        assert(a.pattern[3][a.playing_buffer].generation == latched_generation);
        (void)darkgen_bank_step(&a, 3, 0);
        assert(a.playing_buffer == a.active[3]);
        darkgen_bank_service(&a);
        assert(a.prepare_req[3] == 0u);
        assert(a.active[3] != a.playing_buffer);
        assert(a.pattern[3][a.active[3]].generation == 1u); /* the newly published full rebuild starts fresh */
    }

    /* A config rebuild has priority over a step-8 evolution request and publishes
     * a complete deterministic replacement into the inactive buffer. */
    {
        darkgen_cfg_t cfg = a.cfg[5];
        darkgen_pattern_t expected;
        cfg.density = 100;
        cfg.complexity = 100;
        cfg.groove = 75;
        cfg.evolution = 0;
        cfg.seed = 0xABCDEF12u;
        darkgen_generate(&cfg, &expected, 0, 0);
        darkgen_bank_configure(&a, 5, &cfg);
        (void)darkgen_bank_step(&a, 5, 0);
        (void)darkgen_bank_step(&a, 5, 8); /* must not downgrade request 2 to request 1 */
        assert(a.prepare_req[5] == 2u);
        darkgen_bank_service(&a);
        assert(a.active[5] == 1u);
        assert(memcmp(&a.pattern[5][1], &expected, sizeof expected) == 0);
    }

    /* The same seed and configuration produce the same initial pattern and
     * the same first evolution, independent of unrelated edits in bank a. */
    {
        darkgen_pattern_t expected;
        darkgen_generate(&b.cfg[3], &expected, 0, 0);
        darkgen_evolve(&b.cfg[3], &expected, 0);
        (void)darkgen_bank_step(&b, 3, 0);
        (void)darkgen_bank_step(&b, 3, 8);
        darkgen_bank_service(&b);
        assert(b.pattern[3][1].generation == expected.generation);
        assert(b.pattern[3][1].seed == expected.seed);
        assert(memcmp(&b.pattern[3][1], &expected, sizeof expected) == 0);
    }

    puts("darkgen bank: ok");
    return 0;
}
