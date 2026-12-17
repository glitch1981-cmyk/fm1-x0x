/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef X0X_FM6_H
#define X0X_FM6_H

#include <stdint.h>
#include "fm6_part_clock.h"
#include "fm6_voice_frame.h"
#include "lfo.h"

#define FM6_POLYPHONY 6u

typedef struct {
    fm6_voice_t voice;
    fm6_voice_frame_t frame;
    uint16_t age; /* wrap-safe: only six live voices are compared */
    uint8_t note;
    uint8_t pitch;
    uint8_t velocity;
    uint8_t held;
    uint8_t live;
    uint16_t amp_gain;  /* Felucca voice amp ramp, 0..23999 */
    uint8_t amp_left;   /* samples remaining in the 32-sample attack ramp */
    uint8_t rsv;
} fm6_voice_slot_t;

typedef struct {
    /* Main-loop patch publication; EDIT writes arrive through the audio ISR queue. */
    uint8_t patch_buf[2][FM6_FP_SIZE];
    uint8_t patch[FM6_FP_SIZE];
    volatile uint8_t patch_pub;
    uint8_t patch_seen;
    int8_t edit[7];
    uint8_t edit_dirty;
    uint8_t effective_patch[FM6_FP_SIZE];
    uint8_t effective_alg;
    uint8_t effective_fb;
    fm6_part_clock_t clock;
    x0x_lfo_t mod_lfo;
    int32_t mod_lfo_value;
    fm6_voice_slot_t voice[FM6_POLYPHONY];
    uint16_t age;
} fm6_t;

void fm6_init(fm6_t *fm);
void fm6_patch_set(fm6_t *fm, const uint8_t patch[FM6_FP_SIZE]);
void fm6_edit_set(fm6_t *fm, uint32_t index, int32_t value);
void fm6_mod_lfo_set(fm6_t *fm, uint8_t rate, uint8_t depth,
                     uint8_t waveform, uint8_t destination, uint8_t enabled);
int fm6_patch_factory(fm6_t *fm, uint32_t index);
void fm6_patch_copy(const fm6_t *fm, uint8_t patch[FM6_FP_SIZE]);
void fm6_default_patch_copy(uint8_t patch[FM6_FP_SIZE]);
int fm6_factory_patch_copy(uint32_t index, uint8_t patch[FM6_FP_SIZE]);
void fm6_note_on(fm6_t *fm, uint8_t note, uint8_t velocity);
void fm6_note_off(fm6_t *fm, uint8_t note);
void fm6_all_notes_off(fm6_t *fm);
void fm6_render(fm6_t *fm, float *mono, uint32_t samples);

#endif
