/* SPDX-License-Identifier: GPL-3.0-only
 * FM6 amplitude and pitch envelopes, adapted from the Apache-2.0 msfa/Dexed
 * C port in hugelton/Felucca/firmware/src/fm6_core.c.
 *
 * Keep the integer state transitions and 32-sample control cadence intact.
 * This header deliberately contains no patch layout or audio-thread policy.
 */
#ifndef X0X_FM6_ENVELOPE_H
#define X0X_FM6_ENVELOPE_H

#include <stdint.h>

#define FM6_ENV_FRAME 32u
#define FM6_ENV_FRAME_SHIFT 5u

typedef struct {
    int32_t level, target, inc, statc;
    int16_t outlevel;
    uint8_t rscale, ix, rising, down;
} fm6_env_t;

static const uint8_t fm6_env_levellut[20] = {
    0, 5, 9, 13, 17, 20, 23, 25, 27, 29,
    31, 33, 35, 37, 39, 41, 42, 43, 45, 46
};

static const int32_t fm6_env_statics[77] = {
    1764000, 1764000, 1411200, 1411200, 1190700, 1014300, 992250, 882000, 705600, 705600, 584325, 507150, 502740,
    441000, 418950, 352800, 308700, 286650, 253575, 220500, 220500, 176400, 145530, 145530, 125685, 110250, 110250,
    88200, 88200, 74970, 61740, 61740, 55125, 48510, 44100, 37485, 31311, 30870, 27562, 27562, 22050, 18522, 17640,
    15435, 14112, 13230, 11025, 9261, 9261, 7717, 6615, 6615, 5512, 5512, 4410, 3969, 3969, 3439, 2866, 2690, 2249,
    1984, 1896, 1808, 1411, 1367, 1234, 1146, 926, 837, 837, 705, 573, 573, 529, 441, 441
};

static inline int32_t fm6_env_scaleout(int32_t level)
{
    return level >= 20 ? 28 + level : fm6_env_levellut[level < 0 ? 0 : level];
}

/* rates[4], levels[4] are the four DX7 operator envelope parameters. */
static inline void fm6_env_advance(fm6_env_t *e, const uint8_t *rates,
                                   const uint8_t *levels, uint32_t ix)
{
    int32_t lv, actual, qrate;
    e->ix = (uint8_t)ix;
    if (ix >= 4u)
        return;
    lv = levels[ix];
    actual = fm6_env_scaleout(lv) >> 1;
    actual = (actual << 6) + e->outlevel - 4256;
    actual = actual < 16 ? 16 : actual;
    e->target = actual << 16;
    e->rising = e->target > e->level;
    qrate = ((rates[ix] * 41) >> 6) + e->rscale;
    qrate = qrate > 63 ? 63 : qrate;
    if (e->target == e->level || (ix == 0u && lv == 0)) {
        int32_t sr = rates[ix] + e->rscale;
        sr = sr > 99 ? 99 : sr;
        e->statc = sr < 77 ? fm6_env_statics[sr] : 20 * (99 - sr);
        if (sr < 77 && ix == 0u && lv == 0)
            e->statc /= 20;
    } else {
        e->statc = 0;
    }
    e->inc = (4 + (qrate & 3)) << (2 + FM6_ENV_FRAME_SHIFT + (qrate >> 2));
}

static inline void fm6_env_init(fm6_env_t *e, const uint8_t *rates,
                                const uint8_t *levels, int32_t outlevel,
                                int32_t rate_scaling)
{
    e->outlevel = (int16_t)outlevel;
    e->rscale = (uint8_t)rate_scaling;
    e->level = 0;
    e->down = 1;
    fm6_env_advance(e, rates, levels, 0);
}

static inline int32_t fm6_env_get(fm6_env_t *e, const uint8_t *rates,
                                  const uint8_t *levels)
{
    if (e->statc) {
        e->statc -= FM6_ENV_FRAME;
        if (e->statc <= 0) {
            e->statc = 0;
            fm6_env_advance(e, rates, levels, e->ix + 1u);
        }
    }
    if (e->ix < 3u || (e->ix < 4u && !e->down)) {
        if (e->statc) {
            /* Hold for the exact static-stage sample count. */
        } else if (e->rising) {
            if (e->level < (1716 << 16))
                e->level = 1716 << 16;
            e->level += (((17 << 24) - e->level) >> 24) * e->inc;
            if (e->level >= e->target) {
                e->level = e->target;
                fm6_env_advance(e, rates, levels, e->ix + 1u);
            }
        } else {
            e->level -= e->inc;
            if (e->level <= e->target) {
                e->level = e->target;
                fm6_env_advance(e, rates, levels, e->ix + 1u);
            }
        }
    }
    return e->level;
}

static inline void fm6_env_key(fm6_env_t *e, const uint8_t *rates,
                               const uint8_t *levels, int down)
{
    if (e->down != (uint8_t)down) {
        e->down = (uint8_t)down;
        fm6_env_advance(e, rates, levels, down ? 0u : 3u);
    }
}

typedef struct {
    int32_t level, target, inc;
    uint8_t ix, rising, down, rsv;
} fm6_penv_t;

static const uint8_t fm6_penv_rate[100] = {
    1, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13, 14, 14, 15, 16, 16, 17, 18, 18,
    19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 30, 31, 33, 34, 36, 37, 38, 39, 41, 42, 44, 46, 47, 49, 51, 53, 54, 56,
    58, 60, 62, 64, 66, 68, 70, 72, 74, 76, 79, 82, 85, 88, 91, 94, 98, 102, 106, 110, 115, 120, 125, 130, 135, 141,
    147, 153, 159, 165, 171, 178, 185, 193, 202, 211, 232, 243, 254, 255
};

static const int8_t fm6_penv_tab[100] = {
    -128, -116, -104, -95, -85, -76, -68, -61, -56, -52, -49, -46, -43, -41, -39, -37, -35, -33, -32, -31, -30, -29,
    -28, -27, -26, -25, -24, -23, -22, -21, -20, -19, -18, -17, -16, -15, -14, -13, -12, -11, -10, -9, -8, -7, -6,
    -5, -4, -3, -2, -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25,
    26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 38, 40, 43, 46, 49, 53, 58, 65, 73, 82, 92, 103, 115, 127
};

static inline void fm6_penv_advance(fm6_penv_t *e, const uint8_t *rates,
                                    const uint8_t *levels, uint32_t ix,
                                    uint32_t unit)
{
    e->ix = (uint8_t)ix;
    if (ix < 4u) {
        e->target = fm6_penv_tab[levels[ix] % 100u] * (1 << 19);
        e->rising = e->target > e->level;
        e->inc = fm6_penv_rate[rates[ix] % 100u] * (int32_t)unit;
    }
}

static inline void fm6_penv_init(fm6_penv_t *e, const uint8_t *rates,
                                 const uint8_t *levels, uint32_t unit)
{
    e->level = fm6_penv_tab[levels[3] % 100u] * (1 << 19);
    e->down = 1;
    fm6_penv_advance(e, rates, levels, 0, unit);
}

static inline int32_t fm6_penv_get(fm6_penv_t *e, const uint8_t *rates,
                                   const uint8_t *levels, uint32_t unit)
{
    if (e->ix < 3u || (e->ix < 4u && !e->down)) {
        if (e->rising) {
            e->level += e->inc;
            if (e->level >= e->target) {
                e->level = e->target;
                fm6_penv_advance(e, rates, levels, e->ix + 1u, unit);
            }
        } else {
            e->level -= e->inc;
            if (e->level <= e->target) {
                e->level = e->target;
                fm6_penv_advance(e, rates, levels, e->ix + 1u, unit);
            }
        }
    }
    return e->level;
}

static inline void fm6_penv_key(fm6_penv_t *e, const uint8_t *rates,
                                const uint8_t *levels, int down, uint32_t unit)
{
    if (e->down != (uint8_t)down) {
        e->down = (uint8_t)down;
        fm6_penv_advance(e, rates, levels, down ? 0u : 3u, unit);
    }
}

#endif
