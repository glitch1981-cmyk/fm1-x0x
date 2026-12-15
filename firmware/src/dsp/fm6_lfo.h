/* SPDX-License-Identifier: GPL-3.0-only
 * FM6 part-shared LFO, adapted from the Apache-2.0 msfa/Dexed C port in
 * hugelton/Felucca/firmware/src/fm6_core.c.
 *
 * The caller owns one instance per FM6 part and advances it once per
 * 32-sample control frame, not once per voice.
 */
#ifndef X0X_FM6_LFO_H
#define X0X_FM6_LFO_H

#include <stdint.h>

typedef struct {
    uint32_t phase, delta, dstate, dinc, dinc2;
    uint8_t wave, rnd, sync, rsv;
} fm6_lfo_t;

static inline void fm6_lfo_reset(fm6_lfo_t *l, const uint8_t *patch,
                                 uint32_t lfo_delta[100], uint32_t lfo_unit)
{
    int32_t a = 99 - (patch[0] % 100u); /* caller passes the 155-byte voice; FP_LFD=5 */
    l->delta = lfo_delta[patch[4] % 100u]; /* FP_LFS=4 */
    if (a == 99) {
        l->dinc = l->dinc2 = ~0u;
    } else {
        a = (16 + (a & 15)) << (1 + (a >> 4));
        l->dinc = (uint32_t)(lfo_unit * (uint32_t)a);
        a &= 0xff80;
        a = a < 0x80 ? 0x80 : a;
        l->dinc2 = (uint32_t)(lfo_unit * (uint32_t)a);
    }
    l->wave = patch[10]; /* FP_LFW=10 */
    l->sync = patch[9] != 0; /* FP_LKS=9 */
}

static inline int32_t fm6_lfo_sample(fm6_lfo_t *l, const int16_t *sine)
{
    int32_t x;
    l->phase += l->delta;
    switch (l->wave) {
    case 0:
        x = (int32_t)(l->phase >> 7);
        x ^= -(int32_t)(l->phase >> 31);
        return x & ((1 << 24) - 1);
    case 1:
        return (int32_t)((~l->phase ^ (1u << 31)) >> 8);
    case 2:
        return (int32_t)((l->phase ^ (1u << 31)) >> 8);
    case 3:
        return (int32_t)(((~l->phase) >> 7) & (1u << 24));
    case 4: {
        const int16_t *s = &sine[((l->phase >> 8) >> 14) & 1023u];
        int32_t ph = (int32_t)(l->phase >> 8);
        int32_t y = s[0] + (((s[1] - s[0]) * (ph & 0x3fff)) >> 14);
        return (1 << 23) + y * 256;
    }
    case 5:
        if (l->phase < l->delta)
            l->rnd = (uint8_t)((l->rnd * 179u + 17u) & 0xffu);
        return ((l->rnd ^ 0x80u) + 1u) << 16;
    }
    return 1 << 23;
}

static inline int32_t fm6_lfo_delay(fm6_lfo_t *l)
{
    uint32_t d = l->dstate < (1u << 31) ? l->dinc : l->dinc2;
    uint32_t s = l->dstate + d;
    if (s < l->dstate)
        return 1 << 24;
    l->dstate = s;
    return s < (1u << 31) ? 0 : (int32_t)((s >> 7) & ((1u << 24) - 1u));
}

static inline void fm6_lfo_key(fm6_lfo_t *l)
{
    if (l->sync)
        l->phase = (1u << 31) - 1u;
    l->dstate = 0;
}

#endif
