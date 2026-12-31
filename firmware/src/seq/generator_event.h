/* SPDX-License-Identifier: GPL-3.0-only */
/* Bounded SPSC event hand-off from the generator/control context to audio render. */
#pragma once
#include <stdint.h>

#define GENERATOR_EVENT_CAPACITY 32u

enum {
    GENERATOR_DRUM_HIT,
    GENERATOR_BASS_ON,
    GENERATOR_BASS_OFF
};
enum {
    GENERATOR_ACCENT = 1u,
    GENERATOR_SLIDE = 2u
};

/* frame is an absolute 32-bit audio-frame deadline; wrap is natural.
 * Events must be pushed in nondecreasing frame order by the single producer. */
typedef struct {
    uint32_t frame;
    uint8_t type;
    uint8_t part;       /* drum: 0=909, 1=808; bass: 0=303 A, 1=303 B */
    uint8_t voice;      /* drum voice 0..10; ignored for bass */
    uint8_t note;       /* bass MIDI note; ignored for drums */
    uint8_t velocity;   /* 0..127 */
    uint8_t flags;      /* GENERATOR_ACCENT / GENERATOR_SLIDE */
    uint8_t reserved[2];
} generator_event_t;

/* Exactly one producer (generator/control context), one consumer (audio ISR).
 * A full queue rejects the newest event and increments dropped; existing events
 * are never overwritten. Init/reset is only valid while producer and consumer stop. */
typedef struct {
    generator_event_t event[GENERATOR_EVENT_CAPACITY];
    volatile uint32_t write_seq;
    volatile uint32_t read_seq;
    volatile uint32_t dropped;
} generator_event_queue_t;

void generator_event_init(generator_event_queue_t *q);
int generator_event_push(generator_event_queue_t *q, const generator_event_t *event);
int generator_event_peek(const generator_event_queue_t *q, generator_event_t *event);
int generator_event_pop(generator_event_queue_t *q, generator_event_t *event);
uint32_t generator_event_dropped(const generator_event_queue_t *q);
