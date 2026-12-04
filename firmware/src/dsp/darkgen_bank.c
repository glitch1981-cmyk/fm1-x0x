/* SPDX-License-Identifier: GPL-3.0-only */
#include "darkgen_bank.h"

void darkgen_bank_init(darkgen_bank_t *bank, uint32_t seed)
{
    int p;
    if (!bank)
        return;
    for (p = 0; p < NPAT; ++p) {
        uint32_t s = seed ^ (0x9E3779B9u * (uint32_t)(p + 1));
        darkgen_defaults(&bank->cfg[p], s);
        darkgen_generate(&bank->cfg[p], &bank->pattern[p][0], 0, 0);
        bank->pattern[p][1] = bank->pattern[p][0];
        bank->active[p] = 0;
        bank->prepare_req[p] = 0;
    }
    bank->playing_pattern = 0;
    bank->playing_buffer = 0;
}

/* Called from the sequencer callback. Step zero latches both the pattern ID
 * and its active buffer; later steps never follow a mid-bar pattern change. */
const darkgen_step_t *darkgen_bank_step(darkgen_bank_t *bank, uint8_t pattern, uint8_t step)
{
    uint8_t p, b;
    if (!bank)
        return 0;
    if (pattern >= NPAT)
        pattern = 0;
    if (step == 0) {
        bank->playing_pattern = pattern;
        bank->playing_buffer = bank->active[pattern];
    }
    p = bank->playing_pattern;
    b = bank->playing_buffer;
    if (step == 8)
        bank->prepare_req[p] = 1;
    return &bank->pattern[p][b].step[step & (DARKGEN_STEPS - 1)];
}

/* Main-loop only. The buffer being played is never the one being evolved:
 * publish is one byte, and takes effect for audio only at the next step zero. */
void darkgen_bank_service(darkgen_bank_t *bank)
{
    int p;
    if (!bank)
        return;
    for (p = 0; p < NPAT; ++p) {
        uint8_t next;
        if (!bank->prepare_req[p])
            continue;
        bank->prepare_req[p] = 0;
        next = (uint8_t)(bank->active[p] ^ 1u);
        bank->pattern[p][next] = bank->pattern[p][bank->active[p]];
        darkgen_evolve(&bank->cfg[p], &bank->pattern[p][next], 0);
        bank->active[p] = next;
    }
}
