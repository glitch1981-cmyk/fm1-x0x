/* SPDX-License-Identifier: GPL-3.0-only
 * FM6 per-voice control state, adapted from the Apache-2.0 msfa/Dexed C port
 * in hugelton/Felucca/firmware/src/fm6_core.c.
 *
 * This module prepares frame targets only. The arbitrary-span operator
 * renderer and the part-shared LFO clock are owned by the audio adapter.
 */
#ifndef X0X_FM6_VOICE_H
#define X0X_FM6_VOICE_H

#include <stdint.h>
#include "fm6_envelope.h"
#include "fm6_pitch.h"
#include "fm6_span.h"

typedef struct {
    int32_t level_in;
    int32_t gain_out;
    int32_t freq;
    int32_t phase;
} fm6_voice_operator_t;

typedef struct {
    fm6_env_t env[6];
    fm6_voice_operator_t op[6];
    int32_t base[6];
    int32_t fb[2];
    fm6_penv_t penv;
    uint8_t fixed;
    uint8_t live;
    uint8_t down;
    uint8_t rsv;
    int32_t dc;
} fm6_voice_t;

typedef struct {
    const uint32_t *exp2;
    const uint16_t *detune;
    const int32_t *fine;
    uint32_t freq_rate_scale;
    uint32_t penv_unit;
    int32_t ams_c0;
    int32_t ams_k;
} fm6_voice_tables_t;

static const uint8_t fm6_voice_pms[8] = {0, 10, 20, 33, 55, 92, 153, 255};
static const uint32_t fm6_voice_amsens[4] = {0, 4342338, 7171437, 16777216};

static inline uint32_t fm6_voice_carriers(uint32_t alg)
{
    uint32_t k, carriers = 0;
    const uint8_t *route = fm6_span_alg[alg & 31u];
    for (k = 0; k < 6u; ++k)
        carriers |= ((route[k] & 3u) ? 0u : 1u) << k;
    return carriers;
}

/* Fresh voices reset phase/gain/feedback/DC. Retriggers preserve them. */
static inline void fm6_voice_init(fm6_voice_t *n, const uint8_t *patch,
                                  int32_t note, int32_t velocity, int fresh,
                                  const fm6_voice_tables_t *tables)
{
    uint32_t k;
    note = note < 0 ? 0 : note > 127 ? 127 : note;
    if (fresh) {
        for (k = 0; k < 6u; ++k)
            n->op[k].phase = n->op[k].gain_out = 0;
        n->fb[0] = n->fb[1] = 0;
        n->dc = 0;
    }
    n->fixed = 0;
    for (k = 0; k < 6u; ++k) {
        const uint8_t *op = patch + k * FM6_FP_OP;
        int32_t ol = fm6_env_scaleout(op[FM6_FP_OL]) +
                     fm6_scale_level(note, op);
        ol = (ol > 127 ? 127 : ol) << 5;
        ol += fm6_scale_vel(velocity, op[FM6_FP_KVS]);
        fm6_env_init(&n->env[k], op, op + FM6_FP_L1,
                     ol < 0 ? 0 : ol, fm6_scale_rate(note, op[FM6_FP_RS]));
        n->base[k] = fm6_osc_base(op, note, 0, tables->detune, tables->fine);
        n->fixed |= (uint8_t)((op[FM6_FP_MODE] & 1u) << k);
    }
    fm6_penv_init(&n->penv, patch + FM6_FP_PR1, patch + FM6_FP_PL1,
                  tables->penv_unit);
    n->live = 1;
    n->down = 1;
}

static inline void fm6_voice_key(fm6_voice_t *n, const uint8_t *patch,
                                 int down, uint32_t penv_unit)
{
    uint32_t k;
    for (k = 0; k < 6u; ++k) {
        const uint8_t *op = patch + k * FM6_FP_OP;
        fm6_env_key(&n->env[k], op, op + FM6_FP_L1, down);
    }
    fm6_penv_key(&n->penv, patch + FM6_FP_PR1, patch + FM6_FP_PL1,
                 down, penv_unit);
    n->down = (uint8_t)down;
}

/* Advance the voice's envelopes once and prepare its six operator targets.
 * The caller invokes this once at the start of that voice's 32-sample frame. */
static inline void fm6_voice_prepare(fm6_voice_t *n, const uint8_t *patch,
                                     int32_t lfo_value, int32_t lfo_delay,
                                     int32_t logfreq, uint32_t alg,
                                     const int32_t dt[6], int32_t modlvl,
                                      int32_t lfo_pitch, int32_t lfo_timbre,
                                      const fm6_voice_tables_t *tables)
{
    uint32_t pmd = (uint32_t)(((patch[FM6_FP_LPMD] % 100u) * 165u) >> 6) *
                   (uint32_t)lfo_delay;
    int32_t senslfo = fm6_voice_pms[patch[FM6_FP_LPMS] & 7u] *
                      (lfo_value - (1 << 23));
    int32_t pmod = (int32_t)(((int64_t)pmd * senslfo) >> 39);
    int32_t pitch_mod;
    uint32_t amd = (uint32_t)(((patch[FM6_FP_LAMD] % 100u) * 165u) >> 6);
    uint32_t amod, carriers = fm6_voice_carriers(alg), k;

    pmod = pmod < 0 ? -pmod : pmod;
    pitch_mod = fm6_penv_get(&n->penv, patch + FM6_FP_PR1,
                             patch + FM6_FP_PL1, tables->penv_unit) +
                (senslfo < 0 ? -pmod : pmod) + lfo_pitch;
    amod = (uint32_t)(((int64_t)amd * lfo_delay) >> 8);
    amod = (uint32_t)(((int64_t)amod * ((1 << 24) - lfo_value)) >> 24);

    for (k = 0; k < 6u; ++k) {
        const uint8_t *op = patch + k * FM6_FP_OP;
        int32_t level = fm6_env_get(&n->env[k], op, op + FM6_FP_L1);
        uint32_t ams = fm6_voice_amsens[op[FM6_FP_AMS] & 3u];
        int32_t pitch = ((n->fixed >> k) & 1u) ? n->base[k]
                     : logfreq + n->base[k] + pitch_mod + dt[k];
        n->op[k].freq = fm6_freq(pitch, tables->exp2,
                                 tables->freq_rate_scale);
        if (ams) {
            uint32_t sensamp = (uint32_t)(((uint64_t)amod * ams) >> 24);
            int32_t lg = tables->ams_c0 +
                         (int32_t)(((uint64_t)sensamp * (uint32_t)tables->ams_k) >> 10);
            uint32_t pt = fm6_mant(lg, tables->exp2) >> (30 - (lg >> 24));
            level -= (int32_t)(((uint64_t)(uint32_t)level *
                                ((uint64_t)pt << 4)) >> 28);
        }
        if (!((carriers >> k) & 1u))
            level += modlvl + lfo_timbre;
        n->op[k].level_in = level < 0 ? 0 :
                            level > (17 << 24) ? 17 << 24 : level;
    }
}


static inline int32_t fm6_voice_fb_shift(int32_t feedback)
{
    return feedback ? 8 - feedback : 16;
}

/* A voice is retired only after every algorithm carrier is permanently silent. */
static inline int fm6_voice_done(const fm6_voice_t *n, const uint8_t *patch,
                                 uint32_t alg)
{
    uint32_t carriers = fm6_voice_carriers(alg), k;
    for (k = 0; k < 6u; ++k) {
        const fm6_env_t *e = &n->env[k];
        if (!((carriers >> k) & 1u))
            continue;
        if (n->op[k].gain_out >= FM6_SPAN_THRESH)
            return 0;
        if (e->ix < 3u)
            return 0;
        if (e->ix == 3u && !e->down && e->rising)
            return 0;
        if (e->ix == 3u && e->down) {
            int32_t a = (fm6_env_scaleout(
                patch[k * FM6_FP_OP + FM6_FP_L1 + 3]) >> 1 << 6) +
                e->outlevel - 4256;
            if ((a < 16 ? 16 : a) << 16 > e->level)
                return 0;
        }
    }
    return 1;
}

#endif
