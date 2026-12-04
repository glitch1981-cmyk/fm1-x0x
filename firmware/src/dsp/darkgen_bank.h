/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
#include "../seq/pattern.h"
#include "darkgen.h"

/* Per-pattern runtime state for the BREAK replacement.
 * Each pattern owns two immutable-to-the-audio-core buffers. The audio side
 * latches one buffer for a complete bar; the main loop evolves only its peer. */
typedef struct {
    darkgen_cfg_t cfg[NPAT];
    darkgen_pattern_t pattern[NPAT][2];
    volatile uint8_t active[NPAT];
    volatile uint8_t prepare_req[NPAT];
    volatile uint8_t playing_pattern;
    volatile uint8_t playing_buffer;
} darkgen_bank_t;

void darkgen_bank_init(darkgen_bank_t *bank, uint32_t seed);
void darkgen_bank_stop(darkgen_bank_t *bank);
const darkgen_step_t *darkgen_bank_step(darkgen_bank_t *bank, uint8_t pattern, uint8_t step);
void darkgen_bank_configure(darkgen_bank_t *bank, uint8_t pattern, const darkgen_cfg_t *cfg);
void darkgen_bank_service(darkgen_bank_t *bank);
