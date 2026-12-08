/* SPDX-License-Identifier: GPL-3.0-only */
/* AMI 909: compact, deterministic 64-step per-voice rhythm generator. */
#pragma once
#include <stdint.h>
#include "pattern.h"

/* The first two values are retained in the existing packed pattern settings.
 * The remaining packed bytes are reserved for compatibility with older projects. */
typedef struct {
    uint8_t groove;       /* 0..127: straight -> syncopated kick vocabulary */
    uint8_t density;      /* 0..127: core -> support -> ornament, 0 = silent */
} ami909_cfg_t;

typedef struct {
    uint8_t groove;       /* 0..127: rhythmic variation */
    uint8_t density;      /* 0..127: event population */
    int8_t shift;         /* -8..+8 sequencer steps */
    uint8_t feel;         /* 0..127: straight -> broken */
} ami909_live_cfg_t;

void ami909_defaults(ami909_cfg_t *cfg);
void ami909_live_generate(dpart_t *part, int voice, const ami909_live_cfg_t *cfg, uint32_t seed);
void ami909_live_breakdown(dpart_t *part, int voice, ami909_live_cfg_t *cfg, uint32_t seed);
uint32_t ami909_new_seed(uint32_t entropy);
