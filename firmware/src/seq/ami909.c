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

static int style_anchor(int style, int step, int bar)
{
    int q = step & 15;
    switch (style) {
    case AMI_BREAKBEAT: return q == 0 || q == 6 || q == 8 || q == 14;
    case AMI_IDM:       return q == 0 || q == 8 || (bar & 1 && q == 14);
    case AMI_MINIMAL:   return q == 0 || q == 8;
    default:            return !(q & 3);
    }
}

static void base_bar(dpart_t *p, const ami909_cfg_t *c, uint32_t *r, int bar)
{
    int s, q, style = c->style < AMI_NSTYLES ? c->style : AMI_TECHNO;
    unsigned den = c->density, gro = c->groove, evo = c->evolution;
    unsigned variation = (evo * (unsigned)bar * 42u) / (127u * 3u); /* builds across bars 1..4 */

    for (s = 0; s < 16; s++) {
        q = s & 15;
        if (style_anchor(style, s, bar))
            hit(p, BD, bar * 16 + s);

        /* Core backbeat: a stable reference, with the style deciding its placement. */
        if (style == AMI_BREAKBEAT) {
            if (q == 4 || q == 12) hit(p, SD, bar * 16 + s);
        } else if (style == AMI_IDM) {
            if (q == 4 || (q == 12 && chance(r, 52u + variation))) hit(p, (chance(r, 42) ? CP : SD), bar * 16 + s);
        } else if (style == AMI_MINIMAL) {
            if (q == 12 && chance(r, 28u + variation)) hit(p, CP, bar * 16 + s);
        } else {
            if (q == 4 || q == 12) hit(p, CP, bar * 16 + s);
        }

        /* Closed hats are the clock; density opens them up from eighths to busier 16ths. */
        if (!(q & 1) || chance(r, den / 2u + variation / 3u))
            if (chance(r, 38u + den / 2u + variation))
                hit(p, CH, bar * 16 + s);

        if ((q & 3) == 2 && chance(r, 28u + den / 2u + gro / 4u))
            hit(p, OH, bar * 16 + s);

        /* Cymbal voices are part of every style, not reserved for IDM mutations.
         * Crashes mark phrase points; rides add a style/density-dependent pulse. */
        if ((q == 0 || q == 8 || q == 12) &&
            chance(r, 7u + den / 10u + evo / 5u + variation / 2u))
            hit(p, CR, bar * 16 + s);
        if ((!(q & 1) && chance(r, 9u + den / 4u + variation)) ||
            ((q & 1) && chance(r, gro / 9u + variation / 3u)))
            hit(p, RD, bar * 16 + s);

        if (style == AMI_BREAKBEAT) {
            if ((q == 3 || q == 11) && chance(r, 24u + den / 2u))
                hit(p, SD, bar * 16 + s);
            if ((q == 7 || q == 15) && chance(r, 18u + den / 3u))
                hit(p, RS, bar * 16 + s);
        } else if (style == AMI_IDM) {
            if (chance(r, 8u + den / 2u + variation))
                hit(p, (int)(rnd(r) % 5u) + LT, bar * 16 + s);
            if (chance(r, 5u + den / 3u + variation))
                hit(p, (chance(r, 64) ? RS : CP), bar * 16 + s);
        } else {
            if (chance(r, den / 5u + variation / 2u))
                hit(p, (int)(rnd(r) % 3u) + LT, bar * 16 + s);
            if (chance(r, den / 6u + variation / 2u))
                hit(p, RS, bar * 16 + s);
        }

        /* Groove means rhythmic displacement, not a sound-engine timing change. */
        if (gro && (q == 2 || q == 6 || q == 10 || q == 14) &&
            chance(r, gro / 3u + variation / 2u)) {
            if (style == AMI_BREAKBEAT || style == AMI_IDM)
                hit(p, BD, bar * 16 + s);
            else
                hit(p, (chance(r, 70) ? CH : RS), bar * 16 + s);
        }

        if (style == AMI_TRANCE && (q & 1) == 0 && chance(r, 48u + den / 3u))
            hit(p, CH, bar * 16 + s);

        if (style == AMI_MINIMAL && q != 0 && q != 8 && chance(r, den / 10u))
            hit(p, (chance(r, 70) ? CH : LT), bar * 16 + s);

        if ((q == 0 || q == 8 || q == 4 || q == 12) && chance(r, 20u + evo / 5u))
            accent(p, bar * 16 + s);
        else if ((q & 1) && chance(r, gro / 5u))
            accent(p, bar * 16 + s);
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
    for (v = 0; v < NDRUM; v++)
        for (w = 0; w < NSW; w++)
            p->hit[v][w] = 0;
    for (w = 0; w < NSW; w++)
        p->accent[w] = 0;

    for (bar = 0; bar < 4; bar++)
        base_bar(p, c, &r, bar);

    p->len = NSTEPS;
    /* Keep the current rate: AMI changes the pattern, not the sequencer clock. */
}

void ami909_mutate(dpart_t *p, const ami909_cfg_t *c, uint32_t *rng)
{
    uint32_t r = rng && *rng ? *rng : 1u;
    unsigned amount = 3u + (unsigned)c->evolution * 21u / 127u;
    unsigned i;
    for (i = 0; i < amount; i++) {
        int s = (int)(rnd(&r) % NSTEPS);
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
            s = (s + 1 + (int)(rnd(&r) & 1u)) % NSTEPS;
            if (sm_get(p->hit[BD], s))
                p->hit[BD][s >> 5] &= ~(1u << (s & 31));
            else if ((s & 3) != 0)
                hit(p, BD, s);
        }
    }
    p->len = NSTEPS;
    if (rng)
        *rng = r;
}

/* Turn the current groove into a four-bar breakdown. This edits pattern bits only:
 * bar 1 is the reference, bar 2 loosens the percussion, bar 3 opens space and
 * bar 4 leaves sparse kick anchors plus a short hand-off fill. */
void ami909_breakdown(dpart_t *p, const ami909_cfg_t *c, uint32_t *rng)
{
    uint32_t r = rng && *rng ? *rng : 1u;
    unsigned bar, s;
    unsigned evo = c->evolution, gro = c->groove;

    for (bar = 0; bar < 4; ++bar) {
        for (s = 0; s < 16; ++s) {
            unsigned step = bar * 16u + s;
            unsigned v;
            for (v = 1; v < NDRUM; ++v) {
                unsigned remove = bar == 0 ? 0u :
                    bar == 1 ? 8u + evo / 12u :
                    bar == 2 ? 27u + evo / 5u :
                               52u + evo / 3u;
                /* Hats and cymbals give up space sooner than the backbeat. */
                if (v == CH || v == OH || v == CR || v == RD)
                    remove += bar == 1 ? 8u : bar == 2 ? 15u : 18u;
                if (sm_get(p->hit[v], (int)step) && chance(&r, remove))
                    p->hit[v][step >> 5] &= ~(1u << (step & 31u));
            }

            /* Keep the kick recognizable, then reduce it to phrase anchors. */
            if (bar >= 2 && sm_get(p->hit[BD], (int)step)) {
                if (s != 0 && s != 8 &&
                    chance(&r, bar == 2 ? 72u : 100u))
                    p->hit[BD][step >> 5] &= ~(1u << (step & 31u));
                else if (bar == 3 && s == 8 && chance(&r, 42u))
                    p->hit[BD][step >> 5] &= ~(1u << (step & 31u));
            }

            if (sm_get(p->accent, (int)step) &&
                chance(&r, bar == 0 ? 0u : bar == 1 ? 12u : bar == 2 ? 42u : 76u))
                p->accent[step >> 5] &= ~(1u << (step & 31u));
        }
    }

    /* A restrained hand-off fill: a few late percussion events, never a new kick. */
    if (gro > 24u && evo > 18u) {
        if (chance(&r, 24u + gro / 3u))
            hit(p, SD, 60);
        if (chance(&r, 18u + evo / 3u))
            hit(p, RS, 62);
        if (chance(&r, 12u + evo / 4u))
            hit(p, HT, 63);
    }

    p->len = NSTEPS;
    if (rng)
        *rng = r;
}
