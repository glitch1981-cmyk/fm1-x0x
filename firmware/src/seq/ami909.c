/* SPDX-License-Identifier: GPL-3.0-only */
/* AMI 909: deterministic, integer-only per-voice rhythm generation. Main-loop only. */
#include "ami909.h"

enum { BD, SD, LT, MT, HT, RS, CP, CH, OH, CR, RD };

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

void ami909_defaults(ami909_cfg_t *c)
{
    c->groove = 24u;
    c->density = 58u;
}

uint32_t ami909_new_seed(uint32_t entropy)
{
    uint32_t s = entropy * 2654435761u + 0x9E3779B9u;
    rnd(&s);
    rnd(&s);
    return s ? s : 1u;
}

static unsigned clamp7(unsigned v) { return v > 127u ? 127u : v; }

static unsigned live_prob(unsigned density, unsigned threshold)
{
    if (density <= threshold) return 0u;
    return (density - threshold) * 127u / (127u - threshold);
}

static void live_candidate(uint32_t mask[NSW], int step, unsigned density,
                           unsigned threshold, uint32_t *r)
{
    if (chance(r, live_prob(density, threshold)))
        mask[step >> 5] |= 1u << (step & 31u);
}

static void live_anchor(uint32_t mask[NSW], int step, unsigned density, uint32_t *r)
{
    unsigned p = density >= 32u ? 127u : density * 127u / 32u;
    if (chance(r, p))
        mask[step >> 5] |= 1u << (step & 31u);
}

/* Rebuild one lane only. Density adds ranked events without reshuffling them. */
void ami909_live_generate(dpart_t *p, int voice, const ami909_live_cfg_t *c, uint32_t seed)
{
    uint32_t r = seed ? seed : 1u;
    unsigned len, step, den, gro, feel, shift;
    uint32_t mask[NSW] = {0u, 0u};

    if (!p || !c || voice < 0 || voice >= NDRUM) return;
    len = p->len;
    if (len < 1u || len > NSTEPS) len = 16u;
    den = clamp7(c->density);
    gro = clamp7(c->groove);
    feel = clamp7(c->feel);
    shift = c->shift > 8 ? 8u : c->shift < -8 ? 0u : (unsigned)(c->shift + 8);

    p->hit[voice][0] = 0u;
    p->hit[voice][1] = 0u;
    if (!den) {
        p->len = (uint8_t)len;
        return;
    }

    for (step = 0; step < len; ++step) {
        unsigned q = step & 15u;
        unsigned bar = step >> 4;
        unsigned sync_threshold = 112u - feel * 3u / 4u;
        unsigned ornament = 116u - gro / 3u;

        switch (voice) {
        case BD:
            /* Quarter-note anchors only; offbeats are separate groove events. */
            if ((q & 3u) == 0u)
                live_anchor(mask, (int)step, den, &r);
            if (q == 2u || q == 6u || q == 10u || q == 14u)
                live_candidate(mask, (int)step, den, 44u + (127u - gro) / 5u, &r);
            if (q == 3u || q == 7u || q == 11u || q == 15u)
                live_candidate(mask, (int)step, den, sync_threshold, &r);
            break;
        case SD:
            if (q == 4u || q == 12u) live_anchor(mask, (int)step, den, &r);
            if (q == 2u || q == 6u || q == 10u || q == 14u)
                live_candidate(mask, (int)step, den, 72u - feel / 4u, &r);
            if ((q == 7u || q == 15u) && (bar & 1u))
                live_candidate(mask, (int)step, den, ornament, &r);
            break;
        case LT:
            if (q == 7u || q == 15u) live_candidate(mask, (int)step, den, 60u, &r);
            if (q == 3u || q == 11u) live_candidate(mask, (int)step, den, ornament, &r);
            break;
        case MT:
            if (q == 3u || q == 11u) live_candidate(mask, (int)step, den, 68u, &r);
            if (q == 7u || q == 15u) live_candidate(mask, (int)step, den, ornament, &r);
            break;
        case HT:
            if (q == 15u) live_candidate(mask, (int)step, den, 66u, &r);
            if (q == 7u) live_candidate(mask, (int)step, den, ornament, &r);
            break;
        case RS:
            if (q == 2u || q == 6u || q == 10u || q == 14u)
                live_candidate(mask, (int)step, den, 42u, &r);
            if (q == 3u || q == 7u || q == 11u || q == 15u)
                live_candidate(mask, (int)step, den, sync_threshold, &r);
            break;
        case CP:
            if (q == 4u || q == 12u) live_candidate(mask, (int)step, den, 48u, &r);
            if (q == 0u || q == 8u) live_candidate(mask, (int)step, den, ornament, &r);
            break;
        case CH:
            if (!(q & 1u)) live_anchor(mask, (int)step, den, &r);
            else live_candidate(mask, (int)step, den, sync_threshold, &r);
            break;
        case OH:
            if (q == 6u || q == 14u) live_candidate(mask, (int)step, den, 54u, &r);
            if (q == 2u || q == 10u) live_candidate(mask, (int)step, den, ornament, &r);
            break;
        case CR:
            if (q == 0u && !(bar & 1u)) live_candidate(mask, (int)step, den, 72u, &r);
            if (q == 8u) live_candidate(mask, (int)step, den, ornament, &r);
            break;
        case RD:
            if ((q & 3u) == 0u) live_anchor(mask, (int)step, den, &r);
            if ((q & 3u) == 2u) live_candidate(mask, (int)step, den, 76u - feel / 5u, &r);
            if ((q & 3u) == 1u) live_candidate(mask, (int)step, den, ornament, &r);
            break;
        default:
            break;
        }

        /* High FEEL adds syncopation to supporting lanes, never the kick. */
        if (feel > 72u && voice != BD && (q & 3u) == 3u)
            live_candidate(mask, (int)step, den, 120u - feel / 2u, &r);
    }

    /* Apply signed step displacement after generating the phrase. */
    {
        unsigned offset = shift ? (shift + len - 8u) % len : 0u;
        for (step = 0; step < len; ++step) {
            unsigned to = (step + offset) % len;
            if (mask[step >> 5] & (1u << (step & 31u)))
                p->hit[voice][to >> 5] |= 1u << (to & 31u);
        }
    }
    p->len = (uint8_t)len;
}

void ami909_live_breakdown(dpart_t *p, int voice, ami909_live_cfg_t *c, uint32_t seed)
{
    if (!p || !c || voice < 0 || voice >= NDRUM) return;
    c->density = c->density > 24u ? (uint8_t)(c->density - 24u) : 0u;
    ami909_live_generate(p, voice, c, seed);
}
