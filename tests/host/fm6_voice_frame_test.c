/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "fm6_voice_frame.h"

static int16_t sine[1025];

int main(void)
{
    uint8_t patch[FM6_FP_SIZE] = {0};
    uint32_t exp2[1025] = {0};
    uint16_t detune[128] = {0};
    int32_t fine[100] = {0};
    int32_t dt[6] = {0};
    fm6_voice_tables_t tables;
    fm6_voice_t voice;
    fm6_voice_frame_t frame;
    int32_t out[32] = {0};
    int32_t expected_phase[6], expected_gain[6];
    unsigned k;

    memset(&tables, 0, sizeof(tables));
    memset(&voice, 0, sizeof(voice));
    memset(&frame, 0, sizeof(frame));
    tables.exp2 = exp2;
    tables.detune = detune;
    tables.fine = fine;
    tables.freq_rate_scale = 24932282u;
    tables.penv_unit = 1000u;
    tables.ams_c0 = 204682035;
    tables.ams_k = 400000;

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
    fm6_voice_frame_begin(&voice, &frame, patch, 1 << 23, 1 << 24,
                          fm6_note_logfreq(60 * 16, 0), 31u, dt, 0, 0, 0, &tables);
    assert(frame.active == 1);
    assert(frame.pos == 0);
    for (k = 0; k < 6; ++k) {
        expected_phase[k] = (int32_t)((uint32_t)frame.op[k].phase +
                                      (uint32_t)frame.op[k].freq * 13u);
        expected_gain[k] = fm6_span_gain_seek(
            frame.op[k].gain_start,
            fm6_span_gain_delta(frame.op[k].gain_start,
                                frame.op[k].gain_target), 13u);
    }

    assert(fm6_voice_frame_render(&voice, &frame, 31u, 16, out, 13u, sine) == 13u);
    assert(frame.pos == 13u);
    fm6_voice_frame_cut(&voice, &frame);
    assert(frame.active == 0);
    for (k = 0; k < 6; ++k) {
        assert(voice.op[k].phase == expected_phase[k]);
        assert(voice.op[k].gain_out == expected_gain[k]);
    }

    fm6_voice_frame_begin(&voice, &frame, patch, 1 << 23, 1 << 24,
                          fm6_note_logfreq(60 * 16, 0), 31u, dt, 0, 0, 0, &tables);
    for (k = 0; k < 6; ++k) {
        assert(frame.op[k].phase == expected_phase[k]);
        assert(frame.op[k].gain_start == expected_gain[k]);
    }
    assert(fm6_voice_frame_render(&voice, &frame, 31u, 16, out, 19u, sine) == 19u);
    assert(frame.active == 1);
    assert(frame.pos == 19u);
    assert(fm6_voice_frame_render(&voice, &frame, 31u, 16, out, 13u, sine) == 13u);
    assert(frame.active == 0);
    assert(frame.pos == 32u);
    for (k = 0; k < 6; ++k) {
        assert(voice.op[k].phase == (int32_t)((uint32_t)frame.op[k].phase +
               ((uint32_t)frame.op[k].freq << FM6_SPAN_SHIFT)));
        assert(voice.op[k].gain_out == frame.op[k].gain_target);
    }

    puts("FM6 per-voice arbitrary spans and mid-frame event cut: ok");
    return 0;
}
