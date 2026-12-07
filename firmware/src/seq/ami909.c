/* SPDX-License-Identifier: GPL-3.0-only */
/* AMI: deterministic, integer-only TR-909 rhythm generation. Main-loop only. */
#include "ami909.h"

enum { BD, SD, LT, MT, HT, RS, CP, CH, OH, CR, RD };

const char *const AMI_STYLE_NAMES[AMI_NSTYLES] = {
    "TECHNO", "BREAKBEAT", "IDM", "TRANCE", "MINIMAL"
};

static uint32_t rnd(uint32_t *s)
{
    uint32_t x = *s ? *s : 1u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static int chance(uint32_t *s, unsigned p)
{
    return (rnd(s) & 127u) < (p > 127u ? 127u : p);
}

static void hit(dpart_t *p, int voice, int step)
{
    sm_set(p->hit[voice], step);
}

static void accent(dpart_t *p, int step)
{
    sm_set(p->accent, step);
}

void ami909_defaults(ami909_cfg_t *c)
{
    c->groove = 42;
    c->density = 58;
    c->evolution = 44;
    c->style = AMI_TECHNO;
}

uint32_t ami909_new_seed(uint32_t entropy)
{
    uint32_t s = entropy * 2654435761u + 0x9E3779B9u;
    rnd(&s);
    rnd(&s);
    return s ? s : 1u;
}

static int on_mask(unsigned mask, int step)
{
    return (mask & (1u << (step & 15))) != 0u;
}

/* Each style has its own phrase grammar. The templates are deliberately
 * different before probability-based ornamentation is added. */
static void base_bar(dpart_t *p, const ami909_cfg_t *c, uint32_t *r,
                     int bar, unsigned len)
{
    static const uint16_t techno_kick[] = {0x1111u, 0x1115u, 0x1511u, 0x1151u};
    static const uint16_t break_kick[] = {0x4141u, 0x4441u, 0x4145u, 0x4541u};
    static const uint16_t idm_kick[] = {0x0101u, 0x1101u, 0x0141u, 0x4101u};
    static const uint16_t trance_kick[] = {0x1111u, 0x1111u, 0x1511u, 0x1115u};
    static const uint16_t minimal_kick[] = {0x0101u, 0x0101u, 0x0105u, 0x0501u};
    static const uint16_t techno_snare[] = {0x1010u, 0x1010u, 0x1010u, 0x1010u};
    static const uint16_t break_snare[] = {0x1010u, 0x1010u, 0x1810u, 0x1018u};
    static const uint16_t idm_snare[] = {0x0400u, 0x4400u, 0x0440u, 0x4004u};
    static const uint16_t trance_snare[] = {0x1010u, 0x1010u, 0x1010u, 0x1010u};
    static const uint16_t minimal_snare[] = {0x4000u, 0x0400u, 0x4400u, 0x0040u};
    int style = c->style < AMI_NSTYLES ? c->style : AMI_TECHNO;
    unsigned den = c->density, gro = c->groove, evo = c->evolution;
    unsigned variant = rnd(r) & 3u;
    unsigned evolve = (evo * (unsigned)bar) / 3u;
    unsigned s;

    for (s = 0; s < 16u && (unsigned)bar * 16u + s < len; ++s) {
        unsigned step = (unsigned)bar * 16u + s;
        unsigned q = s & 15u;
        unsigned kick_mask, snare_mask;
        int kick = 0, snare = 0;

        switch (style) {
        case AMI_BREAKBEAT:
            kick_mask = break_kick[variant];
            snare_mask = break_snare[variant];
            break;
        case AMI_IDM:
            kick_mask = idm_kick[variant];
            snare_mask = idm_snare[variant];
            break;
        case AMI_TRANCE:
            kick_mask = trance_kick[variant];
            snare_mask = trance_snare[variant];
            break;
        case AMI_MINIMAL:
            kick_mask = minimal_kick[variant];
            snare_mask = minimal_snare[variant];
            break;
        default:
            kick_mask = techno_kick[variant];
            snare_mask = techno_snare[variant];
            break;
        }

        kick = on_mask(kick_mask, (int)q);
        snare = on_mask(snare_mask, (int)q);

        /* Evolution changes the phrase, not merely the probability of noise:
         * later bars may swap a kick, add a pickup, or thin a repeated anchor. */
        if (bar && evolve && q == 14u && chance(r, evolve / 2u))
            kick = !kick;
        if (bar && q == 2u && chance(r, evolve / 3u))
            kick = 1;
        if (bar && q == 12u && chance(r, evolve / 3u))
            snare = !snare;

        if (kick) hit(p, BD, (int)step);

        if (snare) {
            int voice = (style == AMI_TRANCE || style == AMI_TECHNO) ? CP : SD;
            if (style == AMI_IDM && chance(r, 64u))
                voice = (chance(r, 64u) ? RS : CP);
            hit(p, voice, (int)step);
        }

        /* Style-specific timekeeping: breakbeat leans on shuffled-feeling
         * broken hats; trance has a steady offbeat open hat; minimal leaves air. */
        switch (style) {
        case AMI_BREAKBEAT:
            if ((q & 1u) && chance(r, 50u + den / 2u))
                hit(p, CH, (int)step);
            if ((q == 6u || q == 14u) && chance(r, 28u + den / 3u))
                hit(p, OH, (int)step);
            if ((q == 3u || q == 11u) && chance(r, 24u + gro / 3u))
                hit(p, RS, (int)step);
            break;
        case AMI_IDM:
            if (chance(r, 12u + den / 2u + evolve / 3u))
                hit(p, CH, (int)step);
            if (chance(r, 8u + den / 3u + evolve / 4u))
                hit(p, (int)(rnd(r) % 5u) + LT, (int)step);
            if (chance(r, 7u + den / 3u + evolve / 3u))
                hit(p, (chance(r, 64u) ? RS : HT), (int)step);
            if (chance(r, 5u + gro / 4u))
                hit(p, (chance(r, 64u) ? OH : CR), (int)step);
            break;
        case AMI_TRANCE:
            if ((q & 3u) == 2u && chance(r, 88u))
                hit(p, OH, (int)step);
            if (!(q & 1u) && chance(r, 58u + den / 3u))
                hit(p, CH, (int)step);
            if ((q == 7u || q == 15u) && chance(r, 16u + evo / 3u))
                hit(p, RS, (int)step);
            break;
        case AMI_MINIMAL:
            if ((q == 6u || q == 14u) && chance(r, 18u + den / 3u))
                hit(p, CH, (int)step);
            if ((q == 3u || q == 11u) && chance(r, 10u + gro / 3u))
                hit(p, LT, (int)step);
            if (q == 12u && chance(r, 16u + evo / 3u))
                hit(p, CP, (int)step);
            break;
        default: /* TECHNO */
            if (!(q & 1u) && chance(r, 52u + den / 3u))
                hit(p, CH, (int)step);
            if ((q == 2u || q == 10u) && chance(r, 18u + gro / 3u))
                hit(p, OH, (int)step);
            if ((q == 6u || q == 14u) && chance(r, 12u + evo / 3u))
                hit(p, RS, (int)step);
            break;
        }

        /* Secondary percussion is controlled by density and groove. Each
         * style favours a different family, while rare rolls keep every voice
         * reachable across a batch of generated patterns. */
        if (style == AMI_BREAKBEAT) {
            if ((q == 7u || q == 15u) && chance(r, 18u + gro / 3u))
                hit(p, MT, (int)step);
            if (chance(r, 3u + den / 16u))
                hit(p, (int)(rnd(r) % 3u) + LT, (int)step);
        } else if (style == AMI_IDM) {
            if (chance(r, 5u + den / 4u))
                hit(p, (int)(rnd(r) % 3u) + MT, (int)step);
        } else if (style == AMI_TRANCE) {
            if (q == 15u && chance(r, 14u + evo / 3u))
                hit(p, HT, (int)step);
            if (chance(r, 2u + den / 20u))
                hit(p, RS, (int)step);
        } else if (style == AMI_MINIMAL) {
            if (chance(r, 3u + den / 18u))
                hit(p, (int)(rnd(r) % 3u) + LT, (int)step);
        } else {
            if ((q == 7u || q == 15u) && chance(r, 16u + gro / 3u))
                hit(p, MT, (int)step);
            if (chance(r, 3u + den / 18u))
                hit(p, HT, (int)step);
        }

        /* Low-level ghost events keep the full 909 palette reachable in every
         * style without making these voices part of its dominant signature. */
        if (chance(r, 2u + den / 24u))
            hit(p, (int)(rnd(r) % 3u) + LT, (int)step);
        if (chance(r, 2u + gro / 28u))
            hit(p, RS, (int)step);
        if (chance(r, 2u + den / 32u))
            hit(p, SD, (int)step);
        if (chance(r, 2u + den / 32u))
            hit(p, CP, (int)step);
        if ((q == 2u || q == 10u) && chance(r, 5u + den / 8u))
            hit(p, OH, (int)step);

        /* Crash placement marks phrase boundaries; ride is style-weighted. */
        if ((q == 0u || q == 8u) && chance(r, 5u + den / 12u + evo / 5u))
            hit(p, CR, (int)step);
        if (style == AMI_TRANCE) {
            if ((q & 1u) && chance(r, 28u + den / 3u))
                hit(p, RD, (int)step);
        } else if (style == AMI_MINIMAL) {
            if ((q == 0u || q == 8u) && chance(r, 8u + den / 5u))
                hit(p, RD, (int)step);
        } else if (chance(r, 5u + den / 5u + gro / 8u))
            hit(p, RD, (int)step);

        if ((q == 0u || q == 4u || q == 8u || q == 12u) &&
            chance(r, 14u + evo / 3u))
            accent(p, (int)step);
        else if ((q & 1u) && chance(r, gro / 4u))
            accent(p, (int)step);
    }
}

static int mutate_voice(uint32_t *r, int style)
{
    static const uint8_t techno[] = {SD, RS, CP, CH, OH, CR, RD};
    static const uint8_t breakbeat[] = {SD, RS, CP, CH, CR, RD};
    static const uint8_t idm[] = {SD, LT, MT, HT, RS, CP, CH, OH, CR, RD};
    static const uint8_t trance[] = {CP, CH, OH, RS, CR, RD};
    static const uint8_t minimal[] = {LT, RS, CP, CH, CR, RD};
    const uint8_t *set = techno;
    unsigned n = sizeof techno;
    switch (style) {
    case AMI_BREAKBEAT: set = breakbeat; n = sizeof breakbeat; break;
    case AMI_IDM:       set = idm;       n = sizeof idm;       break;
    case AMI_TRANCE:    set = trance;    n = sizeof trance;    break;
    case AMI_MINIMAL:   set = minimal;   n = sizeof minimal;   break;
    default: break;
    }
    return set[rnd(r) % n];
}

void ami909_generate(dpart_t *p, const ami909_cfg_t *c, uint32_t seed)
{
    uint32_t r = seed ? seed : 1u;
    int v, w, bar;
    unsigned len = p->len;
    if (len < 1u || len > NSTEPS) len = 16u;
    for (v = 0; v < NDRUM; v++)
        for (w = 0; w < NSW; w++)
            p->hit[v][w] = 0;
    for (w = 0; w < NSW; w++)
        p->accent[w] = 0;

    for (bar = 0; (unsigned)bar * 16u < len; bar++)
        base_bar(p, c, &r, bar, len);

    p->len = (uint8_t)len;
    /* Keep the current rate: AMI changes the pattern, not the sequencer clock. */
}

void ami909_mutate(dpart_t *p, const ami909_cfg_t *c, uint32_t *rng)
{
    uint32_t r = rng && *rng ? *rng : 1u;
    unsigned amount = 3u + (unsigned)c->evolution * 21u / 127u;
    unsigned len = p->len, i;
    if (len < 1u || len > NSTEPS) len = 16u;
    for (i = 0; i < amount; i++) {
        int s = (int)(rnd(&r) % len);
        int v = mutate_voice(&r, c->style);       /* preserve the main kick foundation */
        if (chance(&r, 80u + c->groove / 3u)) {
            if (sm_get(p->hit[v], s))
                p->hit[v][s >> 5] &= ~(1u << (s & 31));
            else
                hit(p, v, s);
        }
        if (chance(&r, 20u + c->groove / 3u)) {
            if (sm_get(p->accent, s))
                p->accent[s >> 5] &= ~(1u << (s & 31));
            else
                accent(p, s);
        }
        if (c->style != AMI_MINIMAL && c->groove > 80u && chance(&r, c->groove / 3u)) {
            s = (s + 1 + (int)(rnd(&r) & 1u)) % (int)len;
            if (sm_get(p->hit[BD], s))
                p->hit[BD][s >> 5] &= ~(1u << (s & 31));
            else if ((s & 3) != 0)
                hit(p, BD, s);
        }
    }
    p->len = (uint8_t)len;
    if (rng)
        *rng = r;
}

/* Turn the current groove into a length-aware breakdown. The first quarter
 * stays recognizable; the remaining quarters progressively make space. */
void ami909_breakdown(dpart_t *p, const ami909_cfg_t *c, uint32_t *rng)
{
    uint32_t r = rng && *rng ? *rng : 1u;
    unsigned len = p->len, step;
    unsigned evo = c->evolution, gro = c->groove;

    if (len < 1u || len > NSTEPS) len = 16u;
    for (step = 0; step < len; ++step) {
        unsigned phase;
        unsigned v;
        if (len <= 16u)
            phase = step < len / 2u ? 0u : step < (len * 3u) / 4u ? 1u :
                    step < (len * 7u) / 8u ? 2u : 3u;
        else if (len <= 32u) {
            unsigned into_second = step > 15u ? step - 16u : 0u;
            phase = step < 16u ? 0u : into_second < 6u ? 1u :
                    into_second < 11u ? 2u : 3u;
        } else
            phase = step / 16u;
        for (v = 1; v < NDRUM; ++v) {
            unsigned remove = phase == 0u ? 0u :
                phase == 1u ? 8u + evo / 12u :
                phase == 2u ? 27u + evo / 5u :
                              52u + evo / 3u;
            if (v == CH || v == OH || v == CR || v == RD)
                remove += phase == 1u ? 8u : phase == 2u ? 15u : phase == 3u ? 18u : 0u;
            if (sm_get(p->hit[v], (int)step) && chance(&r, remove))
                p->hit[v][step >> 5] &= ~(1u << (step & 31u));
        }

        if (phase >= 2u && sm_get(p->hit[BD], (int)step)) {
            unsigned in_bar = step & 15u;
            if (in_bar != 0u && in_bar != 8u &&
                chance(&r, phase == 2u ? 72u : 100u))
                p->hit[BD][step >> 5] &= ~(1u << (step & 31u));
            else if (phase == 3u && in_bar == 8u && chance(&r, 42u))
                p->hit[BD][step >> 5] &= ~(1u << (step & 31u));
        }

        if (sm_get(p->accent, (int)step) &&
            chance(&r, phase == 0u ? 0u : phase == 1u ? 12u : phase == 2u ? 42u : 76u))
            p->accent[step >> 5] &= ~(1u << (step & 31u));
    }

    /* A restrained hand-off fill at the end of the selected length. */
    if (len >= 4u && gro > 24u && evo > 18u) {
        if (chance(&r, 24u + gro / 3u))
            hit(p, SD, (int)len - 4);
        if (chance(&r, 18u + evo / 3u))
            hit(p, RS, (int)len - 2);
        if (chance(&r, 12u + evo / 4u))
            hit(p, HT, (int)len - 1);
    }

    p->len = (uint8_t)len;
    if (rng)
        *rng = r;
}
