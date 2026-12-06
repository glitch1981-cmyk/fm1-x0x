/* SPDX-License-Identifier: GPL-3.0-only */
/* CLAY modulation core, adapted to X0X's block-based DSP.
 * Four independent gesture/modulator lanes. No allocator, libm, or sequencer dependency.
 * Based on DRONE CLAY concepts in JIANT (GPL-3.0-only); X0X-native implementation,
 * not a verbatim port of JIANT's FORM/voice engine. */
#include "clay.h"
#include "fastmath.h"

#define CLAY_FS 44100.0f

static const char *const CLAY_ON_NAMES[] = {"OFF", "ON", 0};
static const char *const CLAY_RUN_NAMES[] = {"SONG", "FREE", 0};
static const char *const CLAY_RATE_NAMES[] = {"HOLD", "1 BAR", "1/2", "1/4", "1/8", "1/16", "1/32", "1/64", 0};
static const char *const CLAY_SHAPE_NAMES[] = {"SINE", "RAMP", "TRI", "PULSE", "RANDOM", "HOLD", 0};
static const char *const CLAY_DEST_NAMES[] = {"LEVEL", "ROOT", "CHOIR", "DETUNE", "PARTS", "TILT", "BREATH", "COLOR", "MOTION", "TIDE", "CUTOFF", "RESO", "ATTACK", "RELEASE", "GRAIN", "DRIFT", 0};
static const x0x_param_t CLAY_GLOBAL_P[CLAY_GLOBAL_N] = {
    {"ON", 1, 0, CLAY_ON_NAMES}, {"OCT", 3, 1, 0}, {"RATE", CLAY_RATE_N - 1, 0, CLAY_RATE_NAMES},
    {"RUN", 1, 0, CLAY_RUN_NAMES}, {"PITCH", 60, 24, 0}, {"SEED", 127, 37, 0}
};
static const x0x_param_t CLAY_MOD_P[CLAY_MODS][CLAY_FIELDS] = {
    {
        {"DEST", 15, 10, CLAY_DEST_NAMES}, {"SHAPE", CLAY_SH_N - 1, CLAY_SH_SINE, CLAY_SHAPE_NAMES},
        {"EUCLID", 16, 4, 0}, {"AMOUNT", 127, 0, 0}, {"DECAY", 127, 80, 0},
        {"RATE", CLAY_RATE_N - 1, CLAY_RATE_EIGHTH, CLAY_RATE_NAMES}
    },
    {
        {"DEST", 15, 2, CLAY_DEST_NAMES}, {"SHAPE", CLAY_SH_N - 1, CLAY_SH_RAMP, CLAY_SHAPE_NAMES},
        {"EUCLID", 16, 3, 0}, {"AMOUNT", 127, 0, 0}, {"DECAY", 127, 80, 0},
        {"RATE", CLAY_RATE_N - 1, CLAY_RATE_QUARTER, CLAY_RATE_NAMES}
    },
    {
        {"DEST", 15, 7, CLAY_DEST_NAMES}, {"SHAPE", CLAY_SH_N - 1, CLAY_SH_TRIANGLE, CLAY_SHAPE_NAMES},
        {"EUCLID", 16, 5, 0}, {"AMOUNT", 127, 0, 0}, {"DECAY", 127, 80, 0},
        {"RATE", CLAY_RATE_N - 1, CLAY_RATE_BAR, CLAY_RATE_NAMES}
    },
    {
        {"DEST", 15, 8, CLAY_DEST_NAMES}, {"SHAPE", CLAY_SH_N - 1, CLAY_SH_PULSE, CLAY_SHAPE_NAMES},
        {"EUCLID", 16, 2, 0}, {"AMOUNT", 127, 0, 0}, {"DECAY", 127, 80, 0},
        {"RATE", CLAY_RATE_N - 1, CLAY_RATE_HALF, CLAY_RATE_NAMES}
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


static uint32_t clay_rand(clay_state_t *s)
{
    uint32_t x = s->rng ? s->rng : 0x6D2B79F5u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    s->rng = x ? x : 0x6D2B79F5u;
    return s->rng;
}

static float rand_bipolar(clay_state_t *s)
{
    return (float)(int32_t)clay_rand(s) * (1.0f / 2147483648.0f);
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
    for (m = 0; m < CLAY_MODS; ++m) {
        c->mod[m][CLAY_DEST] = m == 0 ? 10 : m == 1 ? 2 : m == 2 ? 7 : 8;
        c->mod[m][CLAY_SHAPE] = m;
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
    }
    s->beat_phase = 0.0f;
    s->drone_hit = 0;
    s->rng = seed ? seed : 0x6D2B79F5u;
}

void clay_reset(clay_state_t *s)
{
    int m;
    if (!s) return;
    s->beat_phase = 0.0f;
    s->drone_hit = 0;
    for (m = 0; m < CLAY_MODS; ++m) {
        s->phase[m] = 0.0f;
        s->env[m] = 0.0f;
        s->value[m] = 0.0f;
        s->step[m] = 0;
        s->last_hit[m] = 0;
    }
}

static float rate_hz(int rate, float bpm)
{
    static const float beats[CLAY_RATE_N] = {0.0f, 4.0f, 2.0f, 1.0f, 0.5f, 0.25f, 0.125f, 0.0625f};
    if (rate <= CLAY_RATE_HOLD || rate >= CLAY_RATE_N || bpm < 1.0f)
        return 0.0f;
    return bpm / (60.0f * beats[rate]);
}

static int euclid_hit(uint32_t step, int pulses, uint32_t seed)
{
    uint32_t pos;
    if (pulses <= 0) return 0;
    if (pulses >= 16) return 1;
    pos = (step + (seed & 15u)) & 15u;
    return ((pos * (uint32_t)pulses) & 15u) < (uint32_t)pulses;
}

static float shape_value(int shape, int lane, float phase, clay_state_t *s)
{
    switch (shape) {
    case CLAY_SH_RAMP: return phase * 2.0f - 1.0f;
    case CLAY_SH_TRIANGLE: return phase < 0.5f ? phase * 4.0f - 1.0f : 3.0f - phase * 4.0f;
    case CLAY_SH_PULSE: return phase < 0.5f ? 1.0f : -1.0f;
    case CLAY_SH_RANDOM: return s->value[lane];
    case CLAY_SH_HOLD: return s->value[lane];
    default: return fm_sin_turns(phase);
    }
}

void clay_process(const clay_config_t *c, clay_state_t *s, float bpm,
                  uint32_t frames, float out[CLAY_MODS])
{
    int m;
    float dt;
    if (!out) return;
    for (m = 0; m < CLAY_MODS; ++m) out[m] = 0.0f;
    if (!c || !s || !c->global[CLAY_ON]) return;

    /* FREE uses an internal 120 BPM reference; SONG follows the host's tempo. */
    if (c->global[CLAY_RUN] != 0) bpm = 120.0f;
    dt = (float)frames / CLAY_FS;
    s->drone_hit = 0;
    if (c->global[CLAY_RATE] > CLAY_RATE_HOLD) {
        float ghz = rate_hz(c->global[CLAY_RATE], bpm);
        s->beat_phase += dt * ghz;
        if (s->beat_phase >= 1.0f) {
            s->beat_phase -= (float)(uint32_t)s->beat_phase;
            s->drone_hit = 1;
        }
    } else {
        s->beat_phase = 0.0f;
    }

    for (m = 0; m < CLAY_MODS; ++m) {
        int rate = c->mod[m][CLAY_MOD_RATE];
        int eu = c->mod[m][CLAY_EUCLID];
        int shape = c->mod[m][CLAY_SHAPE];
        float hz = rate_hz(rate, bpm);
        float amount = (float)c->mod[m][CLAY_AMOUNT] * (1.0f / 127.0f);
        float decay = 0.02f + (float)c->mod[m][CLAY_DECAY] * (1.0f / 127.0f) * 8.0f;
        float old_phase = s->phase[m];

        if (hz > 0.0f) {
            s->phase[m] += dt * hz;
            if (s->phase[m] >= 1.0f) {
                uint32_t crossed = (uint32_t)s->phase[m];
                s->phase[m] -= (float)crossed;
                s->step[m] += crossed;
                if (euclid_hit(s->step[m], eu, (uint32_t)c->global[CLAY_SEED] + (uint32_t)m * 5u))
                    s->env[m] = 1.0f;
            }
        } else {
            /* Per-lane HOLD: retain the current gesture indefinitely, with no retrigger. */
            s->env[m] = 1.0f;
        }

        if (rate != CLAY_RATE_HOLD && s->env[m] > 0.0f) {
            float fall = dt / decay;
            s->env[m] = s->env[m] > fall ? s->env[m] - fall : 0.0f;
        }
        if (shape == CLAY_SH_RANDOM && old_phase > s->phase[m])
            s->value[m] = rand_bipolar(s);
        else if (shape != CLAY_SH_HOLD && shape != CLAY_SH_RANDOM)
            s->value[m] = shape_value(shape, m, s->phase[m], s);
        out[m] = s->value[m] * amount * s->env[m];
    }
}
