/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdio.h>
#include <string.h>
#include "../../firmware/src/dsp/darkgen.h"

static int fails;
#define CHECK(c, msg) do { if (!(c)) { ++fails; printf("FAIL: %s\n", msg); } } while (0)

static void test_repeatable(void)
{
    darkgen_cfg_t c;
    darkgen_pattern_t a, b;
    darkgen_defaults(&c, 0x12345678u);
    darkgen_generate(&c, &a, 0, 0);
    darkgen_generate(&c, &b, 0, 0);
    CHECK(memcmp(&a, &b, sizeof a) == 0, "same seed/settings must produce identical pattern");
    c.seed++;
    darkgen_generate(&c, &b, 0, 0);
    CHECK(memcmp(&a.step, &b.step, sizeof a.step) != 0, "different seeds should normally differ");
}

static void test_locks(void)
{
    darkgen_cfg_t c;
    darkgen_pattern_t a, b;
    uint16_t locks = (uint16_t)((1u << 0) | (1u << 3) | (1u << 7) | (1u << 15));
    int i;
    darkgen_defaults(&c, 0xCAFEBABEu);
    darkgen_generate(&c, &a, 0, 0);
    b = a;
    c.seed ^= 0x10203040u;
    darkgen_generate(&c, &b, &a, locks);
    for (i = 0; i < DARKGEN_STEPS; ++i)
        if (locks & (1u << i))
            CHECK(memcmp(&a.step[i], &b.step[i], sizeof a.step[i]) == 0, "locked step changed during regeneration");
    darkgen_evolve(&c, &a, locks);
    for (i = 0; i < DARKGEN_STEPS; ++i)
        if (locks & (1u << i))
            CHECK(memcmp(&a.step[i], &b.step[i], sizeof a.step[i]) == 0, "locked step changed during evolution");
}

static void test_evolution_off(void)
{
    darkgen_cfg_t c;
    darkgen_pattern_t a, before;
    darkgen_defaults(&c, 0xA55A1234u);
    darkgen_generate(&c, &a, 0, 0);
    before = a;
    c.evolution = 0;
    darkgen_evolve(&c, &a, 0);
    CHECK(memcmp(&a, &before, sizeof a) == 0, "Evolution=0 must freeze the pattern");
}

static void test_shape_and_bounds(void)
{
    darkgen_cfg_t c;
    darkgen_pattern_t p;
    int i, active = 0;
    darkgen_defaults(&c, 42);
    c.density = 100;
    c.complexity = 100;
    c.groove = 100;
    darkgen_generate(&c, &p, 0, 0);
    CHECK((p.step[0].voices & DG_KICK) != 0, "downbeat must have kick");
    CHECK((p.step[8].voices & DG_KICK) != 0, "bar midpoint must have kick");
    for (i = 0; i < DARKGEN_STEPS; ++i) {
        CHECK(p.step[i].ratchet >= 1 && p.step[i].ratchet <= 4, "ratchet out of range");
        CHECK(p.step[i].velocity <= 127, "velocity out of range");
        CHECK(p.step[i].micro >= -12 && p.step[i].micro <= 12, "microtiming out of range");
        if (p.step[i].voices)
            ++active;
    }
    CHECK(active >= 8, "maximum density should produce an active pattern");
}


static void test_density_zero(void)
{
    darkgen_cfg_t c;
    darkgen_pattern_t p;
    int i;
    darkgen_defaults(&c, 0x11223344u);
    c.density = 0;
    c.complexity = 100;
    darkgen_generate(&c, &p, 0, 0);
    for (i = 0; i < DARKGEN_STEPS; ++i) {
        if (i == 0 || i == 8)
            CHECK(p.step[i].voices == DG_KICK, "Density=0 must retain only the two pulse anchors");
        else
            CHECK(p.step[i].voices == 0, "Density=0 generated an extra event");
    }
}

int main(void)
{
    test_repeatable();
    test_locks();
    test_evolution_off();
    test_shape_and_bounds();
    test_density_zero();
    if (fails) {
        printf("Dark Generator: %d test(s) failed\n", fails);
        return 1;
    }
    puts("Dark Generator: all tests passed");
    return 0;
}
