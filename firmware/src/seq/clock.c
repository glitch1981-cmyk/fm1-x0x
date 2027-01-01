/* SPDX-License-Identifier: GPL-3.0-only */
/* Master tempo and external MIDI clock measurement. */
#include "clock.h"
#define CLOCK_FS 44100u
void clock_init(master_clock_t *c)
{
    uint8_t *p = (uint8_t *)c;
    uint32_t i;
    for (i = 0; i < sizeof *c; i++) p[i] = 0;
    c->bpm = 125.0f;
    c->external_bpm = 125.0f;
    c->send_midi_clock = 1;
}
float clock_tempo(const master_clock_t *c)
{
    return c->external ? c->external_bpm : c->bpm;
}
float clock_tempo_steady(const master_clock_t *c)
{
    return c->external && c->external_bpm_steady > 0.0f ? c->external_bpm_steady : clock_tempo(c);
}
void clock_external_tick(master_clock_t *c) { c->pending_ticks++; }
int clock_advance(master_clock_t *c, uint32_t samples)
{
    c->external_since += samples;
    if (c->pending_ticks) { c->external = 1; return 0; }
    if (c->external && c->external_since > CLOCK_FS / 2u) {
        c->external = 0;
        c->external_bpm_steady = 0.0f;
        c->external_beat = 0;
        c->external_nbeat = 0;
        return 1;
    }
    return 0;
}
uint32_t clock_take_ticks(master_clock_t *c)
{
    uint32_t n = c->pending_ticks;
    c->pending_ticks = 0;
    return n;
}
void clock_consume_tick(master_clock_t *c)
{
    if (c->external_since > 0 && c->external_since < CLOCK_FS) {
        uint32_t q = c->external_since << 8;
        c->external_period = c->external_period ?
            c->external_period - (c->external_period >> 3) + (q >> 3) : q;
        c->external_bpm = (float)CLOCK_FS * 60.0f * 256.0f / (24.0f * (float)c->external_period);
    }
    if (c->external_since < CLOCK_FS) {
        c->external_beat += c->external_since;
        if (++c->external_nbeat >= 24) {
            float b = c->external_beat ? (float)CLOCK_FS * 60.0f / (float)c->external_beat : 0.0f;
            float d = b - c->external_bpm_steady;
            if (b > 20.0f && (c->external_bpm_steady <= 0.0f ||
                d > c->external_bpm_steady * 0.004f || -d > c->external_bpm_steady * 0.004f))
                c->external_bpm_steady = b;
            c->external_beat = 0;
            c->external_nbeat = 0;
        }
    } else {
        c->external_beat = 0;
        c->external_nbeat = 0;
    }
    c->external_since = 0;
}

void clock_request_start(master_clock_t *c) { c->req_start = 1; }
void clock_request_stop(master_clock_t *c) { c->req_start = c->req_cont = 0; c->req_stop = 1; }
void clock_request_continue(master_clock_t *c) { c->req_cont = 1; }
void clock_request_sync(master_clock_t *c) { c->req_sync = 1; }
uint8_t clock_take_transport(master_clock_t *c)
{
    uint8_t r = (uint8_t)((c->req_start ? 1u : 0u) | (c->req_stop ? 2u : 0u) |
                          (c->req_cont ? 4u : 0u) | (c->req_sync ? 8u : 0u));
    c->req_start = c->req_stop = c->req_cont = c->req_sync = 0;
    return r;
}
int clock_stop_pending(const master_clock_t *c) { return c->req_stop != 0; }
void clock_midi_reset(master_clock_t *c) { c->midi_to_next = 0; }
uint32_t clock_midi_until(const master_clock_t *c) { return c->midi_to_next; }
void clock_midi_advance(master_clock_t *c, uint32_t dq) { c->midi_to_next = c->midi_to_next > dq ? c->midi_to_next - dq : 0; }
void clock_midi_sent(master_clock_t *c, uint32_t interval) { c->midi_to_next += interval; }

/* 24-PPQN interval in Q8 audio frames, independent of sequencer step rates. */
uint32_t clock_midi_interval_q8(const master_clock_t *c)
{
    float bpm = clock_tempo(c);
    if (bpm < 20.0f) bpm = 20.0f;
    if (bpm > 300.0f) bpm = 300.0f;
    return (uint32_t)((float)CLOCK_FS * 60.0f * 256.0f / (24.0f * bpm));
}

/* Queue MIDI realtime transport for the application MIDI output service. */
void clock_request_midi_transport(master_clock_t *c, uint8_t status)
{
    if (status == 0xFAu || status == 0xFBu || status == 0xFCu)
        c->midi_transport = status;
}
uint8_t clock_take_midi_transport(master_clock_t *c)
{
    uint8_t status = c->midi_transport;
    c->midi_transport = 0;
    return status;
}
