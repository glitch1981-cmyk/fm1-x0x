/* SPDX-License-Identifier: GPL-3.0-only */
/* AMI: deterministic, integer-only TR-909 rhythm generation. Main-loop only. */
#include "ami909.h"

enum { BD, SD, LT, MT, HT, RS, CP, CH, OH, CR, RD };

const char *const AMI_STYLE_NAMES[AMI_NSTYLES] = {
    "TIGHT", "ROLLING", "POLYRHYTHM", "SPARSE", "FREE"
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

static void hit(dpart_t *p, int voice, int step) { sm_set(p->hit[voice], step); }
static void accent(dpart_t *p, int step) { sm_set(p->accent, step); }

void ami909_defaults(ami909_cfg_t *c)
{
    c->groove = 24;
    c->density = 58;
    c->evolution = 44;
    c->style = AMI_TIGHT;
}

uint32_t ami909_new_seed(uint32_t entropy)
{
    uint32_t s = entropy * 2654435761u + 0x9E3779B9u;
    rnd(&s); rnd(&s);
    return s ? s : 1u;
}

static unsigned clamp7(unsigned v) { return v > 127u ? 127u : v; }

/* STYLE is a non-genre accompaniment character. It never overrides GROOVE:
 * GROOVE determines kick straightness; STYLE colours how the other voices
 * answer and interlock with that foundation. */
static void base_bar(dpart_t *p, const ami909_cfg_t *c, uint32_t *r,
                     unsigned bar, unsigned len)
{
    unsigned gro = clamp7(c->groove), den = clamp7(c->density);
    unsigned evo = clamp7(c->evolution);
    unsigned style = c->style < AMI_NSTYLES ? c->style : AMI_TIGHT;
    unsigned s;

    for (s = 0; s < 16u && bar * 16u + s < len; ++s) {
        unsigned step = bar * 16u + s, q = s & 15u;
        unsigned beat = q & 3u;
        unsigned later = (evo * bar) / 3u;
        int kick = 0, snare = 0;

        /* A continuous straight-to-broken kick spectrum.
         * At the low end, quarter-note anchors are dependable. As GROOVE
         * rises, anchors loosen and off-grid 16th positions become eligible. */
        if (beat == 0u) {
            unsigned anchor = 122u - gro / 2u;
            if (anchor < 58u) anchor = 58u;
            kick = chance(r, anchor);
        }
        if (gro > 12u && (beat == 2u || beat == 3u)) {
            unsigned sync = (gro - 12u) * 2u / 3u;
            if (sync > 72u) sync = 72u;
            if (chance(r, sync)) kick = 1;
        }
        if (gro > 56u && (q == 3u || q == 7u || q == 11u || q == 15u) &&
            chance(r, (gro - 56u) / 2u))
            kick = 1;
        if (bar && later && (q == 14u || q == 2u) && chance(r, later / 3u))
            kick = !kick;
        if (kick) hit(p, BD, (int)step);

        /* Snare remains a phrase landmark, but its response can be displaced
         * as GROOVE rises. STYLE changes its supporting vocabulary, not genre. */
        if (q == 4u || q == 12u) {
            unsigned keep = 116u - gro / 3u;
            if (chance(r, keep)) snare = 1;
        }
        if (gro > 42u && (q == 6u || q == 14u) &&
            chance(r, (gro - 42u) / 2u))
            snare = 1;
        if (bar && later && q == 12u && chance(r, later / 4u))
            snare = !snare;
        if (snare) hit(p, SD, (int)step);

        /* Timekeeping: density controls activity; style controls the way
         * the hats/percussion relate to the kick and snare. */
        switch (style) {
        case AMI_ROLLING:
            if ((q & 1u) && chance(r, 22u + den * 3u / 4u))
                hit(p, CH, (int)step);
            if ((q == 6u || q == 14u) && chance(r, 18u + den / 2u))
                hit(p, OH, (int)step);
            if ((q == 3u || q == 11u) && chance(r, 12u + gro / 2u))
                hit(p, RS, (int)step);
            break;
        case AMI_POLYRHYTHM:
            if ((q % 3u == 0u || q % 3u == 2u) && chance(r, 18u + den * 3u / 4u))
                hit(p, CH, (int)step);
            if ((q == 5u || q == 11u || q == 14u) && chance(r, 14u + den / 2u))
                hit(p, OH, (int)step);
            if ((q == 3u || q == 10u) && chance(r, 16u + gro / 2u))
                hit(p, RS, (int)step);
            break;
        case AMI_SPARSE:
            if ((q == 2u || q == 6u || q == 10u || q == 14u) &&
                chance(r, 8u + den / 2u))
                hit(p, CH, (int)step);
            if ((q == 6u || q == 14u) && chance(r, 8u + den / 3u))
                hit(p, OH, (int)step);
            if ((q == 3u || q == 11u) && chance(r, 8u + gro / 3u))
                hit(p, RS, (int)step);
            break;
        case AMI_FREE:
            if (chance(r, 8u + den * 3u / 4u + evo / 4u))
                hit(p, CH, (int)step);
            if (chance(r, 5u + den / 2u + gro / 4u))
                hit(p, OH, (int)step);
            if (chance(r, 6u + gro / 2u + evo / 4u))
                hit(p, RS, (int)step);
            break;
        default: /* TIGHT */
            if (!(q & 1u) && chance(r, 28u + den * 3u / 4u))
                hit(p, CH, (int)step);
            if ((q == 2u || q == 10u) && chance(r, 10u + den / 3u))
                hit(p, OH, (int)step);
            if ((q == 6u || q == 14u) && chance(r, 8u + gro / 3u))
                hit(p, RS, (int)step);
            break;
        }

        /* Toms are phrase answers, not random filler on every free step. */
        if ((q == 7u || q == 15u) && chance(r, 5u + den / 2u + evo / 3u))
            hit(p, (int)(rnd(r) % 3u) + LT, (int)step);
        if ((q == 3u || q == 11u || q == 14u) &&
            chance(r, 3u + den / 3u + evo / 3u))
            hit(p, (int)(rnd(r) % 2u) + MT, (int)step);
        if ((q == 15u || (style == AMI_FREE && q == 7u)) &&
            chance(r, 4u + evo / 3u))
            hit(p, HT, (int)step);

        /* Clap doubles selected backbeat accents; crash marks phrase edges. */
        if ((q == 4u || q == 12u) && chance(r, 5u + den / 3u))
            hit(p, CP, (int)step);
        if ((q == 0u || q == 8u) && chance(r, 3u + den / 10u + evo / 5u))
            hit(p, CR, (int)step);

        /* Ride can carry a pulse or appear as a sparse counterline. */
        if (style == AMI_ROLLING) {
            if ((q & 1u) && chance(r, 12u + den / 2u)) hit(p, RD, (int)step);
        } else if (style == AMI_POLYRHYTHM) {
            if ((q % 3u == 1u) && chance(r, 10u + den / 2u)) hit(p, RD, (int)step);
        } else if (style == AMI_SPARSE) {
            if ((q == 0u || q == 8u) && chance(r, 5u + den / 3u)) hit(p, RD, (int)step);
        } else if (chance(r, 3u + den / 5u + gro / 10u)) {
            hit(p, RD, (int)step);
        }

        /* Evolution ornaments remain active on a single 16-step bar. */
        if (evo && (q == 1u || q == 5u || q == 9u || q == 13u) && chance(r, evo / 5u))
            hit(p, (q == 5u || q == 13u) ? RS : CH, (int)step);
        if (evo > 48u && (q == 6u || q == 14u) && chance(r, (evo - 48u) / 4u))
            hit(p, (int)(rnd(r) % 3u) + LT, (int)step);

        /* A little phrase-level movement; never a guaranteed pile-up. */
        if (bar && later && (q == 7u || q == 15u) && chance(r, later / 3u)) {
            int voice = style == AMI_SPARSE ? RS : (int)(rnd(r) % 3u) + LT;
            hit(p, voice, (int)step);
        }

        if ((q == 0u || q == 4u || q == 8u || q == 12u) &&
            chance(r, 14u + evo / 3u))
            accent(p, (int)step);
        else if ((q & 1u) && chance(r, gro / 4u))
            accent(p, (int)step);
    }
}


/* Live single-voice generator. It writes only the selected voice's hit mask.
 * Density is a musical tier control: core events arrive first, then support,
 * then syncopations and ornaments. FEEL changes straightness, SHIFT rotates
 * the finished phrase, and GROOVE changes the generated variation. */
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

void ami909_live_generate(dpart_t *p, int voice, const ami909_live_cfg_t *c, uint32_t seed)
{
    uint32_t r = seed ? seed : 1u;
    unsigned len = p->len, step, den, gro, feel, shift;
    uint32_t mask[NSW] = {0u, 0u};
    if (voice < 0 || voice >= NDRUM || !c) return;
    if (len < 1u || len > NSTEPS) len = 16u;
    den = clamp7(c->density);
    gro = clamp7(c->groove);
    feel = clamp7(c->feel);
    shift = c->shift > 8 ? 8u : c->shift < -8 ? 0u : (unsigned)(c->shift + 8);
    if (!den) {
        p->hit[voice][0] = 0u;
        p->hit[voice][1] = 0u;
        p->len = (uint8_t)len;
        return;
    }
    /* Rebuild only this voice. The other ten lanes and shared accents survive. */
    p->hit[voice][0] = 0u;
    p->hit[voice][1] = 0u;
    /* Keep the random sequence fixed while the controls move: this makes
     * density changes add/remove ranked events instead of reshuffling them. */
    for (step = 0; step < len; ++step) {
        unsigned q = step & 15u;
        unsigned bar = step >> 4;
        unsigned sync_threshold = 112u - feel * 3u / 4u;
        unsigned ornament = 116u - gro / 3u;
        switch (voice) {
        case BD:
            live_candidate(mask, (int)step, den, 5u, &r); /* dependable anchors */
            if ((q == 2u || q == 6u || q == 10u || q == 14u))
                live_candidate(mask, (int)step, den, 44u + (127u - gro) / 5u, &r);
            if ((q == 3u || q == 7u || q == 11u || q == 15u))
                live_candidate(mask, (int)step, den, sync_threshold, &r);
            break;
        case SD:
            if (q == 4u || q == 12u) live_candidate(mask, (int)step, den, 8u, &r);
            if (q == 2u || q == 6u || q == 10u || q == 14u)
                live_candidate(mask, (int)step, den, 72u - feel / 4u, &r);
            if ((q == 7u || q == 15u) && bar % 2u == 1u)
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
            if ((q == 2u || q == 6u || q == 10u || q == 14u))
                live_candidate(mask, (int)step, den, 42u, &r);
            if ((q == 3u || q == 7u || q == 11u || q == 15u))
                live_candidate(mask, (int)step, den, sync_threshold, &r);
            break;
        case CP:
            if (q == 4u || q == 12u) live_candidate(mask, (int)step, den, 48u, &r);
            if (q == 0u || q == 8u) live_candidate(mask, (int)step, den, ornament, &r);
            break;
        case CH:
            if (!(q & 1u)) live_candidate(mask, (int)step, den, 4u, &r);
            else live_candidate(mask, (int)step, den, sync_threshold, &r);
            break;
        case OH:
            if (q == 6u || q == 14u) live_candidate(mask, (int)step, den, 54u, &r);
            if (q == 2u || q == 10u) live_candidate(mask, (int)step, den, ornament, &r);
            break;
        case CR:
            if (q == 0u && (bar & 1u) == 0u) live_candidate(mask, (int)step, den, 72u, &r);
            if (q == 8u) live_candidate(mask, (int)step, den, ornament, &r);
            break;
        case RD:
            if ((q & 3u) == 0u) live_candidate(mask, (int)step, den, 30u, &r);
            if ((q & 3u) == 2u) live_candidate(mask, (int)step, den, 76u - feel / 5u, &r);
            if ((q & 3u) == 1u) live_candidate(mask, (int)step, den, ornament, &r);
            break;
        default: break;
        }
        /* A little extra syncopation at high FEEL; the core kick anchors above
         * are deliberately exempt so the instrument keeps its identity. */
        if (feel > 72u && voice != BD && (q & 3u) == 3u)
            live_candidate(mask, (int)step, den, 120u - feel / 2u, &r);
    }
    /* Apply the requested step displacement after generating the phrase. */
    {
        unsigned offset = shift ? (shift + len - 8u) % len : 0u;
        for (step = 0; step < len; ++step) {
            unsigned from = step;
            unsigned to = (step + offset) % len;
            if (mask[from >> 5] & (1u << (from & 31u)))
                p->hit[voice][to >> 5] |= 1u << (to & 31u);
        }
    }
    p->len = (uint8_t)len;
}

void ami909_live_breakdown(dpart_t *p, int voice, ami909_live_cfg_t *c)
{
    unsigned len = p->len, step;
    uint32_t keep[NSW] = {0u, 0u};
    if (voice < 0 || voice >= NDRUM || !c) return;
    if (len < 1u || len > NSTEPS) len = 16u;
    /* Each press moves down one density tier; repeated presses reach silence. */
    c->density = c->density > 24u ? (uint8_t)(c->density - 24u) : 0u;
    for (step = 0; step < len; ++step) {
        unsigned q = step & 15u;
        int core = 0;
        switch (voice) {
        case BD: core = (q == 0u || q == 8u); break;
        case SD: core = (q == 4u || q == 12u); break;
        case CH: core = (q == 0u || q == 4u || q == 8u || q == 12u); break;
        case RD: core = (q == 0u || q == 8u); break;
        case CR: core = (q == 0u); break;
        default: core = 0; break;
        }
        if (sm_get(p->hit[voice], (int)step) && (core || (step & 1u) == 0u))
            keep[step >> 5] |= 1u << (step & 31u);
    }
    p->hit[voice][0] = keep[0];
    p->hit[voice][1] = keep[1];
    p->len = (uint8_t)len;
}

static int mutate_voice(uint32_t *r)
{
    /* Weighted toward supporting voices; the kick is mutated separately. */
    static const uint8_t voices[] = {SD, SD, LT, MT, HT, RS, CP, CH, CH, OH, CR, RD};
    return voices[rnd(r) % (sizeof voices / sizeof voices[0])];
}

void ami909_generate(dpart_t *p, const ami909_cfg_t *c, uint32_t seed)
{
    uint32_t r = seed ? seed : 1u;
    int v, w;
    unsigned bar, len = p->len;
    if (len < 1u || len > NSTEPS) len = 16u;
    for (v = 0; v < NDRUM; ++v)
        for (w = 0; w < NSW; ++w) p->hit[v][w] = 0;
    for (w = 0; w < NSW; ++w) p->accent[w] = 0;
    for (bar = 0; bar * 16u < len; ++bar) base_bar(p, c, &r, bar, len);
    /* DENSITY trims or adds supporting events without changing the kick. */
    {
        unsigned den = clamp7(c->density), step;
        static const uint8_t support[] = {LT, MT, HT, RS, CP, CH, OH, CR, RD};
        for (step = 0; step < len; ++step) {
            unsigned j, q = step & 15u;
            if (den < 48u) {
                unsigned thin = (48u - den) * 2u / 3u;
                for (j = 0; j < sizeof support; ++j)
                    if (sm_get(p->hit[support[j]], (int)step) && chance(&r, thin))
                        p->hit[support[j]][step >> 5] &= ~(1u << (step & 31u));
            } else if (den > 80u) {
                unsigned fill = (den - 80u) / 3u;
                if ((q & 1u) && !sm_get(p->hit[CH], (int)step) && chance(&r, fill)) hit(p, CH, (int)step);
                if ((q == 6u || q == 14u) && !sm_get(p->hit[RD], (int)step) && chance(&r, fill / 2u)) hit(p, RD, (int)step);
            }
        }
    }
    p->len = (uint8_t)len;
}

void ami909_mutate(dpart_t *p, const ami909_cfg_t *c, uint32_t *rng)
{
    uint32_t r = rng && *rng ? *rng : 1u;
    unsigned amount = 3u + clamp7(c->evolution) * 21u / 127u;
    unsigned len = p->len, i, gro = clamp7(c->groove);
    if (len < 1u || len > NSTEPS) len = 16u;
    for (i = 0; i < amount; ++i) {
        int s = (int)(rnd(&r) % len);
        int v = mutate_voice(&r);
        if (chance(&r, 58u + gro / 4u)) {
            if (sm_get(p->hit[v], s)) p->hit[v][s >> 5] &= ~(1u << (s & 31));
            else hit(p, v, s);
        }
        if (chance(&r, 18u + gro / 3u)) {
            if (sm_get(p->accent, s)) p->accent[s >> 5] &= ~(1u << (s & 31));
            else accent(p, s);
        }
        /* Higher GROOVE allows occasional kick displacement/addition. */
        if (gro > 48u && chance(&r, (gro - 48u) * 3u / 4u)) {
            s = (s + 1 + (int)(rnd(&r) & 1u)) % (int)len;
            if (sm_get(p->hit[BD], s)) p->hit[BD][s >> 5] &= ~(1u << (s & 31));
            else if ((s & 3) != 0) hit(p, BD, s);
        }
    }
    p->len = (uint8_t)len;
    if (rng) *rng = r;
}

/* Preserve the opening, then progressively remove supporting voices and
 * finally thin the kick to leave a recognizable but sparse hand-off. */
void ami909_breakdown(dpart_t *p, const ami909_cfg_t *c, uint32_t *rng)
{
    uint32_t r = rng && *rng ? *rng : 1u;
    unsigned len = p->len, step, evo = clamp7(c->evolution), gro = clamp7(c->groove);
    if (len < 1u || len > NSTEPS) len = 16u;
    for (step = 0; step < len; ++step) {
        unsigned phase, v;
        if (len <= 16u)
            phase = step < len / 2u ? 0u : step < (len * 3u) / 4u ? 1u :
                    step < (len * 7u) / 8u ? 2u : 3u;
        else if (len <= 32u) {
            unsigned into_second = step > 15u ? step - 16u : 0u;
            phase = step < 16u ? 0u : into_second < 6u ? 1u : into_second < 11u ? 2u : 3u;
        } else phase = step / 16u;
        for (v = 1; v < NDRUM; ++v) {
            unsigned remove = phase == 0u ? 0u : phase == 1u ? 8u + evo / 12u :
                              phase == 2u ? 27u + evo / 5u : 52u + evo / 3u;
            if (v == CH || v == OH || v == CR || v == RD)
                remove += phase == 1u ? 8u : phase == 2u ? 15u : phase == 3u ? 18u : 0u;
            if (sm_get(p->hit[v], (int)step) && chance(&r, remove))
                p->hit[v][step >> 5] &= ~(1u << (step & 31u));
        }
        if (phase >= 2u && sm_get(p->hit[BD], (int)step)) {
            unsigned in_bar = step & 15u;
            if (in_bar != 0u && in_bar != 8u && chance(&r, phase == 2u ? 72u : 100u))
                p->hit[BD][step >> 5] &= ~(1u << (step & 31u));
            else if (phase == 3u && in_bar == 8u && chance(&r, 42u))
                p->hit[BD][step >> 5] &= ~(1u << (step & 31u));
        }
        if (sm_get(p->accent, (int)step) &&
            chance(&r, phase == 0u ? 0u : phase == 1u ? 12u : phase == 2u ? 42u : 76u))
            p->accent[step >> 5] &= ~(1u << (step & 31u));
    }
    if (len >= 4u && gro > 24u && evo > 18u) {
        if (chance(&r, 24u + gro / 3u)) hit(p, SD, (int)len - 4);
        if (chance(&r, 18u + evo / 3u)) hit(p, RS, (int)len - 2);
        if (chance(&r, 12u + evo / 4u)) hit(p, HT, (int)len - 1);
    }
    p->len = (uint8_t)len;
    if (rng) *rng = r;
}
