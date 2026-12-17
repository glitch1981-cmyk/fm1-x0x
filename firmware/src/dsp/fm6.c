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

static int32_t fm6_clamp(int32_t value, int32_t lo, int32_t hi)
{
    return value < lo ? lo : value > hi ? hi : value;
}

static void fm6_build_effective_patch(fm6_t *fm)
{
    const uint8_t *base = fm->patch;
    uint32_t alg, carriers, k, j;
    int32_t meg;
    fm6_bytes_copy(fm->effective_patch, base, FM6_FP_SIZE);
    alg = fm->edit[0] >= 1 && fm->edit[0] <= 32
        ? (uint32_t)fm->edit[0] - 1u : base[FM6_FP_ALG] & 31u;
    fm->effective_alg = (uint8_t)alg;
    fm->effective_fb = (uint8_t)fm6_clamp((int32_t)base[FM6_FP_FB] + fm->edit[1], 0, 7);
    carriers = fm6_voice_carriers(alg);
    meg = fm6_clamp(fm->edit[4], -64, 63) * 40 / 64;
    for (k = 0; k < 6u; ++k) {
        uint32_t ki = 5u - k;
        uint8_t *op = fm->effective_patch + ki * FM6_FP_OP;
        if ((carriers >> ki) & 1u)
            continue;
        if (!op[FM6_FP_MODE])
            op[FM6_FP_FC] = (uint8_t)fm6_clamp((int32_t)op[FM6_FP_FC] + fm->edit[3], 0, 31);
        for (j = 0; j < 4u; ++j)
            op[FM6_FP_R1 + j] = (uint8_t)fm6_clamp((int32_t)op[FM6_FP_R1 + j] - meg, 0, 99);
        op[FM6_FP_KVS] = (uint8_t)fm6_clamp((int32_t)op[FM6_FP_KVS] + fm->edit[5], 0, 7);
    }
}

static void fm6_build_detune(const fm6_t *fm, int32_t dt[6])
{
    static const int8_t spread[6] = {0, 1, -1, 2, -2, 3};
    uint32_t carriers = fm6_voice_carriers(fm->effective_alg), k, n = 0;
    int32_t step = fm->edit[6] * (12 * 13981) / 127;
    for (k = 0; k < 6u; ++k) {
        uint32_t ki = 5u - k;
        dt[ki] = ((carriers >> ki) & 1u) ? (int32_t)spread[n++] * step : 0;
    }
}

static void fm6_sync_patch(fm6_t *fm)
{
    uint8_t published = fm->patch_pub & 1u;
    if (published == fm->patch_seen && !fm->edit_dirty)
        return;
    if (published != fm->patch_seen) {
        fm6_bytes_copy(fm->patch, fm->patch_buf[published], FM6_FP_SIZE);
        fm->patch_seen = published;
    }
    fm->edit_dirty = 0;
    fm6_build_effective_patch(fm);
    /* Preserve the running LFO phase while applying the new rate/delay/wave. */
    fm6_part_clock_init(&fm->clock, fm->effective_patch, FM6_LFO_DELTA,
                        FM6_LFO_UNIT, SINE);
}

static void fm6_begin_voice_frame(fm6_t *fm, fm6_voice_slot_t *slot)
{
    int32_t dt[6], pitch_lfo = 0, timbre_lfo = 0;
    if (fm->mod_lfo.enabled) {
        int32_t offset = (int32_t)(((int64_t)fm->mod_lfo_value *
                                    (1 << 24)) / 32767);
        if (fm->mod_lfo.destination == X0X_LFO_PITCH)
            pitch_lfo = offset;
        else
            timbre_lfo = offset;
    }
    fm6_build_detune(fm, dt);
    fm6_voice_frame_begin(&slot->voice, &slot->frame, fm->effective_patch,
                          fm->clock.value, fm->clock.delay,
                          fm6_note_logfreq((int32_t)slot->pitch * 16, 0),
                          fm->effective_alg, dt, fm->edit[2] * 24 * 65536,
                          pitch_lfo, timbre_lfo, &FM6_TABLES);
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
    fm->edit_dirty = 0;
    fm6_build_effective_patch(fm);
    fm6_part_clock_init(&fm->clock, fm->effective_patch, FM6_LFO_DELTA,
                        FM6_LFO_UNIT, SINE);
    x0x_lfo_init(&fm->mod_lfo, 64u, 0u, X0X_LFO_SINE,
                 X0X_LFO_PITCH, 0u);
    fm->mod_lfo_value = x0x_lfo_value(&fm->mod_lfo);
    for (i = 0; i < FM6_POLYPHONY; ++i)
        fm->voice[i].note = 0xffu;
}

void fm6_edit_set(fm6_t *fm, uint32_t index, int32_t value)
{
    static const int16_t lo[7] = {0, -7, -64, -16, -64, -7, 0};
    static const int16_t hi[7] = {32, 7, 63, 16, 63, 7, 127};
    if (index >= 7u)
        return;
    fm->edit[index] = (int8_t)fm6_clamp(value, lo[index], hi[index]);
    fm->edit_dirty = 1;
}

void fm6_mod_lfo_set(fm6_t *fm, uint8_t rate, uint8_t depth,
                     uint8_t waveform, uint8_t destination, uint8_t enabled)
{
    x0x_lfo_config(&fm->mod_lfo, rate, depth, waveform, destination, enabled);
    fm->mod_lfo_value = x0x_lfo_value(&fm->mod_lfo);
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
                if (!slot || (int16_t)(candidate->age - slot->age) < 0)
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
    pitch = (int32_t)note + fm->effective_patch[FM6_FP_TRNSP] - 24;
    pitch = pitch < 0 ? 0 : pitch > 127 ? 127 : pitch;
    fm6_voice_init(&slot->voice, fm->effective_patch, pitch, velocity,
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
        fm6_voice_key(&slot->voice, fm->effective_patch, 0, FM6_PENV_UNIT);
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
        fm6_voice_key(&slot->voice, fm->effective_patch, 0, FM6_PENV_UNIT);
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
                    fm6_voice_done(&slot->voice, fm->effective_patch,
                                   fm->effective_alg)) {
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
                fm->effective_alg, fm6_voice_fb_shift(fm->effective_fb),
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
                fm6_voice_done(&slot->voice, fm->effective_patch,
                               fm->effective_alg))
                slot->live = 0;
        }
        {
            uint32_t part_remaining = fm6_part_clock_remaining(&fm->clock);
            x0x_lfo_advance(&fm->mod_lfo, span);
            fm6_part_clock_advance(&fm->clock, span, SINE);
            if (span == part_remaining)
                fm->mod_lfo_value = x0x_lfo_value(&fm->mod_lfo);
        }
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

