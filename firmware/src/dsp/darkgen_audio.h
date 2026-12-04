/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "darkgen.h"

#define DARKGEN_AUDIO_FS 44100

typedef struct {
    float env[5];
    float phase[5];
    float noise_lp;
    float hat_lp;
    uint32_t rng;
    float step_samples;
    float ratchet_samples;
    int32_t delay_left;
    int32_t ratchet_left;
    uint8_t pending_voices;
    uint8_t pending_velocity;
    uint8_t pending_ratchet;
} darkgen_audio_t;

void darkgen_audio_init(darkgen_audio_t *audio, uint32_t seed);
void darkgen_audio_all_sound_off(darkgen_audio_t *audio);
void darkgen_audio_trigger(darkgen_audio_t *audio, const darkgen_step_t *step, float samples_per_step);
void darkgen_audio_render(darkgen_audio_t *audio, float *out, int n);
int darkgen_audio_active(const darkgen_audio_t *audio);
