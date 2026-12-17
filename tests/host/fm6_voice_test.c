/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "fm6_voice.h"

static void test_voice_init_and_frame_targets(void)
{
    uint8_t patch[FM6_FP_SIZE] = {0};
    uint32_t exp2[1025] = {0};
    uint16_t detune[128] = {0};
    int32_t fine[100] = {0};
    fm6_voice_tables_t tables;
    fm6_voice_t voice;
    int32_t dt[6] = {0};
    unsigned k;

    memset(&tables, 0, sizeof(tables));
    memset(&voice, 0, sizeof(voice));
    tables.exp2 = exp2;
    tables.detune = detune;
    tables.fine = fine;
    tables.freq_rate_scale = 24932282u;
    tables.penv_unit = 1000u;
    tables.ams_c0 = 204682035;
    tables.ams_k = 400000;

    /* One simple all-carrier patch: every operator has a valid four-stage envelope. */
    for (k = 0; k < 6; ++k) {
        uint8_t *op = patch + k * FM6_FP_OP;
        op[0] = op[1] = op[2] = op[3] = 99;
        op[4] = 99;
        op[5] = 80;
        op[6] = 60;
        op[7] = 0;
        op[FM6_FP_OL] = 80;
        op[FM6_FP_FC] = 1;
        op[FM6_FP_DET] = 7;
    }
    patch[FM6_FP_PR1] = patch[FM6_FP_PR1 + 1] =
        patch[FM6_FP_PR1 + 2] = patch[FM6_FP_PR1 + 3] = 99;
    patch[FM6_FP_PL1] = patch[FM6_FP_PL1 + 1] =
        patch[FM6_FP_PL1 + 2] = patch[FM6_FP_PL1 + 3] = 50;

    fm6_voice_init(&voice, patch, 60, 100, 1, &tables);
    assert(voice.live == 1);
    assert(voice.down == 1);
    assert(voice.fixed == 0);
    for (k = 0; k < 6; ++k) {
        assert(voice.env[k].ix == 0);
        assert(voice.op[k].phase == 0);
        assert(voice.op[k].gain_out == 0);
    }

    fm6_voice_prepare(&voice, patch, 1 << 23, 1 << 24,
                      fm6_note_logfreq(60 * 16, 0), 31u, dt, 0, 0, 0, &tables);
    for (k = 0; k < 6; ++k) {
        assert(voice.op[k].freq > 0);
        assert(voice.op[k].level_in >= 0);
        assert(voice.op[k].level_in <= (17 << 24));
    }
}

static void test_voice_key_and_feedback_shift(void)
{
    uint8_t patch[FM6_FP_SIZE] = {0};
    fm6_voice_t voice;
    unsigned k;
    memset(&voice, 0, sizeof(voice));
    for (k = 0; k < 6; ++k) {
        uint8_t *op = patch + k * FM6_FP_OP;
        op[0] = op[1] = op[2] = op[3] = 99;
        op[4] = op[5] = op[6] = op[7] = 0;
        fm6_env_init(&voice.env[k], op, op + FM6_FP_L1, 0, 0);
    }
    fm6_penv_init(&voice.penv, patch + FM6_FP_PR1,
                  patch + FM6_FP_PL1, 1000u);
    voice.down = 1;
    fm6_voice_key(&voice, patch, 0, 1000u);
    assert(voice.down == 0);
    for (k = 0; k < 6; ++k)
        assert(voice.env[k].down == 0);
    assert(voice.penv.down == 0);
    assert(fm6_voice_fb_shift(0) == 16);
    assert(fm6_voice_fb_shift(1) == 7);
    assert(fm6_voice_fb_shift(7) == 1);
}

int main(void)
{
    test_voice_init_and_frame_targets();
    test_voice_key_and_feedback_shift();
    puts("FM6 per-voice initialization, control targets and key transitions: ok");
    return 0;
}
