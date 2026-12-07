/* SPDX-License-Identifier: GPL-3.0-only */
/* AMI: compact, deterministic 64-step TR-909 groove generator.
 * Pattern-only: this module never accesses the audio engine or sound parameters. */
#pragma once
#include <stdint.h>
#include "pattern.h"

enum { AMI_TECHNO, AMI_BREAKBEAT, AMI_IDM, AMI_TRANCE, AMI_MINIMAL, AMI_NSTYLES };
extern const char *const AMI_STYLE_NAMES[AMI_NSTYLES];

typedef struct {
    uint8_t groove;       /* 0..127: syncopation and offbeat emphasis */
    uint8_t density;      /* 0..127: secondary events */
    uint8_t evolution;    /* 0..127: variation across four bars / mutation depth */
    uint8_t style;        /* AMI_* */
} ami909_cfg_t;

void ami909_defaults(ami909_cfg_t *cfg);
uint32_t ami909_new_seed(uint32_t entropy);
void ami909_generate(dpart_t *part, const ami909_cfg_t *cfg, uint32_t seed);
void ami909_mutate(dpart_t *part, const ami909_cfg_t *cfg, uint32_t *rng);
void ami909_breakdown(dpart_t *part, const ami909_cfg_t *cfg, uint32_t *rng);
