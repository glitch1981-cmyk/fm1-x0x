/* SPDX-License-Identifier: GPL-3.0-only */
/* Offline 808 MAP groove generator.
 * MAP data and interpolation: Mutable Instruments Grids, Copyright 2012 Emilie Gillet.
 * This file changes pattern data only; it is not part of the audio engine. */
#pragma once
#include "pattern.h"

enum { DG_TECHNO, DG_BREAKBEAT, DG_IDM, DG_NSTYLES };
enum { DG_KICK, DG_SNARE, DG_CLOSED_HAT, DG_OPEN_HAT, DG_CHANNELS };
enum { DG_UNCHANGED, DG_CHANGED, DG_NEW_FIRST, DG_INVALID };

typedef struct {
    uint16_t rng;
    uint16_t map_seed;
    uint8_t style;
    uint8_t fill[DG_CHANNELS];
    uint8_t offset[DG_CHANNELS];
} drum_gen_cfg_t;

/* Transient session settings; deliberately not stored in pattern_t/project_t. */
extern drum_gen_cfg_t drum_gen_session;

typedef struct {
    uint32_t hit[DG_CHANNELS][NSW];
    uint32_t accent[NSW];
    drum_gen_cfg_t cfg;
} drum_gen_edit_t;

void drum_gen_init(uint16_t seed);
void drum_gen_normalize(drum_gen_cfg_t *cfg, int pattern_len);
int drum_gen_new(const dpart_t *drum, const drum_gen_cfg_t *cfg, drum_gen_edit_t *edit);
int drum_gen_mutate(const dpart_t *drum, const drum_gen_cfg_t *cfg, drum_gen_edit_t *edit);
void drum_gen_apply(dpart_t *drum, drum_gen_cfg_t *cfg, const drum_gen_edit_t *edit);
