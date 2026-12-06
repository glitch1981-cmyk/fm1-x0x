/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
 * CLAY timing and Euclidean primitives ported from JIANT DRONE CLAY.
 * Copyright and license notice retained; X0X adapter API.
 */
#pragma once
#include <stdint.h>
#define CLAY_FORM_EU_N 26
#define CLAY_FORM_RES_N 25
uint32_t clay_form_hash(uint32_t h);
int clay_form_euclid(uint32_t euclid, uint32_t step, uint32_t seed, uint32_t lane);
uint32_t clay_form_step(uint32_t beat_q16, uint32_t resolution);
