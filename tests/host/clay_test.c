/* SPDX-License-Identifier: GPL-3.0-only */
#include <math.h>
#include <stdio.h>
#include "clay.h"

#define CHECK(x, msg) do { if (!(x)) { fprintf(stderr, "FAIL: %s\n", msg); return 1; } } while (0)

int main(void)
{
    clay_config_t c;
    clay_state_t s, t;
    float a[CLAY_MODS], b[CLAY_MODS];
    unsigned i;
    clay_defaults(&c);
    CHECK(c.global[CLAY_PITCH] == clay_param(0, CLAY_PITCH)->def, "global defaults match UI descriptors");
    CHECK(clay_should_run(&c, 0) == 0, "CLAY is disabled by default");
    c.global[CLAY_ON] = 1;
    c.global[CLAY_RUN] = 0;
    CHECK(clay_should_run(&c, 0) == 0, "SONG mode waits for transport");
    CHECK(clay_should_run(&c, 1) == 1, "SONG mode runs with transport");
    c.global[CLAY_RUN] = 1;
    CHECK(clay_should_run(&c, 0) == 1, "FREE mode runs while transport is stopped");
    c.global[CLAY_ON] = 0;
    CHECK(clay_should_run(&c, 1) == 0, "CLAY OFF always stops the engine");
    c.global[CLAY_ON] = 0;
    c.global[CLAY_RUN] = 0;
    CHECK(c.global[CLAY_KEYS] == 1 && clay_param(0, CLAY_KEYS)->max == 1, "keyboard gestures default on, matching JIANT");
    CHECK(clay_param(1, CLAY_SHAPE)->max == 54, "all 55 original shapes are selectable");
    CHECK(clay_param(1, CLAY_EUCLID)->max == 25, "all 26 Euclid/FUSE patterns are selectable");
    CHECK(clay_param(1, CLAY_MOD_RATE)->max == 25, "HOLD plus all 25 original rate grids are selectable");
    CHECK(clay_param(0, CLAY_RATE)->max == 25, "Drone RATE exposes HOLD plus all 25 JIANT timing grids");
    CHECK(clay_param(1, CLAY_SHAPE)->names[0][0] == 'K', "XOX shape page keeps HITS first");
    CHECK(clay_param(1, CLAY_SHAPE)->names[12][0] == 'S', "SINE follows the 12 HIT shapes");
    for (i = 0; i < CLAY_MODS; ++i) {
        unsigned k;
        for (k = 0; k < CLAY_FIELDS; ++k)
            CHECK(c.mod[i][k] == clay_param((int)i + 1, (int)k)->def, "lane defaults match UI descriptors");
    }
    clay_init(&s, 1234u);
    clay_init(&t, 1234u);
    clay_process(&c, &s, 120.0f, 256u, a);
    for (i = 0; i < CLAY_MODS; ++i) CHECK(a[i] == 0.0f, "disabled CLAY is silent");

    c.global[CLAY_ON] = 1;
    for (i = 0; i < CLAY_MODS; ++i) {
        c.mod[i][CLAY_AMOUNT] = 127;
        c.mod[i][CLAY_MOD_RATE] = CLAY_RATE_HOLD;
        c.mod[i][CLAY_SHAPE] = CLAY_SH_SINE;
    }
    for (i = 0; i < 200u; ++i) {
        clay_process(&c, &s, 120.0f, 256u, a);
        clay_process(&c, &t, 120.0f, 256u, b);
    }
    for (i = 0; i < CLAY_MODS; ++i) {
        CHECK(a[i] == b[i], "fixed seed is deterministic");
        CHECK(a[i] >= -1.0f && a[i] <= 1.0f, "modulation output is bounded");
    }
    CHECK(s.last_hit[0] == 1u, "HOLD triggers its gesture once");

    /* The Drone's global RATE uses the same 25 JIANT grids; HOLD never re-strikes. */
    clay_reset(&s);
    c.global[CLAY_ON] = 1;
    c.global[CLAY_RATE] = CLAY_RATE_HOLD;
    {
        unsigned hits = 0;
        for (i = 0; i < 120u; ++i) {
            clay_process(&c, &s, 120.0f, 256u, a);
            hits += s.drone_hit != 0;
        }
        CHECK(hits == 0u, "Drone RATE HOLD does not re-strike");
    }
    clay_reset(&s);
    c.global[CLAY_RATE] = 10; /* 1/32D, a JIANT dotted grid */
    {
        unsigned hits = 0;
        for (i = 0; i < 120u; ++i) {
            clay_process(&c, &s, 120.0f, 256u, a);
            hits += s.drone_hit != 0;
        }
        CHECK(hits > 0u, "Drone RATE supports JIANT dotted and triplet grids");
    }

    /* Physical Drone keys strike the selected lane; REC stores a 32-step line. */
    clay_reset(&s);
    c.global[CLAY_KEYS] = 1;
    c.mod[0][CLAY_AMOUNT] = 127;
    c.mod[0][CLAY_SHAPE] = CLAY_SH_RAMP;
    s.last_hit[0] = 1;
    s.step[0] = 5;
    clay_key_strike(&c, &s, 0, 60, 100, 1);
    CHECK(s.key_line_active[0] == 1u, "REC enables the lane's key line");
    CHECK((s.key_line[0] & (1u << (s.step[0] & 31u))) != 0u, "REC stores the current lane step");
    CHECK(s.gesture.gesture[0].active == 1u, "key press spawns a gesture");
    clay_key_strike(&c, &s, 4, 60, 100, 1);
    CHECK(s.key_line[0] != 0u, "invalid lane does not corrupt line state");
    {
        uint32_t before = s.key_line[0];
        c.global[CLAY_KEYS] = 0;
        clay_key_strike(&c, &s, 0, 61, 100, 1);
        CHECK(s.key_line[0] == before, "KEYS OFF ignores keyboard gestures");
        CHECK(s.gesture.gesture[1].active == 0u, "KEYS OFF does not spawn a gesture");
    }

    /* A recorded line takes precedence over Euclid and replays on its 32-step lane grid. */
    clay_reset(&s);
    c.mod[0][CLAY_EUCLID] = 0;
    c.mod[0][CLAY_MOD_RATE] = CLAY_RATE_SIXTYFOURTH;
    s.key_line_active[0] = 1;
    s.key_line[0] = 1u << 1;
    s.last_hit[0] = 1;
    s.step[0] = 0;
    for (i = 0; i < 8u; ++i)
        clay_process(&c, &s, 120.0f, 256u, a);
    CHECK(s.step[0] == 1u, "recorded line advances on the lane's own clock");
    CHECK(s.gesture.gesture[0].active == 1u, "recorded line replays its key gesture");

    clay_reset(&s);
    clay_reset(&t);
    c.global[CLAY_RUN] = 1;
    c.mod[0][CLAY_MOD_RATE] = CLAY_RATE_SIXTEENTH;
    c.mod[1][CLAY_MOD_RATE] = CLAY_RATE_BAR;
    c.mod[0][CLAY_SHAPE] = CLAY_SH_RAMP;
    c.mod[1][CLAY_SHAPE] = CLAY_SH_TRIANGLE;
    for (i = 0; i < 2000u; ++i) {
        clay_process(&c, &s, 120.0f, 256u, a);
        clay_process(&c, &t, 90.0f, 256u, b);
    }
    CHECK(s.step[0] > s.step[1], "each lane advances at its own rate");
    CHECK(s.step[0] > t.step[0], "FREE mode ignores transport but follows the selected BPM");
    c.global[CLAY_RUN] = 0;
    clay_reset(&s);
    clay_reset(&t);
    for (i = 0; i < 2000u; ++i) {
        clay_process(&c, &s, 120.0f, 256u, a);
        clay_process(&c, &t, 90.0f, 256u, b);
    }
    CHECK(s.step[0] != t.step[0], "SONG mode follows host BPM");
    printf("CLAY modulation core: 4 lanes, HOLD, independent rates, FREE/SONG sync OK\n");
    return 0;
}
