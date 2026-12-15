/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "fm6_envelope.h"

static void test_amplitude_envelope(void)
{
    const uint8_t rates[4] = {99, 99, 99, 99};
    const uint8_t levels[4] = {99, 72, 40, 0};
    fm6_env_t e;
    int32_t previous;
    unsigned i;

    fm6_env_init(&e, rates, levels, 99 * 32, 0);
    assert(e.ix == 0);
    assert(e.down == 1);
    assert(e.target > 0);

    previous = e.level;
    for (i = 0; i < 128 && e.ix == 0; ++i) {
        int32_t value = fm6_env_get(&e, rates, levels);
        assert(value >= previous);
        previous = value;
    }
    assert(e.ix == 1);

    fm6_env_key(&e, rates, levels, 0);
    assert(e.down == 0);
    assert(e.ix == 3);
    previous = e.level;
    for (i = 0; i < 256 && e.ix < 4; ++i) {
        int32_t value = fm6_env_get(&e, rates, levels);
        assert(value <= previous);
        previous = value;
    }
    assert(e.ix == 4);
    assert(e.level == e.target);
}

static void test_pitch_envelope(void)
{
    const uint8_t rates[4] = {99, 99, 99, 99};
    const uint8_t levels[4] = {99, 80, 60, 50};
    fm6_penv_t e;
    int32_t initial, value;
    unsigned i;

    fm6_penv_init(&e, rates, levels, 1000);
    assert(e.ix == 0);
    assert(e.down == 1);
    initial = e.level;
    value = fm6_penv_get(&e, rates, levels, 1000);
    assert(value >= initial);

    fm6_penv_key(&e, rates, levels, 0, 1000);
    assert(e.down == 0);
    assert(e.ix == 3);
    for (i = 0; i < 10000 && e.level != e.target; ++i)
        (void)fm6_penv_get(&e, rates, levels, 1000);
    assert(e.level == e.target);
}

int main(void)
{
    test_amplitude_envelope();
    test_pitch_envelope();
    puts("FM6 amplitude and pitch envelope state transitions: ok");
    return 0;
}
