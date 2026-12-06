/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
#include "x0x_param.h"
#include "clay_form.h"

#define CLAY_MODS 4
#define CLAY_FIELDS 6
#define CLAY_MOD_RATE_N 26

enum {
    CLAY_ON, CLAY_OCT, CLAY_RATE, CLAY_RUN, CLAY_PITCH, CLAY_SEED, CLAY_KEYS,
    CLAY_GLOBAL_N
};
enum {
    CLAY_DEST, CLAY_SHAPE, CLAY_EUCLID, CLAY_AMOUNT, CLAY_DECAY, CLAY_MOD_RATE
};
enum {
    CLAY_SH_KICK=0, CLAY_SH_SINE=12, CLAY_SH_RAMP=24,
    CLAY_SH_TRIANGLE=26, CLAY_SH_PULSE=27, CLAY_SH_N=CLAY_FORM_SHAPE_N
};
enum {
    CLAY_RATE_HOLD, CLAY_RATE_BAR, CLAY_RATE_HALF, CLAY_RATE_QUARTER,
    CLAY_RATE_EIGHTH, CLAY_RATE_SIXTEENTH, CLAY_RATE_THIRTYSECOND,
    CLAY_RATE_SIXTYFOURTH, CLAY_RATE_N = CLAY_MOD_RATE_N
};

typedef struct {
    int16_t global[CLAY_GLOBAL_N];
    int16_t mod[CLAY_MODS][CLAY_FIELDS];
} clay_config_t;

typedef struct {
    float phase[CLAY_MODS];
    float env[CLAY_MODS];
    float value[CLAY_MODS];
    float beat_phase;
    uint32_t drone_step;
    uint8_t drone_step_valid;
    uint32_t step[CLAY_MODS];
    uint32_t rng;
    uint8_t last_hit[CLAY_MODS];
    uint8_t drone_hit;
    uint32_t beat_q16;
    clay_gesture_state_t gesture;
    clay_gesture_out_t gesture_out;
    uint32_t key_line[CLAY_MODS];
    uint8_t key_line_active[CLAY_MODS];
} clay_state_t;

const x0x_param_t *clay_param(int voice, int index);
void clay_set_param(clay_config_t *cfg, int voice, int index, int value);
void clay_defaults(clay_config_t *cfg);
void clay_init(clay_state_t *st, uint32_t seed);
void clay_reset(clay_state_t *st);
int clay_should_run(const clay_config_t *cfg, int transport_playing);
void clay_key_strike(const clay_config_t *cfg, clay_state_t *st,
                     int mod, int key, int velocity, int record);
void clay_process(const clay_config_t *cfg, clay_state_t *st,
                  float bpm, uint32_t frames, float out[CLAY_MODS]);
