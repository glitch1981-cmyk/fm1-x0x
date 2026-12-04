/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>

/* Dark Generator: deterministic, pattern-first industrial rhythm generator.
 * This module has no audio-thread dependencies and allocates no memory. */
#define DARKGEN_STEPS 16

enum {
    DG_KICK  = 1u << 0,
    DG_LOW   = 1u << 1,
    DG_HAT   = 1u << 2,
    DG_METAL = 1u << 3,
    DG_NOISE = 1u << 4
};

typedef struct {
    uint8_t density;       /* 0..100: activity */
    uint8_t complexity;    /* 0..100: syncopation and event variety */
    uint8_t groove;        /* 0..100: offbeat timing amount */
    uint8_t evolution;     /* 0..100: probability of replacing a step per bar */
    uint32_t seed;         /* reproducible random stream */
} darkgen_cfg_t;

typedef struct {
    uint8_t voices;        /* DG_* bit mask; multiple layers may share a step */
    uint8_t velocity;      /* 1..127; zero means rest */
    uint8_t ratchet;       /* 1..4 */
    int8_t micro;          /* 0..12, positive offset in 1/96 of a 16th step */
} darkgen_step_t;

typedef struct {
    darkgen_step_t step[DARKGEN_STEPS];
    uint32_t seed;
    uint32_t generation;
} darkgen_pattern_t;

void darkgen_defaults(darkgen_cfg_t *cfg, uint32_t seed);
void darkgen_generate(const darkgen_cfg_t *cfg, darkgen_pattern_t *out,
                      const darkgen_pattern_t *previous, uint16_t lock_mask);
void darkgen_evolve(const darkgen_cfg_t *cfg, darkgen_pattern_t *pattern, uint16_t lock_mask);
