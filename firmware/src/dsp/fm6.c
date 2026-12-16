/* SPDX-License-Identifier: GPL-3.0-only
 * FM6 six-voice part adapter. Synthesis/control primitives are derived from
 * the Apache-2.0 msfa/Dexed C core in hugelton/Felucca; see their headers.
 */
#include "fm6.h"
#include "fm6_tables.h"
#include "fm6_patches.h"
/* Avoid unavailable target libc string headers/routines in the DSP unity unit. */
static void fm6_bytes_zero(void *dst, uint32_t size)
{
    uint8_t *d = (uint8_t *)dst;
    uint32_t i;
    for (i = 0; i < size; ++i)
        d[i] = 0;
}

static void fm6_bytes_copy(void *dst, const void *src, uint32_t size)
{
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    uint32_t i;
    for (i = 0; i < size; ++i)
        d[i] = s[i];
}

static const fm6_voice_tables_t FM6_TABLES = {
    FM6_EXP2, FM6_DETUNE, FM6_FINE,
    FM6_FREQ_R, FM6_PENV_UNIT, FM6_AMS_C0, FM6_AMS_K
};
static const int32_t FM6_ZERO_DT[6] = {0, 0, 0, 0, 0, 0};
/* The upstream voice mixer multiplies Q24 operator output by a 0..23999
 * amplitude ramp, then shifts by 26. Keep that ramp per voice in FM6 units. */
static const float FM6_OUTPUT_SCALE = 1.0f / (67108864.0f * 32768.0f);
#define FM6_AMP_FULL 23999u
#define FM6_AMP_STEP 749u
#define FM6_AMP_SAMPLES 32u

static const uint8_t FM6_OP_MAX[21] = {
    99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99,
    3, 3, 7, 3, 7, 99, 1, 31, 99, 14
};
static const uint8_t FM6_VOICE_MAX[19] = {
    99, 99, 99, 99, 99, 99, 99, 99, 31, 7, 1, 99, 99, 99, 99, 1, 5, 7, 48
};

static void fm6_sanitize(uint8_t *patch)
{
    uint32_t i;
    for (i = 0; i < FM6_FP_SIZE; ++i) {
        if (i >= FM6_FP_NAME) {
            if (patch[i] < 32u || patch[i] > 126u)
                patch[i] = ' ';
        } else if (i < 126u) {
            uint8_t max = FM6_OP_MAX[i % FM6_FP_OP];
            if (patch[i] > max)
                patch[i] = max;
        } else {
            uint8_t max = FM6_VOICE_MAX[i - 126u];
            if (patch[i] > max)
                patch[i] = max;
        }
    }
}

static void fm6_sync_patch(fm6_t *fm)
{
    uint8_t published = fm->patch_pub & 1u;
    if (published == fm->patch_seen)
        return;
    fm6_bytes_copy(fm->patch, fm->patch_buf[published], FM6_FP_SIZE);
    fm->patch_seen = published;
    /* Preserve the running LFO phase while applying the new rate/delay/wave. */
    fm6_part_clock_init(&fm->clock, fm->patch, FM6_LFO_DELTA,
                        FM6_LFO_UNIT, SINE);
}

static void fm6_begin_voice_frame(fm6_t *fm, fm6_voice_slot_t *slot)
{
    fm6_voice_frame_begin(&slot->voice, &slot->frame, fm->patch,
                          fm->clock.value, fm->clock.delay,
                          fm6_note_logfreq((int32_t)slot->pitch * 16, 0),
                          fm->patch[FM6_FP_ALG], FM6_ZERO_DT, 0,
                          &FM6_TABLES);
}

void fm6_init(fm6_t *fm)
{
    uint32_t i;
    fm6_bytes_zero(fm, sizeof(*fm));
    fm6_bytes_copy(fm->patch, FM6_INIT_VOICE, FM6_FP_SIZE);
    fm6_bytes_copy(fm->patch_buf[0], FM6_INIT_VOICE, FM6_FP_SIZE);
    fm6_bytes_copy(fm->patch_buf[1], FM6_INIT_VOICE, FM6_FP_SIZE);
    fm->patch_pub = 0;
    fm->patch_seen = 0;
    fm6_part_clock_init(&fm->clock, fm->patch, FM6_LFO_DELTA,
                        FM6_LFO_UNIT, SINE);
    for (i = 0; i < FM6_POLYPHONY; ++i)
        fm->voice[i].note = 0xffu;
}

void fm6_patch_set(fm6_t *fm, const uint8_t patch[FM6_FP_SIZE])
{
    uint8_t next = (uint8_t)((fm->patch_pub ^ 1u) & 1u);
    fm6_bytes_copy(fm->patch_buf[next], patch, FM6_FP_SIZE);
    fm6_sanitize(fm->patch_buf[next]);
    __asm__ volatile("" ::: "memory");
    fm->patch_pub = next;
}

int fm6_patch_factory(fm6_t *fm, uint32_t index)
{
    if (index >= FM6_NFACTORY)
        return 0;
    fm6_patch_set(fm, FM6_FACTORY_VOICE[index]);
    return 1;
}

void fm6_patch_copy(const fm6_t *fm, uint8_t patch[FM6_FP_SIZE])
{
    uint8_t published = fm->patch_pub & 1u;
    fm6_bytes_copy(patch, fm->patch_buf[published], FM6_FP_SIZE);
}

void fm6_note_on(fm6_t *fm, uint8_t note, uint8_t velocity)
{
    fm6_voice_slot_t *slot = 0;
    uint32_t i;
    int32_t pitch;
    int was_live;
    fm6_sync_patch(fm);
    if (!velocity) {
        fm6_note_off(fm, note);
        return;
    }

    /* Felucca reuses an already-active voice for the same note before
     * allocating a free slot or stealing the oldest voice. */
    for (i = 0; i < FM6_POLYPHONY; ++i) {
        if (fm->voice[i].live && fm->voice[i].note == note) {
            slot = &fm->voice[i];
            break;
        }
    }
    if (!slot) {
        for (i = 0; i < FM6_POLYPHONY; ++i) {
            if (!fm->voice[i].live) {
                slot = &fm->voice[i];
                break;
            }
        }
    }
    if (!slot) {
        /* Match Felucca's victim order: oldest released voice first; if all
         * are held, protect the lowest held note (the bass) and steal the
         * oldest of the remaining held voices. */
        for (i = 0; i < FM6_POLYPHONY; ++i) {
            fm6_voice_slot_t *candidate = &fm->voice[i];
            if (!candidate->live || candidate->held)
                continue;
            if (!slot || (int16_t)(candidate->age - slot->age) < 0)
                slot = candidate;
        }
        if (!slot) {
            int lowest = -1;
            for (i = 0; i < FM6_POLYPHONY; ++i) {
                fm6_voice_slot_t *candidate = &fm->voice[i];
                if (candidate->live && candidate->held &&
                    (lowest < 0 || candidate->note < fm->voice[lowest].note))
                    lowest = (int)i;
            }
            for (i = 0; i < FM6_POLYPHONY; ++i) {
                fm6_voice_slot_t *candidate = &fm->voice[i];
                if (!candidate->live || !candidate->held || (int)i == lowest)
                    continue;
                if (!slot || (int32_t)(candidate->age - slot->age) < 0)
                    slot = candidate;
            }
        }
        if (!slot) {
            slot = &fm->voice[0];
            for (i = 1; i < FM6_POLYPHONY; ++i)
                if ((int16_t)(fm->voice[i].age - slot->age) < 0)
                    slot = &fm->voice[i];
        }
    }

    was_live = slot->live != 0;
    /* Commit samples before the event. A sounding voice is retriggered in
     * place: Felucca preserves oscillator/feedback/DC state and amp0. */
    fm6_voice_frame_cut(&slot->voice, &slot->frame);
    pitch = (int32_t)note + fm->patch[FM6_FP_TRNSP] - 24;
    pitch = pitch < 0 ? 0 : pitch > 127 ? 127 : pitch;
    fm6_voice_init(&slot->voice, fm->patch, pitch, velocity,
                   was_live ? 0 : 1, &FM6_TABLES);
    slot->note = note;
    slot->pitch = (uint8_t)pitch;
    slot->velocity = velocity;
    slot->held = 1;
    slot->live = 1;
    /* A fresh voice starts at zero and follows Felucca's 32-sample ramp.
     * A retrigger/steal keeps the current amp0 trajectory instead of clicking. */
    if (!was_live) {
        slot->amp_gain = 0;
        slot->amp_left = FM6_AMP_SAMPLES;
    }
    slot->age = ++fm->age;

    /* Felucca's LFO key sync is part-wide; unaffected voices keep their own
     * frame cursor and use this refreshed value at their next frame start. */
    fm6_part_clock_key(&fm->clock, SINE);
    fm6_begin_voice_frame(fm, slot);
}

void fm6_note_off(fm6_t *fm, uint8_t note)
{
    uint32_t i;
    fm6_sync_patch(fm);
    for (i = 0; i < FM6_POLYPHONY; ++i) {
        fm6_voice_slot_t *slot = &fm->voice[i];
        if (!slot->live || !slot->held || slot->note != note)
            continue;
        fm6_voice_key(&slot->voice, fm->patch, 0, FM6_PENV_UNIT);
        slot->held = 0;
        fm6_begin_voice_frame(fm, slot);
    }
}

void fm6_all_notes_off(fm6_t *fm)
{
    uint32_t i;
    fm6_sync_patch(fm);
    for (i = 0; i < FM6_POLYPHONY; ++i) {
        fm6_voice_slot_t *slot = &fm->voice[i];
        if (!slot->live || !slot->held)
            continue;
        fm6_voice_key(&slot->voice, fm->patch, 0, FM6_PENV_UNIT);
        slot->held = 0;
        fm6_begin_voice_frame(fm, slot);
    }
}

void fm6_render(fm6_t *fm, float *mono, uint32_t samples)
{
    uint32_t done = 0, i;
    int32_t scratch[FM6_SPAN_FRAME];
    fm6_sync_patch(fm);
    for (i = 0; i < samples; ++i)
        mono[i] = 0.0f;

    while (done < samples) {
        uint32_t span = samples - done;
        for (i = 0; i < FM6_POLYPHONY; ++i) {
            fm6_voice_slot_t *slot = &fm->voice[i];
            if (!slot->live)
                continue;
            if (!slot->frame.active) {
                if (!slot->held &&
                    fm6_voice_done(&slot->voice, fm->patch,
                                   fm->patch[FM6_FP_ALG])) {
                    slot->live = 0;
                    continue;
                }
                fm6_begin_voice_frame(fm, slot);
            }
        }

        if (span > fm6_part_clock_remaining(&fm->clock))
            span = fm6_part_clock_remaining(&fm->clock);
        for (i = 0; i < FM6_POLYPHONY; ++i) {
            fm6_voice_slot_t *slot = &fm->voice[i];
            uint32_t remain;
            if (!slot->live || !slot->frame.active)
                continue;
            remain = FM6_SPAN_FRAME - slot->frame.pos;
            if (span > remain)
                span = remain;
        }
        if (!span)
            break; /* defensive: the scheduler must never hand us a zero span */

        for (i = 0; i < FM6_POLYPHONY; ++i) {
            fm6_voice_slot_t *slot = &fm->voice[i];
            uint32_t j, rendered;
            if (!slot->live || !slot->frame.active)
                continue;
            for (j = 0; j < span; ++j)
                scratch[j] = 0;
            rendered = fm6_voice_frame_render(&slot->voice, &slot->frame,
                fm->patch[FM6_FP_ALG], fm6_voice_fb_shift(fm->patch[FM6_FP_FB]),
                scratch, span, SINE);
            for (j = 0; j < rendered; ++j) {
                int32_t x = scratch[j] - slot->voice.dc;
                slot->voice.dc += x >> 10;
                if (slot->amp_left) {
                    slot->amp_gain = (uint16_t)(slot->amp_gain + FM6_AMP_STEP);
                    --slot->amp_left;
                } else if (slot->amp_gain < FM6_AMP_FULL) {
                    /* The next upstream control block starts at full amp0. */
                    slot->amp_gain = FM6_AMP_FULL;
                }
                mono[done + j] += (float)x * (float)slot->amp_gain * FM6_OUTPUT_SCALE;
            }
            if (!slot->held && !slot->frame.active &&
                fm6_voice_done(&slot->voice, fm->patch,
                               fm->patch[FM6_FP_ALG]))
                slot->live = 0;
        }
        fm6_part_clock_advance(&fm->clock, span, SINE);
        done += span;
    }
}

void fm6_default_patch_copy(uint8_t patch[FM6_FP_SIZE])
{
    fm6_bytes_copy(patch, FM6_INIT_VOICE, FM6_FP_SIZE);
}

int fm6_factory_patch_copy(uint32_t index, uint8_t patch[FM6_FP_SIZE])
{
    if (index >= FM6_NFACTORY)
        return 0;
    fm6_bytes_copy(patch, FM6_FACTORY_VOICE[index], FM6_FP_SIZE);
    return 1;
}

