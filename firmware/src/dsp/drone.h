/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X Drone: one continuously evolving ambient voice.
 * CHOIR: three detuned PolyBLEP saws.
 * PARTIALS: eight additive components using rotating phasors.
 * BREATH: noise through three tuned resonators.
 * No allocation, tables, libm, or per-sample transcendental calls.
 */
#pragma once
#include <stdint.h>
#include "x0x_param.h"

enum {
    DRONE_LEVEL, DRONE_ROOT, DRONE_CHOIR, DRONE_DETUNE,
    DRONE_PARTIALS, DRONE_TILT, DRONE_BREATH, DRONE_COLOR,
    DRONE_MOTION, DRONE_TIDE, DRONE_CUTOFF, DRONE_RESONANCE,
    DRONE_ATTACK, DRONE_RELEASE, DRONE_GRAIN, DRONE_DRIFT,
    DRONE_NPARAMS
};

typedef struct {
    float p[DRONE_NPARAMS], target[DRONE_NPARAMS], mod[DRONE_NPARAMS];
    float phase[3], partial_x[8], partial_y[8];
    float partial_c[8], partial_s[8], partial_amp[8];
    float res_y1[3], res_y2[3], res_c1[3], res_c2[3], res_g[3];
    float env, gate, level, cutoff, lp;
    float motion, tide_phase, tide;
    float drift[4];
    float noise_lp;
    uint32_t rng;
    uint32_t motion_count;
    uint8_t note, active;
} drone_t;

const x0x_param_t *drone_param(int i);
void drone_init(drone_t *d);
void drone_set(drone_t *d, int i, int value);
void drone_modulate(drone_t *d, int i, float amount);
void drone_note_on(drone_t *d, int note, float velocity);
void drone_note_off(drone_t *d);
void drone_trigger(drone_t *d, float velocity);
int drone_active(const drone_t *d);
void drone_render(drone_t *d, float *out, int n);
