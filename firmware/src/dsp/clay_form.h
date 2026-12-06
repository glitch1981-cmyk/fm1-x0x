/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
 * CLAY FORM compatibility API adapted for X0X.
 */
#pragma once
#include <stdint.h>
#define CLAY_FORM_EU_N 26
#define CLAY_FORM_RES_N 25
#define CLAY_FORM_SHAPE_N 55
uint32_t clay_form_hash(uint32_t h);
int clay_form_euclid(uint32_t euclid, uint32_t step, uint32_t seed, uint32_t lane);
uint32_t clay_form_step(uint32_t beat_q16, uint32_t resolution);
/* Original engine order (TABLES, HITS, GESTURES, NOTES, FM). */
const char *clay_form_shape_name(uint32_t shape);
/* XOX page order: HITS first, then TABLES, then GESTURES/NOTES/FM. */
uint32_t clay_form_shape_from_ui(uint32_t ui_shape);

/* JIANT DRONE CLAY gesture engine: six concurrent gesture slots, four modulator lanes. */
#define CLAY_FORM_GESTURES 6
enum { CLAY_FORM_TABLE, CLAY_FORM_HIT, CLAY_FORM_GESTURE, CLAY_FORM_NOTE, CLAY_FORM_FM };
typedef struct {
    uint8_t shape, mod, velocity, key, active;
    uint16_t length;
    uint32_t start_clock_q18;
} clay_gesture_t;
typedef struct {
    int16_t modulation[4];
    int32_t semitones, note_energy;
    int32_t hit_pitch_q4, hit_amount, hit_gain, hit_noise, hit_cutoff;
    uint8_t hit_trigger;
} clay_gesture_out_t;
typedef struct {
    uint32_t clock_q18;
    clay_gesture_t gesture[CLAY_FORM_GESTURES];
    int16_t modulation[4];
    uint8_t hit_trigger;
} clay_gesture_state_t;
void clay_gesture_reset(clay_gesture_state_t *state);
void clay_gesture_spawn(clay_gesture_state_t *state, uint32_t shape, uint32_t mod,
                        uint32_t velocity, uint32_t decay, uint32_t key);
void clay_gesture_advance(clay_gesture_state_t *state, uint32_t beat_delta_q16,
                          const uint8_t amount[4], const uint8_t decay[4],
                          const uint8_t rate[4], clay_gesture_out_t *out);
