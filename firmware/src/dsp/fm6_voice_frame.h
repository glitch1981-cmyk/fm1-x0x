/* SPDX-License-Identifier: GPL-3.0-only
 * Per-voice 32-sample FM6 control-frame adapter for arbitrary X0X spans.
 *
 * The voice envelope/pitch control is advanced once at frame_begin(). Calls
 * to render() may then consume any consecutive subrange of that frame.
 */
#ifndef X0X_FM6_VOICE_FRAME_H
#define X0X_FM6_VOICE_FRAME_H

#include <stdint.h>
#ifdef FM6_SPAN_DEBUG
#include <assert.h>
#include <stdio.h>
#endif
#include "fm6_voice.h"

typedef struct {
    fm6_span_operator_t op[6];
    uint8_t pos;
    uint8_t active;
    uint8_t rsv[2];
} fm6_voice_frame_t;

/* Commit the portion already rendered before a mid-frame note event. Call
 * this before note_init/key changes so a fresh retrigger cannot erase phase
 * accumulated before the event. Feedback is already current in voice->fb. */
static inline void fm6_voice_frame_cut(fm6_voice_t *voice,
                                       fm6_voice_frame_t *frame)
{
    uint32_t k, pos;
    if (!frame->active || !frame->pos)
        return;
    pos = frame->pos;
    for (k = 0; k < 6u; ++k) {
        const fm6_span_operator_t *src = &frame->op[k];
        int32_t delta = fm6_span_gain_delta(src->gain_start,
                                             src->gain_target);
        voice->op[k].phase = (int32_t)((uint32_t)src->phase +
                                       (uint32_t)src->freq * pos);
        voice->op[k].gain_out = fm6_span_gain_seek(src->gain_start,
                                                    delta, pos);
    }
    frame->active = 0;
}

/* Start/restart only this voice's control frame. This is also the entry point
 * for a sample-accurate note-on or note-off occurring inside another frame. */
static inline void fm6_voice_frame_begin(fm6_voice_t *voice,
                                         fm6_voice_frame_t *frame,
                                         const uint8_t *patch,
                                         int32_t logfreq,
                                         uint32_t alg,
                                         const int32_t dt[6],
                                         int32_t modlvl,
                                         int32_t lfo_pitch,
                                         int32_t lfo_timbre,
                                         uint32_t lfo_amp,
                                         const fm6_voice_tables_t *tables)
{
    uint32_t k;
    fm6_voice_frame_cut(voice, frame);
    fm6_voice_prepare(voice, patch, logfreq, alg, dt, modlvl,
                      lfo_pitch, lfo_timbre, lfo_amp, tables);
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
 * owns output clearing/mixing and advances the shared LFO. Returns samples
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
#ifdef FM6_SPAN_DEBUG
    {
        const uint8_t *route = fm6_span_alg[alg & 31u];
        int32_t max_gain = 0;
        for (k = 0; k < 6u; ++k) {
            if ((route[k] & 0xc0u) == 0xc0u) {
                int32_t g = frame->op[k].gain_start > frame->op[k].gain_target
                    ? frame->op[k].gain_start : frame->op[k].gain_target;
                int32_t d = fm6_span_gain_delta(frame->op[k].gain_start,
                                                frame->op[k].gain_target);
                int32_t candidate = g + (d < 0 ? -d : d) * 2 + 2;
                if (debug_count < 12u)
                    printf(" [k%lu g=%ld t=%ld d=%ld cand=%ld]",
                           (unsigned long)k, (long)g,
                           (long)frame->op[k].gain_target,
                           (long)d, (long)candidate);
                if (candidate > max_gain)
                    max_gain = candidate;
            }
        }
        if (max_gain) {
            static uint32_t debug_count;
            if (debug_count < 12u) {
                printf("FM6_FB_DEBUG alg=%lu max=%ld fb=%ld,%ld dc=%ld",
                       (unsigned long)alg, (long)max_gain,
                       (long)voice->fb[0], (long)voice->fb[1], (long)voice->dc);
                for (k = 0; k < 6u; ++k)
                    if ((route[k] & 0xc0u) == 0xc0u)
                        printf(" k%lu=%lx:%ld/%ld",
                            (unsigned long)k, (unsigned long)route[k],
                            (long)frame->op[k].gain_start,
                            (long)frame->op[k].gain_target);
                printf("\\n");
                ++debug_count;
            }
            assert(voice->fb[0] <= max_gain && voice->fb[0] >= -max_gain);
            assert(voice->fb[1] <= max_gain && voice->fb[1] >= -max_gain);
        }
    }
#endif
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
