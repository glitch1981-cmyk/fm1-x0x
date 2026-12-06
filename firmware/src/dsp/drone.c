/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X Drone. Single-voice FRASIL-inspired CHOIR / PARTIALS / BREATH engine. */
#include "drone.h"
#include "fastmath.h"

#define FS 44100.0f
#define INV_FS (1.0f / FS)
#define CHUNK 32
#define DRONE_PI 3.14159265358979f

static const x0x_param_t P[DRONE_NPARAMS] = {
    {"LEVEL", 127, 96, 0}, {"ROOT", 127, 48, 0}, {"CHOIR", 127, 90, 0}, {"DETUNE", 127, 24, 0},
    {"PARTS", 127, 72, 0}, {"TILT", 127, 64, 0}, {"BREATH", 127, 42, 0}, {"COLOR", 127, 64, 0},
    {"MOTION", 127, 38, 0}, {"TIDE", 127, 28, 0}, {"CUTOFF", 127, 88, 0}, {"RESO", 127, 28, 0},
    {"ATTACK", 127, 48, 0}, {"RELEASE", 127, 100, 0}, {"GRAIN", 127, 12, 0}, {"DRIFT", 127, 40, 0}
};

static const float PARTIAL_RATIO[8] = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f};
static const float RES_RATIO_A[3] = {1.0f, 2.73f, 5.19f};
static const float RES_RATIO_B[3] = {1.0f, 3.17f, 6.41f};

const x0x_param_t *drone_param(int i) { return i >= 0 && i < DRONE_NPARAMS ? &P[i] : 0; }

static float drone_value(const drone_t *d, int i)
{
    return fm_clampf(d->p[i] + d->mod[i], 0.0f, 127.0f);
}

void drone_modulate(drone_t *d, int i, float amount)
{
    if (i < 0 || i >= DRONE_NPARAMS) return;
    d->mod[i] = fm_clampf(amount, -64.0f, 64.0f);
}

static uint32_t random_u32(drone_t *d)
{
    uint32_t x = d->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    d->rng = x ? x : 0x6D2B79F5u;
    return d->rng;
}

static float random_bipolar(drone_t *d)
{
    return (float)(int32_t)random_u32(d) * (1.0f / 2147483648.0f);
}

static float poly_blep(float t, float dt)
{
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.0f;
    }
    if (t > 1.0f - dt) {
        t = (t - 1.0f) / dt;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}

static float saw(float phase, float inc)
{
    float y = 2.0f * phase - 1.0f;
    y -= poly_blep(phase, inc);
    return y;
}

static float midi_hz(int note)
{
    /* A4 = 440 Hz. The table-free exponential is calculated only when pitch changes. */
    return 440.0f * fm_exp2f(((float)note - 69.0f) * (1.0f / 12.0f));
}

static float drone_hz(const drone_t *d)
{
    int note = (int)d->note + (int)(d->mod[DRONE_ROOT] * (12.0f / 64.0f));
    if (note < 0) note = 0;
    if (note > 127) note = 127;
    return midi_hz(note);
}

static void partial_setup(drone_t *d, float hz)
{
    int k;
    float tilt = (drone_value(d, DRONE_TILT) - 64.0f) * (1.0f / 127.0f);
    float evolve = d->drift[1] * drone_value(d, DRONE_DRIFT) * (1.0f / 127.0f);
    for (k = 0; k < 8; k++) {
        float h = PARTIAL_RATIO[k];
        float f = hz * h * fm_exp2f((float)k * evolve * (1.0f / 900.0f));
        float a = fm_exp2f(-((float)k) * (0.12f + tilt * 0.55f));
        if (f > 0.45f * FS)
            a = 0.0f;
        d->partial_c[k] = fm_cosf(FM_TWO_PI * f * INV_FS);
        d->partial_s[k] = fm_sinf(FM_TWO_PI * f * INV_FS);
        d->partial_amp[k] = a * (1.0f - (float)k * 0.065f);
    }
}

static void resonator_setup(drone_t *d, float hz)
{
    int k;
    float q = 2.0f + drone_value(d, DRONE_RESONANCE) * (1.0f / 127.0f) * 34.0f;
    float color = drone_value(d, DRONE_COLOR) * (1.0f / 127.0f);
    for (k = 0; k < 3; k++) {
        float ratio = RES_RATIO_A[k] + (RES_RATIO_B[k] - RES_RATIO_A[k]) * color;
        float f = fm_minf(hz * ratio, 0.22f * FS);
        float r = fm_expf(-DRONE_PI * f / (q * FS));
        float c = 2.0f * r * fm_cosf(FM_TWO_PI * f * INV_FS);
        d->res_c1[k] = c;
        d->res_c2[k] = -r * r;
        d->res_g[k] = (1.0f - r) * (0.45f + 0.12f * (float)k);
    }
}

static void update_motion(drone_t *d)
{
    float m = drone_value(d, DRONE_MOTION) * (1.0f / 127.0f);
    float a = 0.0004f + m * 0.012f;
    int k;
    for (k = 0; k < 4; k++) {
        float target = random_bipolar(d);
        d->drift[k] += (target - d->drift[k]) * a;
    }
}

void drone_init(drone_t *d)
{
    int k;
    for (k = 0; k < DRONE_NPARAMS; k++) {
        d->p[k] = d->target[k] = (float)P[k].def;
        d->mod[k] = 0.0f;
    }
    for (k = 0; k < 3; k++)
        d->phase[k] = 0.0f;
    for (k = 0; k < 8; k++) {
        d->partial_x[k] = 1.0f;
        d->partial_y[k] = 0.0f;
    }
    for (k = 0; k < 3; k++)
        d->res_y1[k] = d->res_y2[k] = 0.0f;
    for (k = 0; k < 4; k++)
        d->drift[k] = 0.0f;
    d->env = d->gate = d->lp = d->noise_lp = 0.0f;
    d->level = 0.0f;
    d->cutoff = 1800.0f;
    d->motion = d->tide_phase = d->tide = 0.0f;
    d->rng = 0x6D2B79F5u;
    d->motion_count = 0;
    d->note = 48;
    d->active = 0;
    partial_setup(d, midi_hz(d->note));
    resonator_setup(d, midi_hz(d->note));
}

void drone_set(drone_t *d, int i, int value)
{
    if (i < 0 || i >= DRONE_NPARAMS)
        return;
    if (value < 0)
        value = 0;
    if (value > 127)
        value = 127;
    d->target[i] = (float)value;
    if (i == DRONE_ROOT) {
        d->note = (uint8_t)value;
        partial_setup(d, midi_hz(value));
        resonator_setup(d, midi_hz(value));
    }
}

void drone_note_on(drone_t *d, int note, float velocity)
{
    if (note < 0) note = 0;
    if (note > 127) note = 127;
    d->note = (uint8_t)note;
    d->gate = 1.0f;
    d->active = 1;
    drone_trigger(d, velocity);
    partial_setup(d, drone_hz(d));
    resonator_setup(d, drone_hz(d));
}

void drone_note_off(drone_t *d) { d->gate = 0.0f; }

void drone_trigger(drone_t *d, float velocity)
{
    float v = fm_clampf(velocity, 0.0f, 1.0f);
    d->env += (1.0f - d->env) * (0.35f + 0.55f * v);
    d->active = 1;
}

int drone_active(const drone_t *d) { return d->active != 0; }

void drone_render(drone_t *d, float *out, int n)
{
    int i, k;
    float hz = drone_hz(d);
    float choir = drone_value(d, DRONE_CHOIR) * (1.0f / 127.0f);
    float partials = drone_value(d, DRONE_PARTIALS) * (1.0f / 127.0f);
    float breath = drone_value(d, DRONE_BREATH) * (1.0f / 127.0f);
    float detune = drone_value(d, DRONE_DETUNE) * (1.0f / 127.0f);
    float grain = drone_value(d, DRONE_GRAIN) * (1.0f / 127.0f);
    float attack = 0.00002f + drone_value(d, DRONE_ATTACK) * (1.0f / 127.0f) * 0.0018f;
    float release = 0.0000008f + drone_value(d, DRONE_RELEASE) * (1.0f / 127.0f) * 0.0000018f;
    float base_inc = hz * INV_FS;
    float cutoff_hz = 120.0f + drone_value(d, DRONE_CUTOFF) * (1.0f / 127.0f) * 11800.0f;
    float motion_amt = drone_value(d, DRONE_MOTION) * (1.0f / 127.0f);
    float tide_amt = drone_value(d, DRONE_TIDE) * (1.0f / 127.0f);
    float level = drone_value(d, DRONE_LEVEL) * (1.0f / 127.0f) * 0.22f;
    float lp_a, dc = 0.0f;

    if (!d->active) {
        for (i = 0; i < n; i++) out[i] = 0.0f;
        return;
    }

    for (k = 0; k < DRONE_NPARAMS; k++)
        d->p[k] += (d->target[k] - d->p[k]) * 0.0022651f;

    /* Recalculate slow controls and resonator coefficients once per audio block. */
    d->tide_phase += (float)n * INV_FS / (8.0f + tide_amt * 112.0f);
    if (d->tide_phase >= 1.0f) d->tide_phase -= 1.0f;
    d->tide = fm_sin_turns(d->tide_phase) * tide_amt;
    if ((d->motion_count += (uint32_t)n) >= 256u) {
        d->motion_count &= 255u;
        update_motion(d);
        partial_setup(d, hz);
        resonator_setup(d, hz);
    }
    cutoff_hz *= fm_exp2f((d->tide * 0.35f + d->drift[2] * motion_amt * 0.08f));
    cutoff_hz = fm_clampf(cutoff_hz, 80.0f, 14000.0f);
    lp_a = 1.0f - fm_expf(-FM_TWO_PI * cutoff_hz * INV_FS);

    /* PolyBLEP oscillators use a little phase spread for a broad, stable choir. */
    {
        float d0 = base_inc * fm_exp2f(-detune * (0.0030f + d->drift[0] * 0.0015f));
        float d1 = base_inc;
        float d2 = base_inc * fm_exp2f(detune * (0.0030f + d->drift[0] * 0.0015f));
        float g = 0.0f;
        for (i = 0; i < n; i++) {
            float a, b, c, sum = 0.0f, p_sum = 0.0f, noise, rsum = 0.0f, x;
            float e_step;
            if (d->gate > 0.5f) {
                d->env += (1.0f - d->env) * attack;
            } else {
                d->env += (0.0f - d->env) * release;
                if (d->env < 1e-5f) d->env = 0.0f;
            }
            d->phase[0] += d0; if (d->phase[0] >= 1.0f) d->phase[0] -= 1.0f;
            d->phase[1] += d1; if (d->phase[1] >= 1.0f) d->phase[1] -= 1.0f;
            d->phase[2] += d2; if (d->phase[2] >= 1.0f) d->phase[2] -= 1.0f;
            a = saw(d->phase[0], d0);
            b = saw(d->phase[1], d1);
            c = saw(d->phase[2], d2);
            sum = (a + b + c) * (1.0f / 3.0f) * choir;

            for (k = 0; k < 8; k++) {
                float px = d->partial_x[k], py = d->partial_y[k];
                float nx = px * d->partial_c[k] - py * d->partial_s[k];
                float ny = py * d->partial_c[k] + px * d->partial_s[k];
                d->partial_x[k] = nx;
                d->partial_y[k] = ny;
                p_sum += py * d->partial_amp[k];
            }
            p_sum *= partials * 0.22f;

            x = (float)((int32_t)(random_u32(d) >> 8) - 0x800000) * (1.0f / 8388608.0f);
            if (grain > 0.001f) {
                uint32_t threshold = (uint32_t)(grain * grain * 4294967040.0f);
                if ((random_u32(d) & 0xFFFFFFFFu) > threshold)
                    x *= 0.08f;
            }
            d->noise_lp += 0.04f * (x - d->noise_lp);
            noise = (x - d->noise_lp) * (0.35f + 0.65f * drone_value(d, DRONE_COLOR) * (1.0f / 127.0f));
            for (k = 0; k < 3; k++) {
                float y = d->res_g[k] * noise + d->res_c1[k] * d->res_y1[k] +
                          d->res_c2[k] * d->res_y2[k];
                d->res_y2[k] = d->res_y1[k];
                d->res_y1[k] = fm_flush(y);
                rsum += y;
            }
            rsum *= breath * 0.18f;

            sum += p_sum + rsum;
            e_step = d->env * level * (0.18f + 0.82f * d->gate);
            g += (e_step - g) * 0.0018f;
            sum *= g;
            d->lp += lp_a * (sum - d->lp);
            dc = d->lp;
            out[i] = fm_tanhf(dc * 1.4f);
        }
    }
    if (d->env == 0.0f && d->gate == 0.0f) {
        d->active = 0;
        d->lp = d->noise_lp = 0.0f;
        for (k = 0; k < 3; k++)
            d->res_y1[k] = d->res_y2[k] = 0.0f;
    }
}
