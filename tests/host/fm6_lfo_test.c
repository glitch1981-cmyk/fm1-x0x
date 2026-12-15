/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "fm6_lfo.h"

static int16_t sine[1025];

static void test_reset_and_key(void)
{
    uint8_t patch[155] = {0};
    uint32_t delta[100];
    fm6_lfo_t l;
    unsigned i;
    for (i = 0; i < 100; ++i)
        delta[i] = i + 1u;
    patch[137] = 3;   /* FP_LFS */
    patch[138] = 99;  /* FP_LFD */
    patch[141] = 1;   /* FP_LKS */
    patch[142] = 0;   /* FP_LFW: triangle */
    memset(&l, 0, sizeof(l));
    fm6_lfo_reset(&l, patch, delta, 10u);
    assert(l.delta == 4u);
    assert(l.dinc == 320u);
    assert(l.dinc2 == 1280u);
    assert(l.wave == 0u);
    assert(l.sync == 1u);

    l.dstate = 1234u;
    fm6_lfo_key(&l);
    assert(l.phase == 0x7fffffffu);
    assert(l.dstate == 0u);
    assert(fm6_lfo_delay(&l) == 0);
    assert(l.dstate == 320u);
}

static void test_all_waveforms_are_bounded(void)
{
    uint8_t patch[155] = {0};
    uint32_t delta[100] = {0};
    fm6_lfo_t l;
    unsigned wave, i;
    for (i = 0; i <= 1024; ++i)
        sine[i] = (int16_t)(i < 512 ? (int)i * 64 - 16384 : 49151 - (int)i * 64);
    delta[0] = 0x01000000u;
    for (wave = 0; wave < 6; ++wave) {
        memset(&l, 0, sizeof(l));
        patch[137] = 0;
        patch[138] = 99;
        patch[141] = 0;
        patch[142] = (uint8_t)wave;
        fm6_lfo_reset(&l, patch, delta, 10u);
        for (i = 0; i < 64; ++i) {
            int32_t x = fm6_lfo_sample(&l, sine);
            assert(x >= 0);
            assert(x <= (1 << 24));
        }
    }
}

int main(void)
{
    test_reset_and_key();
    test_all_waveforms_are_bounded();
    puts("FM6 part-shared LFO reset, key, delay and waveform bounds: ok");
    return 0;
}
