/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "../../firmware/src/dsp/darkgen_audio.h"

static int fails;
#define CHECK(c, msg) do { if (!(c)) { ++fails; printf("FAIL: %s\n", msg); } } while (0)

static void test_audio_is_deterministic(void)
{
    darkgen_audio_t a, b;
    darkgen_step_t s = {DG_KICK | DG_HAT | DG_METAL, 110, 2, 0};
    float x[256], y[256];
    darkgen_audio_init(&a, 1234);
    darkgen_audio_init(&b, 1234);
    darkgen_audio_trigger(&a, &s, 5512.5f);
    darkgen_audio_trigger(&b, &s, 5512.5f);
    darkgen_audio_render(&a, x, 256);
    darkgen_audio_render(&b, y, 256);
    CHECK(memcmp(x, y, sizeof x) == 0, "same seed and events must render identically");
}

static void test_audio_output(void)
{
    darkgen_audio_t a;
    darkgen_step_t s = {DG_KICK | DG_LOW | DG_HAT | DG_METAL | DG_NOISE, 127, 4, 0};
    float x[256];
    int i, nonzero = 0;
    darkgen_audio_init(&a, 99);
    darkgen_audio_trigger(&a, &s, 5512.5f);
    darkgen_audio_render(&a, x, 256);
    for (i = 0; i < 256; ++i) {
        CHECK(x[i] == x[i], "render produced NaN");
        CHECK(x[i] >= -1.0f && x[i] <= 1.0f, "render exceeded output range");
        if (x[i] != 0.0f) ++nonzero;
    }
    CHECK(nonzero > 200, "trigger should produce an audible buffer");
}

static void test_all_sound_off(void)
{
    darkgen_audio_t a;
    darkgen_step_t s = {DG_KICK | DG_HAT | DG_NOISE, 127, 4, 0};
    float x[256];
    darkgen_audio_init(&a, 7);
    darkgen_audio_trigger(&a, &s, 5512.5f);
    darkgen_audio_render(&a, x, 32);
    CHECK(darkgen_audio_active(&a), "triggered voices should be active");
    darkgen_audio_all_sound_off(&a);
    CHECK(!darkgen_audio_active(&a), "all sound off must clear active and pending voices");
    darkgen_audio_render(&a, x, 64);
    for (int i = 0; i < 64; ++i)
        CHECK(x[i] == 0.0f, "all sound off must leave the output silent");
}

static void test_micro_delay(void)
{
    darkgen_audio_t a;
    darkgen_step_t s = {DG_KICK, 127, 1, 12};
    float x[256];
    int i, silent = 0;
    darkgen_audio_init(&a, 1);
    darkgen_audio_trigger(&a, &s, 768.0f); /* 12/96 of a step = 96 samples */
    darkgen_audio_render(&a, x, 80);
    for (i = 0; i < 80; ++i)
        if (x[i] == 0.0f) ++silent;
    CHECK(silent == 80, "positive microtiming should delay the trigger");
    darkgen_audio_render(&a, x, 32);
    CHECK(x[20] != 0.0f, "delayed trigger should begin sounding");
}

int main(void)
{
    test_audio_is_deterministic();
    test_audio_output();
    test_all_sound_off();
    test_micro_delay();
    if (fails) {
        printf("Dark Generator audio: %d test(s) failed\n", fails);
        return 1;
    }
    puts("Dark Generator audio: all tests passed");
    return 0;
}
