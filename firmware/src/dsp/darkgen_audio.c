/* SPDX-License-Identifier: GPL-3.0-only */
/* Small mono percussion synthesizer for Dark Generator. Float-only, no libm, no allocation. */
#include "darkgen_audio.h"
#include "fastmath.h"

static uint32_t noise_u32(uint32_t *r)
{
    uint32_t x = *r ? *r : 0xA341316Cu;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *r = x;
    return x;
}

static void fire(darkgen_audio_t *a, uint8_t voices, uint8_t velocity)
{
    float g = (float)velocity * (1.0f / 127.0f);
    if (voices & DG_KICK)  a->env[0] = g;
    if (voices & DG_LOW)   a->env[1] = g;
    if (voices & DG_HAT)   a->env[2] = g;
    if (voices & DG_METAL) a->env[3] = g;
    if (voices & DG_NOISE) a->env[4] = g;
}

void darkgen_audio_init(darkgen_audio_t *a, uint32_t seed)
{
    int i;
    if (!a)
        return;
    for (i = 0; i < 5; ++i)
        a->env[i] = 0.0f;
    for (i = 0; i < 5; ++i)
        a->phase[i] = 0.0f;
    a->noise_lp = 0.0f;
    a->hat_lp = 0.0f;
    a->rng = seed ? seed : 0xA341316Cu;
    a->step_samples = 0.0f;
    a->ratchet_samples = 0.0f;
    a->delay_left = 0;
    a->ratchet_left = 0;
    a->pending_voices = 0;
    a->pending_velocity = 0;
    a->pending_ratchet = 1;
}

void darkgen_audio_all_sound_off(darkgen_audio_t *a)
{
    int i;
    if (!a)
        return;
    for (i = 0; i < 5; ++i)
        a->env[i] = 0.0f;
    a->noise_lp = 0.0f;
    a->hat_lp = 0.0f;
    a->delay_left = 0;
    a->ratchet_left = 0;
    a->pending_voices = 0;
    a->pending_velocity = 0;
    a->pending_ratchet = 1;
}

void darkgen_audio_trigger(darkgen_audio_t *a, const darkgen_step_t *s, float sp16)
{
    float delay;
    if (!a || !s || !s->voices || !s->velocity || sp16 < 1.0f)
        return;
    a->pending_voices = s->voices;
    a->pending_velocity = s->velocity;
    a->pending_ratchet = s->ratchet < 1u ? 1u : s->ratchet > 4u ? 4u : s->ratchet;
    a->step_samples = sp16;
    a->ratchet_samples = sp16 / (float)a->pending_ratchet;
    delay = sp16 * (float)(s->micro < 0 ? 0 : s->micro > 12 ? 12 : s->micro) * (1.0f / 96.0f);
    a->delay_left = (int32_t)(delay + 0.5f);
    a->ratchet_left = 0;
    if (a->delay_left == 0) {
        fire(a, a->pending_voices, a->pending_velocity);
        if (a->pending_ratchet > 1u)
            a->ratchet_left = (int32_t)(a->ratchet_samples + 0.5f);
        else
            a->pending_voices = 0;
    }
}

int darkgen_audio_active(const darkgen_audio_t *a)
{
    int i;
    if (!a)
        return 0;
    if (a->pending_voices)
        return 1;
    for (i = 0; i < 5; ++i)
        if (a->env[i] > 0.0001f)
            return 1;
    return 0;
}

void darkgen_audio_render(darkgen_audio_t *a, float *out, int n)
{
    int i;
    if (!a || !out || n <= 0)
        return;
    for (i = 0; i < n; ++i) {
        float kick = 0.0f, low = 0.0f, hat = 0.0f, metal = 0.0f, noise = 0.0f;
        float x, hp, sum;
        uint32_t r;
        if (a->pending_voices) {
            if (a->delay_left > 0) {
                if (--a->delay_left == 0) {
                    fire(a, a->pending_voices, a->pending_velocity);
                    if (a->pending_ratchet > 1u)
                        a->ratchet_left = (int32_t)(a->ratchet_samples + 0.5f);
                    else
                        a->pending_voices = 0;
                }
            } else if (a->pending_ratchet > 1u) {
                if (--a->ratchet_left <= 0) {
                    --a->pending_ratchet;
                    if (a->pending_ratchet) {
                        fire(a, a->pending_voices, a->pending_velocity);
                        a->ratchet_left = (int32_t)(a->ratchet_samples + 0.5f);
                    } else
                        a->pending_voices = 0;
                }
            }
        }

        if (a->env[0] > 0.0001f) {
            float e = a->env[0];
            kick = fm_sin_turns(a->phase[0]) * e;
            a->phase[0] += (42.0f + 82.0f * e) * (1.0f / DARKGEN_AUDIO_FS);
            if (a->phase[0] >= 1.0f) a->phase[0] -= 1.0f;
            a->env[0] = e * 0.9985f;
        } else a->env[0] = 0.0f;

        if (a->env[1] > 0.0001f) {
            float e = a->env[1];
            low = fm_sin_turns(a->phase[1]) * e;
            a->phase[1] += (58.0f + 34.0f * e) * (1.0f / DARKGEN_AUDIO_FS);
            if (a->phase[1] >= 1.0f) a->phase[1] -= 1.0f;
            a->env[1] = e * 0.9990f;
        } else a->env[1] = 0.0f;

        r = noise_u32(&a->rng);
        x = ((float)(int32_t)(r >> 8) - 8388608.0f) * (1.0f / 8388608.0f);
        if (a->env[2] > 0.0001f) {
            hp = x - a->hat_lp;
            a->hat_lp += (x - a->hat_lp) * 0.035f;
            hat = hp * a->env[2];
            a->env[2] *= 0.990f;
        } else a->env[2] = 0.0f;

        if (a->env[3] > 0.0001f) {
            float e = a->env[3];
            float m = fm_sin_turns(a->phase[2]) + 0.65f * fm_sin_turns(a->phase[3]) +
                      0.4f * fm_sin_turns(a->phase[4]);
            metal = m * (e * 0.22f);
            a->phase[2] += 317.0f * (1.0f / DARKGEN_AUDIO_FS);
            a->phase[3] += 479.0f * (1.0f / DARKGEN_AUDIO_FS);
            a->phase[4] += 733.0f * (1.0f / DARKGEN_AUDIO_FS);
            if (a->phase[2] >= 1.0f) a->phase[2] -= 1.0f;
            if (a->phase[3] >= 1.0f) a->phase[3] -= 1.0f;
            if (a->phase[4] >= 1.0f) a->phase[4] -= 1.0f;
            a->env[3] = e * 0.9985f;
        } else a->env[3] = 0.0f;

        if (a->env[4] > 0.0001f) {
            a->noise_lp += (x - a->noise_lp) * 0.18f;
            noise = a->noise_lp * a->env[4] * 0.55f;
            a->env[4] *= 0.996f;
        } else a->env[4] = 0.0f;

        sum = kick * 0.72f + low * 0.55f + hat * 0.24f + metal + noise;
        out[i] = fm_tanhf(sum * 0.72f);
    }
}
