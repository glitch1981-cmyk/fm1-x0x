/* SPDX-License-Identifier: GPL-3.0-only
 * FM6 fixed-point pitch and operator scaling helpers, adapted from the
 * Apache-2.0 msfa/Dexed C port in hugelton/Felucca/firmware/src/fm6_core.c.
 */
#ifndef X0X_FM6_PITCH_H
#define X0X_FM6_PITCH_H

#include <stdint.h>

/* The single-voice DX7 patch layout used by Felucca (155 bytes). */
enum {
    FM6_FP_R1 = 0, FM6_FP_L1 = 4, FM6_FP_BP = 8, FM6_FP_LD, FM6_FP_RD,
    FM6_FP_LC, FM6_FP_RC, FM6_FP_RS, FM6_FP_AMS, FM6_FP_KVS, FM6_FP_OL,
    FM6_FP_MODE, FM6_FP_FC, FM6_FP_FF, FM6_FP_DET, FM6_FP_OP = 21,
    FM6_FP_PR1 = 126, FM6_FP_PL1 = 130, FM6_FP_ALG = 134, FM6_FP_FB,
    FM6_FP_OKS,
    /* Reserved Felucca LFO bytes: retained only to preserve the 155-byte patch ABI. */
    FM6_FP_LFS, FM6_FP_LFD, FM6_FP_LPMD, FM6_FP_LAMD,
    FM6_FP_LKS, FM6_FP_LFW, FM6_FP_LPMS, FM6_FP_TRNSP, FM6_FP_NAME,
    FM6_FP_SIZE = 155
};

#define FM6_LOGF0 50857777
#define FM6_FREQ_RATE_SCALE 24

static const int32_t fm6_coarse[32] = {
    -16777216, 0, 16777216, 26591258, 33554432, 38955489, 43368474, 47099600, 50331648, 53182516, 55732705,
    58039632, 60145690, 62083076, 63876816, 65546747, 67108864, 68576247, 69959732, 71268397, 72509921,
    73690858, 74816848, 75892776, 76922906, 77910978, 78860292, 79773775, 80654032, 81503396, 82323963, 83117622
};

static const uint8_t fm6_veldata[64] = {
    0, 70, 86, 97, 106, 114, 121, 126, 132, 138, 142, 148, 152, 156, 160, 163, 166, 170, 173, 174, 178, 181, 184,
    186, 189, 190, 194, 196, 198, 200, 202, 205, 206, 209, 211, 214, 216, 218, 220, 222, 224, 225, 227, 229, 230,
    232, 233, 235, 237, 238, 240, 241, 242, 243, 244, 246, 246, 248, 249, 250, 251, 252, 253, 254
};

static const uint8_t fm6_expscale[33] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 11, 14, 16, 19, 23, 27, 33, 39, 47, 56, 66,
    80, 94, 110, 126, 142, 158, 174, 190, 206, 222, 238, 250
};

static inline int32_t fm6_scale_vel(int32_t vel, int32_t sens)
{
    int32_t v = fm6_veldata[(vel < 0 ? 0 : vel > 127 ? 127 : vel) >> 1] - 239;
    return ((sens * v + 7) >> 3) * 16;
}

static inline int32_t fm6_scale_rate(int32_t note, int32_t sens)
{
    int32_t x = note / 3 - 7;
    x = x < 0 ? 0 : x > 31 ? 31 : x;
    return (sens * x) >> 3;
}

static inline int32_t fm6_scale_curve(int32_t group, int32_t depth, int32_t curve)
{
    int32_t s;
    if (curve == 0 || curve == 3)
        s = (group * depth * 329) >> 12;
    else
        s = (fm6_expscale[group > 32 ? 32 : group] * depth * 329) >> 15;
    return curve < 2 ? -s : s;
}

static inline int32_t fm6_scale_level(int32_t note, const uint8_t *op)
{
    int32_t off = note - op[FM6_FP_BP] - 17;
    return off >= 0 ? fm6_scale_curve((off + 1) / 3, op[FM6_FP_RD], op[FM6_FP_RC])
                    : fm6_scale_curve(-(off - 1) / 3, op[FM6_FP_LD], op[FM6_FP_LC]);
}

static inline uint32_t fm6_mant(int32_t x, const uint32_t exp2_table[1025])
{
    uint32_t f = (uint32_t)x & 0xffffffu;
    uint32_t k = f >> 14;
    uint32_t a = exp2_table[k];
    return (1u << 30) + a +
           (uint32_t)(((uint64_t)(exp2_table[k + 1u] - a) * (f & 0x3fffu)) >> 14);
}

static inline int32_t fm6_exp2(int32_t x, const uint32_t exp2_table[1025])
{
    int32_t i = x >> 24;
    uint32_t m = fm6_mant(x, exp2_table);
    return i < -24 ? 0 : (int32_t)(m >> (i > 5 ? 1 : 6 - i));
}

static inline int32_t fm6_freq(int32_t x, const uint32_t exp2_table[1025],
                        uint32_t freq_rate_scale)
{
    int32_t i = x >> 24;
    uint32_t q = (uint32_t)(((uint64_t)fm6_mant(x, exp2_table) * freq_rate_scale) >> 25);
    if (i < 0)
        return 0;
    return (int32_t)(q >> (21 - (i > 21 ? 21 : i)));
}

static inline int32_t fm6_note_logfreq(int32_t pitch16, int32_t fine)
{
    return FM6_LOGF0 + (int32_t)(((int64_t)pitch16 * ((1 << 24) / 12)) >> 4) + fine * 5909;
}

/* extra is the per-operator detune/macro offset in Q24 log2 units. */
static inline int32_t fm6_osc_base(const uint8_t *op, int32_t note, int32_t extra,
                            const uint16_t detune[128], const int32_t fine[100])
{
    int32_t det = op[FM6_FP_DET];
    if (!op[FM6_FP_MODE]) {
        int32_t lf = (int32_t)detune[note] * (det - 7) +
                     fm6_coarse[op[FM6_FP_FC] & 31u] + extra;
        return op[FM6_FP_FF] ? lf + fine[op[FM6_FP_FF] % 100u] : lf;
    }
    return ((4458616 * ((op[FM6_FP_FC] & 3) * 100 + op[FM6_FP_FF] % 100u)) >> 3) +
           (det > 7 ? 13457 * (det - 7) : 0);
}

#endif
