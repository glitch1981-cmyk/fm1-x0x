/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <math.h>
#include "clock.h"
int main(void)
{
    master_clock_t c;
    int i;
    clock_init(&c);
    assert(fabsf(clock_tempo(&c) - 125.0f) < 0.01f);
    assert(clock_tempo_steady(&c) == 125.0f);
    c.bpm = 98.0f;
    assert(fabsf(clock_tempo(&c) - 98.0f) < 0.01f);
    for (i = 0; i < 24; i++) {
        clock_advance(&c, 919);
        clock_external_tick(&c);
        assert(clock_advance(&c, 0) == 0);
        assert(clock_take_ticks(&c) == 1);
        clock_consume_tick(&c);
    }
    assert(c.external);
    assert(fabsf(clock_tempo(&c) - 120.0f) < 1.0f);
    assert(fabsf(clock_tempo_steady(&c) - 120.0f) < 1.0f);
    assert(clock_advance(&c, 22050) == 0);
    assert(clock_advance(&c, 1) == 1);
    assert(!c.external);
    assert(fabsf(clock_tempo(&c) - 98.0f) < 0.01f);
    assert(fabsf(clock_tempo_steady(&c) - 98.0f) < 0.01f);

    /* Transport requests belong to the clock and are consumed atomically. */
    clock_request_start(&c);
    clock_request_stop(&c);                 /* Stop cancels an older Start. */
    assert(clock_stop_pending(&c));
    assert(clock_take_transport(&c) == 2u);
    assert(!clock_stop_pending(&c));
    clock_request_start(&c);
    clock_request_continue(&c);
    assert(clock_take_transport(&c) == 5u);
    assert(clock_take_transport(&c) == 0u);
    clock_request_sync(&c);
    assert(clock_take_transport(&c) == 8u);

    /* Realtime transport preserves the exact MIDI status byte for the engine. */
    clock_request_midi_transport(&c, 0xFAu);
    assert(clock_take_midi_transport(&c) == 0xFAu);
    assert(clock_take_midi_transport(&c) == 0u);
    clock_request_midi_transport(&c, 0xFBu);
    assert(clock_take_midi_transport(&c) == 0xFBu);
    clock_request_midi_transport(&c, 0xFCu);
    assert(clock_take_midi_transport(&c) == 0xFCu);

    /* Internal MIDI-clock phase is kept in Q8 samples by the master clock. */
    c.bpm = 125.0f;
    c.bpm = 125.0f;
    clock_midi_reset(&c);
    assert(clock_midi_until(&c) == 0u);
    assert(clock_midi_interval_q8(&c) > 220000u && clock_midi_interval_q8(&c) < 230000u); /* 125 BPM, 24 PPQN, Q8 frames */
    c.bpm = 120.0f;
    assert(clock_midi_interval_q8(&c) > 230000u && clock_midi_interval_q8(&c) < 240000u);
    c.bpm = 125.0f;
    clock_midi_sent(&c, 1200u);
    assert(clock_midi_until(&c) == 1200u);
    clock_midi_advance(&c, 500u);
    assert(clock_midi_until(&c) == 700u);
    clock_midi_advance(&c, 900u);
    assert(clock_midi_until(&c) == 0u);
    return 0;
}
