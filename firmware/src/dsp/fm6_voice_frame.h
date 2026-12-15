/* SPDX-License-Identifier: GPL-3.0-only
 * Per-voice 32-sample FM6 control-frame adapter for arbitrary X0X spans.
 *
 * The voice envelope/pitch control is advanced once at frame_begin(). Calls
 * to render() may then consume any consecutive subrange of that frame.
 */
#ifndef X0X_FM6_VOICE_FRAME_H
#define X0X_FM6_VOICE_FRAME_H

#include <stdint.h>
#include "fm6_voice.h"

typedef struct {
    fm6_span_operator_t op[6];
    uint8_t pos;
    uint8_t active;
    uint8_t rsv[2];
} fm6_voice_frame_t;

/* Start/restart only this voice's control frame. This is also the entry point
 * for a sample-accurate note-on or note-off occurring inside another frame. */
static inline void fm6_voice_frame_begin(fm6_voice_t *voice,
                                         fm6_voice_frame_t *frame,
                                         const uint8_t *patch,
                                         int32_t lfo_value,
                                         int32_t lfo_delay,
                                         int32_t logfreq,
                                         uint32_t alg,
                                         const int32_t dt[6],
                                         int32_t modlvl,
                                         const fm6_voice_tables_t *tables)
{
    uint32_t k;
    fm6_voice_prepare(voice, patch, lfo_value, lfo_delay, logfreq,
                      alg, dt, modlvl, tables);
    for (k = 0; k < 6u; ++k) {
        fm6_voice_operator_t *src = &voice->op[k];
        fm6_span_operator_t *dst = &frame->op[k];
        dst->phase = src->phase;
        dst->freq = src->freq;
        dst->gain_start = src->gain_out;
        dst->gain_target = fm6_exp2(src->level_in - (14 << 24),
                                    tables->exp2);
    }
    frame->pos = 0;
    frame->active = 1;
}

/* Render at most the remaining samples in this voice's current 32-sample
 * control frame. out must address count writable Q24 samples. The caller
 * owns output clearing/mixing and the part-level LFO clock. Returns samples
 * consumed; zero means the frame is inactive or count is zero. */
static inline uint32_t fm6_voice_frame_render(fm6_voice_t *voice,
                                               fm6_voice_frame_t *frame,
                                               uint32_t alg,
                                               int32_t fb_shift,
                                               int32_t *out,
                                               uint32_t count,
                                               const int16_t *sine)
{
    uint32_t remaining, rendered, k;
    if (!frame->active || !count)
        return 0;
    remaining = FM6_SPAN_FRAME - frame->pos;
    rendered = count < remaining ? count : remaining;
    (void)fm6_span_core_run(out, frame->op, alg, voice->fb, fb_shift,
                            frame->pos, rendered, sine);
    frame->pos = (uint8_t)(frame->pos + rendered);
    if (frame->pos == FM6_SPAN_FRAME) {
        for (k = 0; k < 6u; ++k) {
            voice->op[k].phase = (int32_t)((uint32_t)frame->op[k].phase +
                ((uint32_t)frame->op[k].freq << FM6_SPAN_SHIFT));
            voice->op[k].gain_out = frame->op[k].gain_target;
        }
        frame->active = 0;
    }
    return rendered;
}

#endif
