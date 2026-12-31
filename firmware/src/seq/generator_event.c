/* SPDX-License-Identifier: GPL-3.0-only */
/* SPSC queue: release/acquire publishes complete event records across contexts. */
#include "generator_event.h"
#define EVENT_MASK (GENERATOR_EVENT_CAPACITY - 1u)
/* The queue counters are uint32_t (unsigned int on supported targets).
 * Require GCC to report native lock-free integer atomics at compile time. */
#if !defined(__GCC_ATOMIC_INT_LOCK_FREE) || __GCC_ATOMIC_INT_LOCK_FREE != 2
#error "generator event queue requires lock-free 32-bit integer atomics"
#endif
typedef char event_capacity_is_power_of_two[(GENERATOR_EVENT_CAPACITY >= 2u &&
    (GENERATOR_EVENT_CAPACITY & (GENERATOR_EVENT_CAPACITY - 1u)) == 0u) ? 1 : -1];
void generator_event_init(generator_event_queue_t *q)
{
    __atomic_store_n(&q->write_seq, 0u, __ATOMIC_RELAXED);
    __atomic_store_n(&q->read_seq, 0u, __ATOMIC_RELAXED);
    __atomic_store_n(&q->dropped, 0u, __ATOMIC_RELAXED);
}
int generator_event_push(generator_event_queue_t *q, const generator_event_t *event)
{
    uint32_t w = __atomic_load_n(&q->write_seq, __ATOMIC_RELAXED);
    uint32_t r = __atomic_load_n(&q->read_seq, __ATOMIC_ACQUIRE);
    if (w - r >= GENERATOR_EVENT_CAPACITY) {
        __atomic_add_fetch(&q->dropped, 1u, __ATOMIC_RELAXED);
        return 0;
    }
    q->event[w & EVENT_MASK] = *event;
    __atomic_store_n(&q->write_seq, w + 1u, __ATOMIC_RELEASE);
    return 1;
}
int generator_event_peek(const generator_event_queue_t *q, generator_event_t *event)
{
    uint32_t r = __atomic_load_n(&q->read_seq, __ATOMIC_RELAXED);
    uint32_t w = __atomic_load_n(&q->write_seq, __ATOMIC_ACQUIRE);
    if (r == w) return 0;
    *event = q->event[r & EVENT_MASK];
    return 1;
}
int generator_event_pop(generator_event_queue_t *q, generator_event_t *event)
{
    uint32_t r = __atomic_load_n(&q->read_seq, __ATOMIC_RELAXED);
    uint32_t w = __atomic_load_n(&q->write_seq, __ATOMIC_ACQUIRE);
    if (r == w) return 0;
    if (event) *event = q->event[r & EVENT_MASK];
    __atomic_store_n(&q->read_seq, r + 1u, __ATOMIC_RELEASE);
    return 1;
}
uint32_t generator_event_dropped(const generator_event_queue_t *q)
{
    return __atomic_load_n(&q->dropped, __ATOMIC_RELAXED);
}
uint32_t generator_event_frames_until(const generator_event_queue_t *q, uint32_t frame, uint32_t max_frames)
{
    generator_event_t event;
    int32_t delta;
    if (!generator_event_peek(q, &event)) return max_frames;
    delta = (int32_t)(event.frame - frame);
    if (delta <= 0) return 0u;
    return (uint32_t)delta < max_frames ? (uint32_t)delta : max_frames;
}
