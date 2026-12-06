/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdio.h>
#include <stdlib.h>
#include "../../firmware/src/seq/sequencer.h"

static int drone_on_count, drone_off_count, last_note, last_velocity;
static int failures;
#define CHECK(c, m) do { if (!(c)) { printf("FAIL: %s\n", m); failures++; } } while (0)

static int drum(void *ctx, int kit, int voice, float vel)
{ (void)ctx; (void)kit; (void)voice; (void)vel; return 1; }
static void bass_on(void *ctx, int part, int note, int accent, int slide)
{ (void)ctx; (void)part; (void)note; (void)accent; (void)slide; }
static void bass_off(void *ctx, int part)
{ (void)ctx; (void)part; }
static void drone_on(void *ctx, int note, float velocity)
{ (void)ctx; drone_on_count++; last_note=note; last_velocity=(int)(velocity*127.0f+0.5f); }
static void drone_off(void *ctx)
{ (void)ctx; drone_off_count++; }
static void midi(void *ctx, uint8_t status, uint8_t d1, uint8_t d2)
{ (void)ctx; (void)status; (void)d1; (void)d2; }
static const seq_sink_t sink = {drum,bass_on,bass_off,drone_on,drone_off,midi,0,0};

int main(void)
{
    pattern_t patterns[NPAT];
    seq_t seq;
    int i;
    for (i=0;i<NPAT;i++) pattern_init(&patterns[i],0x1234u+(uint32_t)i,0x5678u+(uint32_t)i);
    patterns[0].drone.len=16;
    patterns[0].drone.rate=RATE_16;
    patterns[0].drone.steps=1u;
    patterns[0].drone.note[0]=60;
    patterns[0].drone.velocity[0]=111;
    seq_init(&seq,patterns);
    seq.send_clock=0;
    seq.send_notes=0;
    seq_start(&seq);
    seq_advance(&seq,0,&sink);
    CHECK(drone_on_count==1,"step 1 excites Drone");
    CHECK(last_note==60,"Drone receives pattern pitch");
    CHECK(last_velocity==111,"Drone receives pattern velocity");
    seq_stop(&seq);
    seq_advance(&seq,0,&sink);
    CHECK(drone_off_count==1,"Stop releases Drone");
    CHECK(seq_part_len(&seq,TRK_DRONE)==16,"Drone uses its own pattern length");
    CHECK(seq_part_len(&seq,TRK_BASS0)==16,"303 A remains sequenced");
    if(failures){printf("Sequencer Drone tests: %d failure(s)\n",failures);return 1;}
    puts("Sequencer Drone tests: PASS");
    return 0;
}
