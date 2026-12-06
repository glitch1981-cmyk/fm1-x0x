/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdio.h>
#include <stdint.h>
#include "clay_form.h"
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"FAIL: %s\\n",#x); return 1; } } while(0)

static uint64_t bits(uint32_t euclid, uint32_t seed, uint32_t lane, uint32_t n)
{
    uint32_t i;
    uint64_t out = 0;
    for (i = 0; i < n; i++)
        if (clay_form_euclid(euclid, i, seed, lane)) out |= (uint64_t)1u << i;
    return out;
}

int main(void)
{
    CHECK(clay_form_hash(0u) == 0u);
    CHECK(clay_form_hash(1u) == 1561565218u);
    CHECK(clay_form_hash(1234u) == 1249915542u);
    CHECK(clay_form_hash(0xffffffffu) == 4093904431u);

    /* Exact JIANT Euclidean patterns, not merely a 0/1 range check. */
    CHECK(bits(0, 1, 0, 32) == 0u);
    CHECK(bits(2, 1, 0, 32) == 0xffffffffu);
    CHECK(bits(3, 1, 0, 32) == 0x11111111u);
    CHECK(bits(4, 1, 0, 32) == 0x55555555u);
    CHECK(bits(8, 1, 0, 32) == 0x49494949u);
    CHECK(bits(1, 1, 0, 64) == 0xb6b6ffb6b6ffb6b6ull);

    /* Q16 beat positions against JIANT's 25-rate grid. */
    CHECK(clay_form_step(0u, 0u) == 0u);
    CHECK(clay_form_step(1u << 16, 0u) == 16u); /* 1/64 */
    CHECK(clay_form_step(0u, 6u) == 0u);        /* 1 bar */
    CHECK(clay_form_step(4u << 16, 6u) == 1u);
    CHECK(clay_form_step(0u, 7u) == 0u);        /* 2 bars */
    CHECK(clay_form_step(8u << 16, 7u) == 1u);
    CHECK(clay_form_step(1u << 16, 14u) == 12u);/* 48/bar */
    CHECK(clay_form_step(4u << 16, 14u) == 48u);
    CHECK(clay_form_step(4u << 16, 9u) == 22u); /* 64/3, truncated bar */

    /* Every one of JIANT's 25 resolutions lands on its original bar grid. */
    {
        static const uint8_t per_bar[CLAY_FORM_RES_N] = {
            64,32,16,8,4,2,1,0,0,22,11,6,3,2,48,24,12,6,3,5,10,20,7,14,28
        };
        uint32_t r;
        for (r = 0; r < CLAY_FORM_RES_N; ++r)
            CHECK(clay_form_step(4u << 16, r) == per_bar[r]);
        CHECK(clay_form_step(8u << 16, 7u) == 1u); /* 2 bars */
        CHECK(clay_form_step(16u << 16, 8u) == 1u); /* 4 bars */
    }

    /* Original FORM catalogue and the UI's HITS-first permutation. */
    CHECK(clay_form_shape_name(0u) != 0);
    CHECK(clay_form_shape_name(0u)[0] == 'S');
    CHECK(clay_form_shape_name(12u)[0] == 'K');
    CHECK(clay_form_shape_name(24u)[0] == 'R');
    CHECK(clay_form_shape_name(54u)[0] == 'F');
    CHECK(clay_form_shape_from_ui(0u) == 12u);
    CHECK(clay_form_shape_from_ui(11u) == 23u);
    CHECK(clay_form_shape_from_ui(12u) == 0u);
    CHECK(clay_form_shape_from_ui(23u) == 11u);
    CHECK(clay_form_shape_from_ui(24u) == 24u);
    CHECK(clay_form_shape_from_ui(54u) == 54u);

    /* Every original shape must execute through the gesture engine, not just appear in a name table. */
    {
        static const uint32_t sample_q16[] = {2048u,3072u,4096u,6144u,8192u,16384u,32768u,65536u,131072u};
        uint32_t sh, q;
        uint8_t amount[4]={127,127,127,127}, decay[4]={127,127,127,127}, rate[4]={2,2,2,2};
        for (sh=0; sh<CLAY_FORM_SHAPE_N; sh++) {
            int seen=0;
            for(q=0;q<sizeof sample_q16/sizeof sample_q16[0];q++) {
                clay_gesture_state_t st;
                clay_gesture_out_t out;
                uint32_t active=0, i;
                clay_gesture_reset(&st);
                clay_gesture_spawn(&st,sh,0,127,100,0);
                clay_gesture_advance(&st,sample_q16[q],amount,decay,rate,&out);
                for(i=0;i<CLAY_FORM_GESTURES;i++) active += st.gesture[i].active;
                if(sh/12u==CLAY_FORM_HIT) {
                    seen |= out.hit_gain>0;
                    CHECK(out.hit_trigger==1u);
                } else if(sh/12u==CLAY_FORM_NOTE) {
                    seen |= out.note_energy>0;
                    CHECK(out.hit_trigger==0u);
                }
                else seen |= out.modulation[0]!=0;
                CHECK(out.modulation[0]>=-1024 && out.modulation[0]<=1024);
                CHECK(active<=1u);
            }
            if(!seen){fprintf(stderr,"shape %u produced no output\\n",sh);return 1;}
        }
    }

    /* Six gestures must coexist; the seventh replaces only the oldest slot. */
    {
        clay_gesture_state_t st;
        uint32_t i, active = 0;
        clay_gesture_reset(&st);
        for (i = 0; i < CLAY_FORM_GESTURES; ++i)
            clay_gesture_spawn(&st, i, i & 3u, 100u, 80u, i);
        for (i = 0; i < CLAY_FORM_GESTURES; ++i)
            active += st.gesture[i].active;
        CHECK(active == CLAY_FORM_GESTURES);
        CHECK(st.gesture[0].shape == 0u && st.gesture[5].shape == 5u);
        st.clock_q18 = 1u;
        clay_gesture_spawn(&st, 54u, 3u, 127u, 127u, 0u);
        CHECK(st.gesture[0].active && st.gesture[0].shape == 54u);
        for (i = 1; i < CLAY_FORM_GESTURES; ++i)
            CHECK(st.gesture[i].active && st.gesture[i].shape == i);
    }

    /* NOTE output is Q12 semitones; +OCT must resolve to exactly 12 semitones. */
    {
        clay_gesture_state_t st;
        clay_gesture_out_t out;
        uint8_t amount[4]={127,0,0,0}, decay[4]={127,0,0,0}, rate[4]={2,0,0,0};
        int32_t sem_q12;
        clay_gesture_reset(&st);
        clay_gesture_spawn(&st,45u,0u,127u,100u,0u); /* +OCT */
        clay_gesture_advance(&st,2048u,amount,decay,rate,&out);
        CHECK(out.note_energy>0);
        sem_q12=out.semitones*32767/out.note_energy;
        CHECK(sem_q12>=12*4096-2 && sem_q12<=12*4096+2);
    }

    puts("CLAY JIANT hash, Euclid/FUSE, 25-rate timing, 55 gestures and NOTE pitch scale: PASS");
    return 0;
}
