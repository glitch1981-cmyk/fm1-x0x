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
    bank->playing_pattern = 0xFFu; /* no audio buffer is latched until the first step zero */
    bank->playing_buffer = 0;
}

void darkgen_bank_stop(darkgen_bank_t *bank)
{
    if (bank)
        bank->playing_pattern = 0xFFu; /* stopped transport releases the bar-latched buffer */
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
    /* Continue can resume on a nonzero step after Stop released the old latch. */
    if (step == 0 || bank->playing_pattern >= NPAT) {
        bank->playing_pattern = pattern;
        bank->playing_buffer = bank->active[pattern];
    }
    p = bank->playing_pattern;
    b = bank->playing_buffer;
    if (step == 8 && !bank->prepare_req[p])
        bank->prepare_req[p] = 1;
    return &bank->pattern[p][b].step[step & (DARKGEN_STEPS - 1)];
}

/* Main-loop only: config changes request a full rebuild; step-8 requests evolve. */
void darkgen_bank_configure(darkgen_bank_t *bank, uint8_t pattern, const darkgen_cfg_t *cfg)
{
    if (!bank || !cfg || pattern >= NPAT)
        return;
    bank->cfg[pattern] = *cfg;
    bank->prepare_req[pattern] = 2u;
}

/* The buffer being played is never the one being prepared. Publish is one byte,
 * and takes effect for audio only at the next step zero. */
void darkgen_bank_service(darkgen_bank_t *bank)
{
    int p;
    if (!bank)
        return;
    for (p = 0; p < NPAT; ++p) {
        uint8_t next, request;
        request = bank->prepare_req[p];
        if (!request)
            continue;
        /* With two buffers, a mid-bar publish can make the old, bar-latched
         * buffer the inactive one. Do not overwrite it until step zero has
         * latched the newly active buffer for the next bar. Keep the request
         * pending; the main loop will service it after that boundary. */
        if (bank->playing_pattern == (uint8_t)p &&
            bank->playing_buffer != bank->active[p])
            continue;
        bank->prepare_req[p] = 0;
        next = (uint8_t)(bank->active[p] ^ 1u);
        if (request == 2u)
            darkgen_generate(&bank->cfg[p], &bank->pattern[p][next], 0, 0);
        else {
            bank->pattern[p][next] = bank->pattern[p][bank->active[p]];
            darkgen_evolve(&bank->cfg[p], &bank->pattern[p][next], 0);
        }
        bank->active[p] = next;
    }
}
