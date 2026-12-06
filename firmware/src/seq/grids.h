/* SPDX-License-Identifier: GPL-3.0-only */
/*
 * Mutable Instruments Grids pattern-map generator, adapted for X0X.
 * Copyright 2011-2012 Emilie Gillet.
 * Original source: https://github.com/pichenettes/eurorack/tree/master/grids
 *
 * This is a C99 port of Grids' drum-map interpolation and density threshold.
 * It deliberately contains no clock, hardware, audio, or UI code.
 */
#ifndef X0X_GRIDS_H
#define X0X_GRIDS_H

#include <stdint.h>

#define GRIDS_PARTS 3
#define GRIDS_STEPS 32
#define GRIDS_MAX_STEPS 64
#define GRIDS_WORDS 2

typedef struct {
    uint8_t x;                 /* map X: 0..255 */
    uint8_t y;                 /* map Y: 0..255 */
    uint8_t randomness;        /* map perturbation: 0..255 */
    uint8_t swing;             /* original Grids swing switch: disables map perturbation */
    uint8_t density[GRIDS_PARTS]; /* BD, SD, HH: 0..255 */
    uint32_t seed;             /* deterministic seed; zero selects the original Grids seed 0x21 */
} grids_settings_t;

typedef struct {
    uint32_t hit[GRIDS_PARTS][GRIDS_WORDS];
    uint32_t accent[GRIDS_PARTS][GRIDS_WORDS];
} grids_pattern_t;

/* Generate 1..64 sixteenth steps. The original 32-step Grids map repeats for
 * the second bar; its per-part random perturbation is refreshed at each bar. */
void grids_generate(const grids_settings_t *settings,
                    grids_pattern_t *pattern,
                    uint8_t steps);

#endif
