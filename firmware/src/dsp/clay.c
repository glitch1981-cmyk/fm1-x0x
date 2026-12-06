/* SPDX-License-Identifier: GPL-3.0-only */
/* CLAY modulation core, adapted to X0X's block-based DSP.
 * Four independent gesture/modulator lanes. No allocator, libm, or sequencer dependency.
 * Based on DRONE CLAY concepts in JIANT (GPL-3.0-only); X0X-native implementation,
 * not a verbatim port of JIANT's FORM/voice engine. */
#include "clay.h"
#include "fastmath.h"
#include "clay_form.h"

#define CLAY_FS 44100.0f

static const char *const CLAY_ON_NAMES[] = {"OFF", "ON", 0};
static const char *const CLAY_RUN_NAMES[] = {"SONG", "FREE", 0};
static const char *const CLAY_MOD_RATE_NAMES[] = {
    "HOLD","1 BAR","1/2","1/4","1/8","1/16","1/32","1/64","2 BAR","4 BAR",
    "1/32D","1/16D","1/8D","1/4D","1/2D","1/32T","1/16T","1/8T","1/4T","1/2T",
    "1/5","1/10","1/20","1/7","1/14","1/28",0
};
static const char *const CLAY_SHAPE_NAMES[] = {
    "KICK","SNARE","HAT","OPEN HAT","CLAP","RIM","TOM","ZAP","BITHAT","NOISE DN","SWELL","CRASH",
    "SINE","S&H","DRIFT","SPRING","STAIRS","BOUNCE","EXP UP","LOG DN","CHAOS","SWEEP","RND GATE","TRIPLET",
    "RAMP UP","RAMP DN","TRI","GATE","ENV UP","ENV DN","RISER","STUTTER","STUT UP","DOWN","UP","REST",
    "ARP UP","ARP DN","ARP UPDN","ARP RND","CHORD m","CHORD M","SUS4","m7","CLUSTER","+OCT","+5TH","GLIDE DN",
    "FM x1/2","FM x1","FM x1.5","FM x2","FM x3","FM x5","FM x7",0
};
static const char *const CLAY_EU_NAMES[] = {
    "--","FUSE","1/1","1/4","2/4","3/4","1/8","2/8","3/8","5/8","7/8","3/16","5/16",
    "7/16","9/16","5/12","7/12","2/5","3/5","3/7","4/7","2/9","4/9","5/9","4/11","5/13",0
};
static const char *const CLAY_DEST_NAMES[] = {"LEVEL", "ROOT", "CHOIR", "DETUNE", "PARTS", "TILT", "BREATH", "COLOR", "MOTION", "TIDE", "CUTOFF", "RESO", "ATTACK", "RELEASE", "GRAIN", "DRIFT", 0};
static const x0x_param_t CLAY_GLOBAL_P[CLAY_GLOBAL_N] = {
    {"ON", 1, 0, CLAY_ON_NAMES}, {"OCT", 3, 1, 0}, {"RATE", CLAY_RATE_N - 1, 0, CLAY_MOD_RATE_NAMES},
    {"RUN", 1, 0, CLAY_RUN_NAMES}, {"PITCH", 60, 24, 0}, {"SEED", 127, 37, 0},
    {"KEYS", 1, 0, CLAY_ON_NAMES}
};
static const x0x_param_t CLAY_MOD_P[CLAY_MODS][CLAY_FIELDS] = {
    {
        {"DEST", 15, 10, CLAY_DEST_NAMES}, {"SHAPE", CLAY_SH_N - 1, CLAY_SH_SINE, CLAY_SHAPE_NAMES},
        {"EUCLID", CLAY_FORM_EU_N - 1, 4, CLAY_EU_NAMES}, {"AMOUNT", 127, 0, 0}, {"DECAY", 127, 80, 0},
        {"RATE", CLAY_MOD_RATE_N - 1, CLAY_RATE_EIGHTH, CLAY_MOD_RATE_NAMES}
    },
    {
        {"DEST", 15, 2, CLAY_DEST_NAMES}, {"SHAPE", CLAY_SH_N - 1, CLAY_SH_RAMP, CLAY_SHAPE_NAMES},
        {"EUCLID", CLAY_FORM_EU_N - 1, 3, CLAY_EU_NAMES}, {"AMOUNT", 127, 0, 0}, {"DECAY", 127, 80, 0},
        {"RATE", CLAY_MOD_RATE_N - 1, CLAY_RATE_QUARTER, CLAY_MOD_RATE_NAMES}
    },
    {
        {"DEST", 15, 7, CLAY_DEST_NAMES}, {"SHAPE", CLAY_SH_N - 1, CLAY_SH_TRIANGLE, CLAY_SHAPE_NAMES},
        {"EUCLID", CLAY_FORM_EU_N - 1, 5, CLAY_EU_NAMES}, {"AMOUNT", 127, 0, 0}, {"DECAY", 127, 80, 0},
        {"RATE", CLAY_MOD_RATE_N - 1, CLAY_RATE_BAR, CLAY_MOD_RATE_NAMES}
    },
    {
        {"DEST", 15, 8, CLAY_DEST_NAMES}, {"SHAPE", CLAY_SH_N - 1, CLAY_SH_PULSE, CLAY_SHAPE_NAMES},
        {"EUCLID", CLAY_FORM_EU_N - 1, 2, CLAY_EU_NAMES}, {"AMOUNT", 127, 0, 0}, {"DECAY", 127, 80, 0},
        {"RATE", CLAY_MOD_RATE_N - 1, CLAY_RATE_HALF, CLAY_MOD_RATE_NAMES}
    }
};

const x0x_param_t *clay_param(int voice, int index)
{
    if (voice == 0)
        return index >= 0 && index < CLAY_GLOBAL_N ? &CLAY_GLOBAL_P[index] : 0;
    if (voice >= 1 && voice <= CLAY_MODS)
        return index >= 0 && index < CLAY_FIELDS ? &CLAY_MOD_P[voice - 1][index] : 0;
    return 0;
}

void clay_set_param(clay_config_t *c, int voice, int index, int value)
{
    const x0x_param_t *p = clay_param(voice, index);
    if (!c || !p) return;
    if (value < 0) value = 0;
    if (value > p->max) value = p->max;
    if (voice == 0) c->global[index] = (int16_t)value;
    else c->mod[voice - 1][index] = (int16_t)value;
}


void clay_defaults(clay_config_t *c)
{
    int m;
    if (!c) return;
    c->global[CLAY_ON] = 0;
    c->global[CLAY_OCT] = 1;
    c->global[CLAY_RATE] = CLAY_RATE_HOLD;
    c->global[CLAY_RUN] = 0;
    c->global[CLAY_PITCH] = 24;
    c->global[CLAY_SEED] = 37;
    c->global[CLAY_KEYS] = 1; /* JIANT default: keyboard gestures enabled */
    for (m = 0; m < CLAY_MODS; ++m) {
        c->mod[m][CLAY_DEST] = m == 0 ? 10 : m == 1 ? 2 : m == 2 ? 7 : 8;
        c->mod[m][CLAY_SHAPE] = (int16_t)(12 + (m == 0 ? 0 : m == 1 ? 12 : m == 2 ? 14 : 15));
        c->mod[m][CLAY_EUCLID] = m == 0 ? 4 : m == 1 ? 3 : m == 2 ? 5 : 2;
        c->mod[m][CLAY_AMOUNT] = 0;
        c->mod[m][CLAY_DECAY] = 80;
        c->mod[m][CLAY_MOD_RATE] = m == 0 ? CLAY_RATE_EIGHTH :
                                   m == 1 ? CLAY_RATE_QUARTER :
                                   m == 2 ? CLAY_RATE_BAR : CLAY_RATE_HALF;
    }
}

void clay_init(clay_state_t *s, uint32_t seed)
{
    int m;
    if (!s) return;
    for (m = 0; m < CLAY_MODS; ++m) {
        s->phase[m] = 0.0f;
        s->env[m] = 0.0f;
        s->value[m] = 0.0f;
        s->step[m] = 0;
        s->last_hit[m] = 0;
        s->key_line[m] = 0;
        s->key_line_active[m] = 0;
    }
    s->beat_phase = 0.0f;
    s->drone_step = 0;
    s->drone_step_valid = 0;
    s->drone_hit = 0;
    s->rng = seed ? seed : 0x6D2B79F5u;
    s->beat_q16 = 0;
    clay_gesture_reset(&s->gesture);
    s->gesture_out = (clay_gesture_out_t){.modulation = {0}};
}

int clay_should_run(const clay_config_t *c, int transport_playing)
{
    return c && c->global[CLAY_ON] &&
           (c->global[CLAY_RUN] != 0 || transport_playing);
}

void clay_key_strike(const clay_config_t *c, clay_state_t *s,
                     int mod, int key, int velocity, int record)
{
    uint32_t shape;
    if (!c || !s || mod < 0 || mod >= CLAY_MODS ||
        !c->global[CLAY_ON] || !c->global[CLAY_KEYS])
        return;
    if (velocity < 1) velocity = 1;
    if (velocity > 127) velocity = 127;
    shape = clay_form_shape_from_ui((uint32_t)c->mod[mod][CLAY_SHAPE]);
    if (record && s->last_hit[mod]) {
        s->key_line_active[mod] = 1;
        s->key_line[mod] |= 1u << (s->step[mod] & 31u);
    }
    clay_gesture_spawn(&s->gesture, shape, (uint32_t)mod, (uint32_t)velocity,
                       (uint32_t)c->mod[mod][CLAY_DECAY], (uint32_t)(key < 0 ? 0 : key));
}

void clay_reset(clay_state_t *s)
{
    int m;
    if (!s) return;
    s->beat_phase = 0.0f;
    s->drone_step = 0;
    s->drone_step_valid = 0;
    s->drone_hit = 0;
    s->beat_q16 = 0;
    clay_gesture_reset(&s->gesture);
    s->gesture_out = (clay_gesture_out_t){.modulation = {0}};
    for (m = 0; m < CLAY_MODS; ++m) {
        s->phase[m] = 0.0f;
        s->env[m] = 0.0f;
        s->value[m] = 0.0f;
        s->step[m] = 0;
        s->last_hit[m] = 0;
    }
}

static int clay_drone_rate_from_x0x(int rate)
{
    /* Keep the original XOX choices in place; append JIANT's longer, dotted,
     * triplet and polymetric grids. -1 is HOLD (no repeated strike). */
    static const int8_t map[CLAY_RATE_N] = {
        -1, 6, 5, 4, 3, 2, 1, 0, 7, 8, 9, 10, 11, 12,
        13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24
    };
    if (rate < 0 || rate >= CLAY_RATE_N) rate = CLAY_RATE_HOLD;
    return map[rate];
}

static uint32_t clay_form_rate_from_x0x(int rate)
{
    /* Preserve XOX's original first eight choices; append JIANT's dotted,
     * triplet and polymetric resolutions without changing existing projects. */
    static const uint8_t map[CLAY_MOD_RATE_N] = {
        6,6,5,4,3,2,1,0,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24
    };
    if (rate < 0 || rate >= CLAY_MOD_RATE_N) rate = 0;
    return map[rate];
}

void clay_process(const clay_config_t *c, clay_state_t *s, float bpm,
                  uint32_t frames, float out[CLAY_MODS])
{
    uint8_t amount[CLAY_MODS], decay[CLAY_MODS], form_rate[CLAY_MODS];
    uint32_t m, delta_q16;
    float dt;
    if (!out) return;
    for (m = 0; m < CLAY_MODS; ++m) out[m] = 0.0f;
    if (!c || !s) return;
    if (!c->global[CLAY_ON]) {
        clay_gesture_reset(&s->gesture);
        s->beat_q16 = 0;
        s->gesture_out = (clay_gesture_out_t){.modulation = {0}};
        return;
    }

    /* FREE ignores transport position, not tempo: JIANT's free clock still follows BPM. */
    if (bpm < 1.0f) bpm = 120.0f;
    dt = (float)frames / CLAY_FS;
    delta_q16 = (uint32_t)(dt * bpm * (65536.0f / 60.0f));
    s->beat_q16 += delta_q16;
    s->drone_hit = 0;
    {
        int ri = clay_drone_rate_from_x0x(c->global[CLAY_RATE]);
        if (ri >= 0) {
            uint32_t step = clay_form_step(s->beat_q16, (uint32_t)ri);
            if (s->drone_step_valid && step != s->drone_step)
                s->drone_hit = 1;
            s->drone_step = step;
            s->drone_step_valid = 1;
        } else {
            s->drone_step_valid = 0;
        }
    }

    for (m = 0; m < CLAY_MODS; ++m) {
        int rate = c->mod[m][CLAY_MOD_RATE];
        uint32_t ri = clay_form_rate_from_x0x(rate);
        uint32_t step = clay_form_step(s->beat_q16, ri);
        uint32_t eu = (uint32_t)c->mod[m][CLAY_EUCLID];
        uint32_t shape = clay_form_shape_from_ui((uint32_t)c->mod[m][CLAY_SHAPE]);
        amount[m] = (uint8_t)c->mod[m][CLAY_AMOUNT];
        decay[m] = (uint8_t)c->mod[m][CLAY_DECAY];
        form_rate[m] = (uint8_t)ri;

        if (!s->last_hit[m] || (rate != CLAY_RATE_HOLD && step != s->step[m])) {
            s->step[m] = step;
            s->last_hit[m] = 1;
            if (amount[m] && (s->key_line_active[m] ?
                    ((s->key_line[m] >> (step & 31u)) & 1u) :
                    (uint32_t)clay_form_euclid(eu, step,
                        (uint32_t)c->global[CLAY_SEED] * 977u + 1u, m)))
                clay_gesture_spawn(&s->gesture, shape, m,
                    (step & 3u) ? 90u : 127u, decay[m], 0u);
        }
    }

    clay_gesture_advance(&s->gesture, delta_q16, amount, decay, form_rate, &s->gesture_out);
    for (m = 0; m < CLAY_MODS; ++m)
        out[m] = (float)s->gesture_out.modulation[m] * (1.0f / 1024.0f);
}
