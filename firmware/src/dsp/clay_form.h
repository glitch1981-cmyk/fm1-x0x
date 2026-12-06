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
