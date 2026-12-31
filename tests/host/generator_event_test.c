/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdint.h>
#include "generator_event.h"
int main(void)
{
    generator_event_queue_t q;
    generator_event_t in, out;
    uint32_t i;
    generator_event_init(&q);
    assert(!generator_event_peek(&q, &out));
    assert(!generator_event_pop(&q, &out));
    assert(generator_event_frames_until(&q, 100u, 64u) == 64u);
    for (i = 0; i < GENERATOR_EVENT_CAPACITY; i++) {
        in.frame = 100u + i * 24u; in.type = GENERATOR_BASS_ON;
        in.part = (uint8_t)(i & 1u); in.voice = 0; in.note = (uint8_t)(36u + i);
        in.velocity = 100; in.flags = GENERATOR_ACCENT | GENERATOR_SLIDE;
        in.reserved[0] = in.reserved[1] = 0;
        assert(generator_event_push(&q, &in));
    }
    assert(!generator_event_push(&q, &in));
    assert(generator_event_dropped(&q) == 1u);
    assert(generator_event_peek(&q, &out) && out.frame == 100u && out.note == 36u);
    assert(generator_event_peek(&q, &out) && out.frame == 100u);
    assert(generator_event_frames_until(&q, 90u, 64u) == 10u);
    assert(generator_event_frames_until(&q, 100u, 64u) == 0u);
    assert(generator_event_frames_until(&q, 110u, 64u) == 0u);
    assert(generator_event_frames_until(&q, 110u, 8u) == 8u);
    for (i = 0; i < GENERATOR_EVENT_CAPACITY; i++) {
        assert(generator_event_pop(&q, &out));
        assert(out.frame == 100u + i * 24u && out.note == 36u + i);
    }
    assert(!generator_event_pop(&q, &out));
    in.frame = 0xFFFFFFF0u; in.type = GENERATOR_DRUM_HIT; in.part = 1;
    in.voice = 7; in.note = 0; in.velocity = 127; in.flags = 0;
    assert(generator_event_push(&q, &in));
    assert(generator_event_frames_until(&q, 0xFFFFFFE0u, 32u) == 16u);
    assert(generator_event_frames_until(&q, 0xFFFFFFF0u, 32u) == 0u);
    assert(generator_event_frames_until(&q, 0x00000008u, 32u) == 0u);
    assert(generator_event_pop(&q, &out) && out.frame == 0xFFFFFFF0u && out.voice == 7u);
    assert(generator_event_dropped(&q) == 1u);
    return 0;
}
