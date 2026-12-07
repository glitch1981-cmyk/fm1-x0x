/* SPDX-License-Identifier: GPL-3.0-only */
/* AMI: compact, deterministic 64-step TR-909 groove generator.
 * Pattern-only: this module never accesses the audio engine or sound parameters. */
#pragma once
#include <stdint.h>
#include "pattern.h"

enum { AMI_TIGHT, AMI_ROLLING, AMI_POLYRHYTHM, AMI_SPARSE, AMI_FREE, AMI_NSTYLES };
extern const char *const AMI_STYLE_NAMES[AMI_NSTYLES];

typedef struct {
    uint8_t groove;       /* 0..127: straight kick -> syncopated / broken kick */
    uint8_t density;      /* 0..127: event population across supporting voices */
    uint8_t evolution;    /* 0..127: phrase development and mutation depth */
    uint8_t style;        /* AMI_* non-genre accompaniment character */
} ami909_cfg_t;

typedef struct {
    uint8_t groove;       /* 0..127: generated rhythmic motif */
    uint8_t density;      /* 0..127: core -> support -> ornament, 0 = silent */
    int8_t shift;         /* -8..+8 sequencer steps */
    uint8_t feel;         /* 0..127: straight -> broken */
} ami909_live_cfg_t;

void ami909_defaults(ami909_cfg_t *cfg);
void ami909_live_generate(dpart_t *part, int voice, const ami909_live_cfg_t *cfg, uint32_t seed);
void ami909_live_breakdown(dpart_t *part, int voice, ami909_live_cfg_t *cfg, uint32_t seed);
uint32_t ami909_new_seed(uint32_t entropy);
void ami909_generate(dpart_t *part, const ami909_cfg_t *cfg, uint32_t seed);
void ami909_mutate(dpart_t *part, const ami909_cfg_t *cfg, uint32_t *rng);
void ami909_breakdown(dpart_t *part, const ami909_cfg_t *cfg, uint32_t *rng);
