/* SPDX-License-Identifier: GPL-3.0-only */
/* Master tempo and external MIDI clock measurement, independent of pattern playback. */
#pragma once
#include <stdint.h>
typedef struct {
    volatile uint8_t external;
    volatile uint8_t send_midi_clock;
    float bpm;
    float external_bpm;
    float external_bpm_steady;
    uint32_t external_beat;
    uint8_t external_nbeat;
    uint32_t external_since;
    uint32_t external_period;
    volatile uint32_t pending_ticks;
    volatile uint8_t req_start, req_stop, req_cont, req_sync;
    uint32_t midi_to_next;
    volatile uint8_t midi_transport;
} master_clock_t;
void clock_init(master_clock_t *c);
float clock_tempo(const master_clock_t *c);
float clock_tempo_steady(const master_clock_t *c);
void clock_external_tick(master_clock_t *c);
int clock_advance(master_clock_t *c, uint32_t samples);
uint32_t clock_take_ticks(master_clock_t *c);
void clock_consume_tick(master_clock_t *c);
void clock_request_start(master_clock_t *c);
void clock_request_stop(master_clock_t *c);
void clock_request_continue(master_clock_t *c);
void clock_request_sync(master_clock_t *c);
void clock_request_midi_transport(master_clock_t *c, uint8_t status);
uint8_t clock_take_midi_transport(master_clock_t *c);
uint8_t clock_take_transport(master_clock_t *c);
int clock_stop_pending(const master_clock_t *c);
void clock_midi_reset(master_clock_t *c);
uint32_t clock_midi_until(const master_clock_t *c);
void clock_midi_advance(master_clock_t *c, uint32_t dq);
void clock_midi_sent(master_clock_t *c, uint32_t interval);
uint32_t clock_midi_interval_q8(const master_clock_t *c);
