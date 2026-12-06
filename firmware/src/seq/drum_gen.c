/* SPDX-License-Identifier: GPL-3.0-only */
/* Offline 808 MAP groove generator.
 * MAP interpolation is adapted from Mutable Instruments Grids, Copyright 2011-2012
 * Emilie Gillet, GPL-3.0-or-later. The generated pattern is applied in the main
 * loop; this file is never called from the audio ISR. */
#include "drum_gen.h"
#include "x0x_grids_map.h"
#include "../dsp/drum808.h"

#define DG_ROW_KICK D8_BD
#define DG_ROW_SNARE D8_SD
#define DG_ROW_CH D8_CH
#define DG_ROW_OH D8_OH

drum_gen_cfg_t drum_gen_session = {
    0xACE1u, 0xACE1u, DG_TECHNO, {72, 42, 68, 42}, {0, 0, 0, 0}
};

static const uint8_t dg_xy[DG_NSTYLES][2] = {
    {76, 132},       /* TECHNO: anchored, medium-density Grids region */
    {196, 68},       /* BREAKBEAT: syncopated region */
    {220, 204}       /* IDM: denser, less conventional region */
};

static uint16_t dg_random(drum_gen_cfg_t *g)
{
    uint16_t x = g->rng ? g->rng : 0xACE1u;
    x = (uint16_t)((x >> 1) ^ ((x & 1u) ? 0xB400u : 0u));
    g->rng = x;
    return x;
}

static unsigned dg_byte(unsigned p) { return (p * 255u + 50u) / 100u; }

/* Grids' 8-bit bilinear interpolation, retaining its original truncation. */
static unsigned dg_mix(unsigned a, unsigned b, unsigned balance)
{
    return (a * (255u - balance) + b * balance) >> 8;
}

static unsigned dg_level(unsigned x, unsigned y, int ch, int step)
{
    unsigned ix = x >> 6, iy = y >> 6;
    unsigned xb = (x << 2) & 255u, yb = (y << 2) & 255u;
    return dg_mix(dg_mix(drum_gen_map[ix][iy][ch][step],
                        drum_gen_map[ix + 1u][iy][ch][step], xb),
                  dg_mix(drum_gen_map[ix][iy + 1u][ch][step],
                        drum_gen_map[ix + 1u][iy + 1u][ch][step], xb), yb);
}

static unsigned dg_level_for(const drum_gen_cfg_t *g, int ch, int step, int bar)
{
    static const int8_t bx[DG_NSTYLES][4] = {
        {0, 5, -3, 7}, {0, 18, -12, 10}, {0, 31, -21, 43}
    };
    static const int8_t by[DG_NSTYLES][4] = {
        {0, -4, 6, -2}, {0, 13, -17, 8}, {0, -25, 19, -37}
    };
    int style = g->style;
    int x = (int)dg_xy[style][0] + bx[style][bar & 3];
    int y = (int)dg_xy[style][1] + by[style][bar & 3];
    /* NEW selects a small, bounded neighbourhood; no chaos control or random
     * per-step perturbation. The bar-to-bar map movement is style-dependent. */
    if (style == DG_TECHNO) {
        x += (int)(g->map_seed & 7u) - 3;
        y += (int)((g->map_seed >> 3) & 7u) - 3;
    } else if (style == DG_BREAKBEAT) {
        x += (int)(g->map_seed & 15u) - 7;
        y += (int)((g->map_seed >> 4) & 15u) - 7;
    } else {
        x += (int)(g->map_seed & 31u) - 15;
        y += (int)((g->map_seed >> 5) & 31u) - 15;
    }
    if (x < 0) x = 0;
    if (x > 255) x = 255;
    if (y < 0) y = 0;
    if (y > 255) y = 255;
    return dg_level((unsigned)x, (unsigned)y, ch, step);
}

void drum_gen_init(uint16_t seed)
{
    drum_gen_session.rng = seed ? seed : 0xACE1u;
    drum_gen_session.map_seed = drum_gen_session.rng;
    drum_gen_session.style = DG_TECHNO;
    drum_gen_session.fill[DG_KICK] = 72;
    drum_gen_session.fill[DG_SNARE] = 42;
    drum_gen_session.fill[DG_CLOSED_HAT] = 68;
    drum_gen_session.fill[DG_OPEN_HAT] = 42;
    drum_gen_session.offset[DG_KICK] = 0;
    drum_gen_session.offset[DG_SNARE] = 0;
    drum_gen_session.offset[DG_CLOSED_HAT] = 0;
    drum_gen_session.offset[DG_OPEN_HAT] = 0;
}

void drum_gen_normalize(drum_gen_cfg_t *g, int pattern_len)
{
    int ch, limit = pattern_len < 1 ? 1 : pattern_len > NSTEPS ? NSTEPS : pattern_len;
    if (g->style >= DG_NSTYLES) g->style = DG_TECHNO;
    for (ch = 0; ch < DG_CHANNELS; ch++) {
        if (g->fill[ch] > 100) g->fill[ch] = 100;
        g->offset[ch] %= (uint8_t)(limit < 16 ? limit : 16);
    }
}

static uint32_t dg_range(int len, int word)
{
    int n = len - word * 32;
    return n <= 0 ? 0u : n >= 32 ? ~0u : (1u << n) - 1u;
}

static int dg_row(int ch)
{
    static const uint8_t row[DG_CHANNELS] = {
        DG_ROW_KICK, DG_ROW_SNARE, DG_ROW_CH, DG_ROW_OH
    };
    return row[ch];
}

static void dg_begin(const dpart_t *d, const drum_gen_cfg_t *g, drum_gen_edit_t *e)
{
    int ch, w;
    e->cfg = *g;
    for (w = 0; w < NSW; w++) {
        e->accent[w] = d->accent[w];
        for (ch = 0; ch < DG_CHANNELS; ch++)
            e->hit[ch][w] = d->hit[dg_row(ch)][w];
    }
}

static int dg_protected(int style, int ch, int step)
{
    int s = step & 15;
    if (ch == DG_KICK)
        return style == DG_TECHNO ? (s % 4 == 0) : s == 0;
    if (ch == DG_SNARE && style != DG_IDM)
        return s == 4 || s == 12;
    return 0;
}

static int dg_wants_hit(const drum_gen_cfg_t *g, int ch, int step, int bar, unsigned level)
{
    int s = (step + g->offset[ch]) & 15;
    unsigned threshold = 255u - dg_byte(g->fill[ch]);
    int style = g->style;
    if (!g->fill[ch]) return 0;
    if (style == DG_TECHNO) {
        if (ch == DG_KICK)
            return (s % 4 == 0) || (level > threshold + 28u && (s % 4 == 2));
        if (ch == DG_SNARE)
            return (s == 4 || s == 12) || (level > threshold + 42u && (s % 4 == 2));
        if (ch == DG_CLOSED_HAT)
            return ((s & 1) == 0 && level + 18u > threshold) || level > threshold + 48u;
        return (s % 4 == 2 && level > (threshold > 28u ? threshold - 28u : 0u));
    }
    if (style == DG_BREAKBEAT) {
        if (ch == DG_KICK)
            return s == 0 || (level > threshold + 12u && (s % 4 == 2 || s % 4 == 3 || s == 7 || s == 14));
        if (ch == DG_SNARE) {
            int backbeat = (bar & 1) ? (s == 3 || s == 11) : (s == 4 || s == 12);
            return backbeat || (level > threshold + 25u && (s % 4 == 1 || s % 4 == 3));
        }
        if (ch == DG_CLOSED_HAT)
            return level > threshold + 4u;
        return (s % 4 >= 2 && level > threshold + 20u);
    }
    /* IDM: independent 5/7/11-step accents create controlled polyrhythmic motion. */
    if (ch == DG_KICK)
        return s == 0 || ((s + bar * 3) % 5 == 0 && level > threshold + 8u);
    if (ch == DG_SNARE)
        return ((s + bar * 2) % 7 == 3 || (s + bar * 2) % 7 == 6) && level > (threshold > 8u ? threshold - 8u : 0u);
    if (ch == DG_CLOSED_HAT)
        return level > threshold + 8u && ((s + bar) % 5 != 0);
    return level > (threshold > 8u ? threshold - 8u : 0u) && ((s + bar * 2) % 7 == 2 || (s + bar * 2) % 7 == 5);
}

static void dg_make_map(const dpart_t *d, drum_gen_edit_t *e)
{
    uint32_t generated[NSW] = {0}, old[NSW] = {0};
    int ch, w, step, bar;
    for (w = 0; w < NSW; w++) {
        uint32_t mask = dg_range(d->len, w);
        for (ch = 0; ch < DG_CHANNELS; ch++) {
            old[w] |= e->hit[ch][w];
            e->hit[ch][w] &= ~mask;
        }
    }
    for (step = 0; step < d->len; step++) {
        int current_bar = step >> 4, s = step & 15;
        unsigned level[3];
        unsigned open_level;
        int open_hit;
        for (ch = 0; ch < 3; ch++)
            level[ch] = dg_level_for(&e->cfg, ch, s, current_bar);
        open_level = dg_level_for(&e->cfg, 2, (s + 7) & 15, current_bar);
        open_hit = dg_wants_hit(&e->cfg, DG_OPEN_HAT, step, current_bar, open_level);
        for (ch = 0; ch < DG_CHANNELS; ch++) {
            int map_ch = ch == DG_KICK ? 0 : ch == DG_SNARE ? 1 : 2;
            unsigned v = ch == DG_OPEN_HAT ? open_level : level[map_ch];
            int hit = ch == DG_OPEN_HAT ? open_hit : dg_wants_hit(&e->cfg, ch, step, current_bar, v);
            /* The two hat lanes are complementary on a step, not duplicates. */
            if (ch == DG_CLOSED_HAT && open_hit) hit = 0;
            if (hit) {
                sm_set(e->hit[ch], step);
                {
                    int phase = (s + e->cfg.offset[ch]) & 15;
                    if ((ch == DG_KICK && (phase % 4 == 0)) ||
                        (ch == DG_SNARE && (phase == 4 || phase == 12)) ||
                        (v > 224u && ch >= DG_CLOSED_HAT))
                        sm_set(generated, step);
                }
            }
        }
    }
    /* Keep the fourth lane musically present: if MAP yielded no open hat in
     * a bar, place one on the strongest style-appropriate offbeat. IDM also
     * gets one mapped snare event per bar when its polyrhythmic map is empty. */
    for (bar = 0; bar < (d->len + 15) / 16; bar++) {
        int start = bar * 16, end = start + 16, has_oh = 0, has_snare = 0;
        int best_oh = -1, best_snare = -1;
        unsigned oh_level = 0, snare_level = 0;
        if (end > d->len) end = d->len;
        for (step = start; step < end; step++) {
            int phase_oh = ((step & 15) + e->cfg.offset[DG_OPEN_HAT]) & 15;
            int phase_snare = ((step & 15) + e->cfg.offset[DG_SNARE]) & 15;
            unsigned ov = dg_level_for(&e->cfg, 2, ((step & 15) + 7) & 15, bar);
            unsigned sv = dg_level_for(&e->cfg, 1, phase_snare, bar);
            int oh_allowed = e->cfg.style == DG_TECHNO ? phase_oh % 4 == 2 :
                             e->cfg.style == DG_BREAKBEAT ? phase_oh % 4 >= 2 :
                             ((phase_oh + bar * 2) % 7 == 2 || (phase_oh + bar * 2) % 7 == 5);
            int snare_allowed = (phase_snare + bar * 2) % 7 == 3 ||
                                (phase_snare + bar * 2) % 7 == 6;
            if (sm_get(e->hit[DG_OPEN_HAT], step)) has_oh = 1;
            if (sm_get(e->hit[DG_SNARE], step)) has_snare = 1;
            if (oh_allowed && (best_oh < 0 || ov > oh_level)) {
                best_oh = step;
                oh_level = ov;
            }
            if (snare_allowed && (best_snare < 0 || sv > snare_level)) {
                best_snare = step;
                snare_level = sv;
            }
        }
        if (!has_oh && e->cfg.fill[DG_OPEN_HAT] && best_oh >= 0) {
            uint32_t bit = 1u << (best_oh & 31);
            int word = best_oh >> 5;
            sm_set(e->hit[DG_OPEN_HAT], best_oh);
            e->hit[DG_CLOSED_HAT][word] &= ~bit;
            if (oh_level > 224u) sm_set(generated, best_oh);
        }
        if (e->cfg.style == DG_IDM && !has_snare && e->cfg.fill[DG_SNARE] && best_snare >= 0) {
            sm_set(e->hit[DG_SNARE], best_snare);
            sm_set(generated, best_snare);
        }
    }
    /* A shared accent row: clear only old accents owned solely by our four
     * target lanes. Any unrelated 808 voice keeps its existing accent. */
    for (w = 0; w < NSW; w++) {
        uint32_t unrelated = 0;
        int v;
        for (v = 0; v < NDRUM; v++)
            if (v != DG_ROW_KICK && v != DG_ROW_SNARE && v != DG_ROW_CH && v != DG_ROW_OH)
                unrelated |= d->hit[v][w];
        e->accent[w] = (d->accent[w] & ~(old[w] & dg_range(d->len, w) & ~unrelated)) |
                       (generated[w] & dg_range(d->len, w) & ~unrelated);
    }
}

static int dg_changed(const dpart_t *d, const drum_gen_edit_t *e)
{
    int ch, w;
    for (w = 0; w < NSW; w++) {
        if (d->accent[w] != e->accent[w]) return DG_CHANGED;
        for (ch = 0; ch < DG_CHANNELS; ch++)
            if (d->hit[dg_row(ch)][w] != e->hit[ch][w]) return DG_CHANGED;
    }
    return DG_UNCHANGED;
}

static int dg_valid(const dpart_t *d)
{
    return d && d->len >= 1 && d->len <= NSTEPS;
}

int drum_gen_new(const dpart_t *d, const drum_gen_cfg_t *g, drum_gen_edit_t *e)
{
    int bar;
    if (!g || !e || !dg_valid(d)) return DG_INVALID;
    dg_begin(d, g, e);
    drum_gen_normalize(&e->cfg, d->len);
    /* Each NEW gets a fresh but bounded map neighbourhood. No per-step chaos. */
    (void)dg_random(&e->cfg);
    e->cfg.map_seed = e->cfg.rng;
    for (bar = 0; bar < (d->len + 15) / 16; bar++)
        (void)dg_random(&e->cfg);
    dg_make_map(d, e);
    return dg_changed(d, e);
}

int drum_gen_mutate(const dpart_t *d, const drum_gen_cfg_t *g, drum_gen_edit_t *e)
{
    uint32_t changed[NSW] = {0}, generated[NSW] = {0};
    int ch, s, attempts, changes = 0, budget;
    int has_pattern = 0;
    if (!g || !e || !dg_valid(d)) return DG_INVALID;
    dg_begin(d, g, e);
    drum_gen_normalize(&e->cfg, d->len);
    for (ch = 0; ch < DG_CHANNELS; ch++)
        for (s = 0; s < d->len; s++)
            has_pattern |= sm_get(e->hit[ch], s);
    if (!has_pattern) return DG_NEW_FIRST;
    budget = 1 + (d->len - 1) / 32;
    for (attempts = 0; attempts < 128 && changes < budget; attempts++) {
        int pick = (int)(dg_random(&e->cfg) % (uint16_t)(d->len * DG_CHANNELS));
        ch = pick / d->len;
        s = pick % d->len;
        if (dg_protected(e->cfg.style, ch, (s + e->cfg.offset[ch]) & 15) || sm_get(changed, s)) continue;
        /* Avoid changing a step whose MAP salience is far from its threshold:
         * this keeps MUTATE musical rather than random. */
        {
            int bar = s >> 4, pos = (s + e->cfg.offset[ch]) & 15;
            int map_ch = ch == DG_KICK ? 0 : ch == DG_SNARE ? 1 : 2;
            unsigned level = dg_level_for(&e->cfg, map_ch, pos, bar);
            unsigned threshold = 255u - dg_byte(e->cfg.fill[ch]);
            unsigned distance = level > threshold ? level - threshold : threshold - level;
            if (distance > 72u) continue;
        }
        sm_flip(e->hit[ch], s);
        sm_set(changed, s);
        changes++;
    }
    if (!changes) return DG_UNCHANGED;
    for (s = 0; s < d->len; s++) {
        int any = 0;
        for (ch = 0; ch < DG_CHANNELS; ch++)
            any |= sm_get(e->hit[ch], s);
        if (any && ((s & 3) == 0 || (s & 3) == 2)) sm_set(generated, s);
    }
    for (s = 0; s < d->len; s++) {
        uint32_t bit = 1u << (s & 31);
        int w = s >> 5, unrelated = 0;
        if (!(changed[w] & bit)) continue;
        for (ch = 0; ch < NDRUM; ch++)
            if (ch != DG_ROW_KICK && ch != DG_ROW_SNARE && ch != DG_ROW_CH && ch != DG_ROW_OH)
                unrelated |= sm_get(d->hit[ch], s);
        if (!unrelated) {
            if (generated[w] & bit) e->accent[w] |= bit;
            else e->accent[w] &= ~bit;
        }
    }
    return dg_changed(d, e);
}

void drum_gen_apply(dpart_t *d, drum_gen_cfg_t *g, const drum_gen_edit_t *e)
{
    int ch, w;
    for (w = 0; w < NSW; w++) {
        for (ch = 0; ch < DG_CHANNELS; ch++)
            d->hit[dg_row(ch)][w] = e->hit[ch][w];
        d->accent[w] = e->accent[w];
    }
    *g = e->cfg;
}
