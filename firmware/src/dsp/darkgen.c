/* SPDX-License-Identifier: GPL-3.0-only */
/* Dark Generator: controlled, repeatable industrial rhythm generation. */
#include "darkgen.h"

static uint32_t dg_rand(uint32_t *state)
{
    uint32_t x = *state ? *state : 0x6D2B79F5u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static int dg_roll(uint32_t *state, unsigned percent)
{
    return (dg_rand(state) % 100u) < percent;
}

static unsigned dg_clamp(unsigned x)
{
    return x > 100u ? 100u : x;
}

static void dg_add(darkgen_step_t *s, unsigned voice, unsigned velocity)
{
    s->voices |= (uint8_t)voice;
    if (velocity > s->velocity)
        s->velocity = (uint8_t)(velocity > 127u ? 127u : velocity);
}

void darkgen_defaults(darkgen_cfg_t *cfg, uint32_t seed)
{
    if (!cfg)
        return;
    cfg->density = 62;
    cfg->complexity = 34;
    cfg->groove = 22;
    cfg->evolution = 28;
    cfg->seed = seed ? seed : 0xD4A26B19u;
}

void darkgen_generate(const darkgen_cfg_t *cfg, darkgen_pattern_t *out,
                      const darkgen_pattern_t *previous, uint16_t lock_mask)
{
    uint32_t rng;
    unsigned density, complexity, groove;
    int i;
    if (!cfg || !out)
        return;
    density = dg_clamp(cfg->density);
    complexity = dg_clamp(cfg->complexity);
    groove = dg_clamp(cfg->groove);
    rng = cfg->seed ? cfg->seed : 0xD4A26B19u;
    for (i = 0; i < DARKGEN_STEPS; ++i) {
        darkgen_step_t *s = &out->step[i];
        unsigned beat = (unsigned)i & 3u;
        unsigned offbeat = (unsigned)i & 1u;
        unsigned p;
        if ((lock_mask & (1u << i)) && previous) {
            *s = previous->step[i];
            continue;
        }
        s->voices = 0;
        s->velocity = 0;
        s->ratchet = 1;
        s->micro = 0;

        /* A firm four-to-the-floor spine, with optional industrial doubles. */
        if (beat == 0u && (i == 0 || i == 8))
            dg_add(s, DG_KICK, 112u + (i == 0 ? 15u : 0u));
        else if (beat == 0u) {
            p = 12u + complexity * 48u / 100u;
            if (dg_roll(&rng, p) && dg_roll(&rng, density))
                dg_add(s, DG_KICK, 78u + dg_rand(&rng) % 28u);
        }

        /* Low tom / sub impact: a sparse counter-rhythm, not a second bass melody. */
        if (beat == 2u) {
            p = 18u + density * 55u / 100u;
            if (dg_roll(&rng, p))
                dg_add(s, DG_LOW, 58u + dg_rand(&rng) % 43u);
        }

        /* Hats establish pulse; complexity opens gaps and offbeat accents. */
        p = 8u + density * (offbeat ? 62u : 38u) / 100u;
        if (dg_roll(&rng, p))
            dg_add(s, DG_HAT, 35u + dg_rand(&rng) % 42u);

        /* Metal/noise events are the generator's signature, increasingly irregular
         * as Complexity rises. Keep them sparse so the pattern remains hypnotic. */
        p = (density * (18u + complexity * 52u / 100u)) / 100u;
        if (dg_roll(&rng, p)) {
            if (dg_roll(&rng, 58u + complexity / 3u))
                dg_add(s, DG_METAL, 42u + dg_rand(&rng) % 66u);
            else
                dg_add(s, DG_NOISE, 30u + dg_rand(&rng) % 58u);
        }

        if (s->voices) {
            s->velocity = (uint8_t)(s->velocity > 127u ? 127u : s->velocity);
            if (complexity > 48u && dg_roll(&rng, (complexity - 40u) / 5u))
                s->ratchet = (uint8_t)(2u + dg_rand(&rng) % 3u);
            if (offbeat && groove)
                s->micro = (int8_t)(dg_roll(&rng, 50u) ? (int)(groove * 12u / 100u) : -(int)(groove * 6u / 100u));
        }
    }
    out->seed = rng;
    out->generation = previous ? previous->generation + 1u : 1u;
}

void darkgen_evolve(const darkgen_cfg_t *cfg, darkgen_pattern_t *pattern, uint16_t lock_mask)
{
    darkgen_cfg_t next_cfg;
    darkgen_pattern_t candidate;
    unsigned chance;
    int i;
    if (!cfg || !pattern)
        return;
    chance = dg_clamp(cfg->evolution);
    if (!chance)
        return;
    next_cfg = *cfg;
    next_cfg.seed = pattern->seed ^ 0x9E3779B9u ^ (pattern->generation * 0x85EBCA6Bu);
    if (!next_cfg.seed)
        next_cfg.seed = 1u;
    darkgen_generate(&next_cfg, &candidate, pattern, lock_mask);
    for (i = 0; i < DARKGEN_STEPS; ++i) {
        uint32_t r = candidate.seed ^ ((uint32_t)i * 0x27D4EB2Du);
        if (!(lock_mask & (1u << i)) && dg_roll(&r, chance))
            pattern->step[i] = candidate.step[i];
    }
    pattern->seed = candidate.seed;
    pattern->generation++;
}
