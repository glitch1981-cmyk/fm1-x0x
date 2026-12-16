/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "fm6.h"

static void render_chunks(fm6_t *fm, float *out, uint32_t n)
{
    static const uint8_t chunks[] = {1, 17, 5, 32, 3, 29, 64, 7};
    uint32_t done = 0;
    unsigned k = 0;
    while (done < n) {
        uint32_t take = chunks[k++ % (sizeof(chunks) / sizeof(chunks[0]))];
        if (take > n - done)
            take = n - done;
        fm6_render(fm, out + done, take);
        done += take;
    }
}

static void test_factory_and_polyphony(void)
{
    fm6_t fm;
    float out[512];
    unsigned i, live = 0;
    uint16_t old_gain;
    uint8_t old_left;
    int32_t old_phase;
    fm6_init(&fm);
    assert(fm6_patch_factory(&fm, 0));
    fm6_note_on(&fm, 48, 100);
    fm6_note_on(&fm, 55, 100);
    fm6_note_on(&fm, 60, 100);
    fm6_note_on(&fm, 64, 100);
    fm6_note_on(&fm, 67, 100);
    fm6_note_on(&fm, 72, 100);
    fm6_render(&fm, out, 5);
    /* Force the age counter across uint16 wrap and verify ordering remains stable. */
    for (i = 0; i < FM6_POLYPHONY; ++i)
        fm.voice[i].age = (uint16_t)(65534u + i);
    fm.age = 4;
    old_gain = fm.voice[1].amp_gain;
    old_left = fm.voice[1].amp_left;
    old_phase = (int32_t)((uint32_t)fm.voice[1].frame.op[0].phase +
        (uint32_t)fm.voice[1].frame.op[0].freq * fm.voice[1].frame.pos);
    fm6_note_on(&fm, 76, 100); /* steals oldest non-bass held voice */
    assert(fm.voice[0].note == 48); /* lowest held note is protected */
    assert(fm.voice[1].note == 76);
    assert(fm.age == 5 && fm.voice[1].age == 5);
    assert(fm.voice[1].amp_gain == old_gain);
    assert(fm.voice[1].amp_left == old_left);
    assert(fm.voice[1].voice.op[0].phase == old_phase);
    for (i = 0; i < FM6_POLYPHONY; ++i)
        live += fm.voice[i].live != 0;
    assert(live == FM6_POLYPHONY);
    fm6_render(&fm, out, 512);
    for (i = 0; i < 512; ++i)
        assert(isfinite(out[i]));
}

static void test_partition_invariance_and_note_events(void)
{
    fm6_t a, b;
    float whole[256], split[256];
    unsigned i;
    fm6_init(&a);
    fm6_init(&b);
    assert(fm6_patch_factory(&a, 0));
    assert(fm6_patch_factory(&b, 0));
    fm6_note_on(&a, 60, 110);
    fm6_note_on(&b, 60, 110);
    fm6_render(&a, whole, 13);
    fm6_render(&b, split, 13);
    fm6_note_off(&a, 60);
    fm6_note_off(&b, 60);
    fm6_render(&a, whole + 13, 243);
    render_chunks(&b, split + 13, 243);
    for (i = 0; i < 256; ++i)
        assert(whole[i] == split[i]);
}

static void test_upstream_voice_attack_ramp(void)
{
    fm6_t fm;
    float out[33];
    fm6_init(&fm);
    assert(fm6_patch_factory(&fm, 0));
    fm6_note_on(&fm, 60, 110);
    assert(fm.voice[0].amp_gain == 0);
    assert(fm.voice[0].amp_left == 32);
    fm6_render(&fm, out, 32);
    assert(fm.voice[0].amp_gain == 23968);
    assert(fm.voice[0].amp_left == 0);
    fm6_render(&fm, out + 32, 1);
    assert(fm.voice[0].amp_gain == 23999);
    assert(fm.voice[0].amp_left == 0);
}

static void test_retrigger_preserves_voice_state(void)
{
    fm6_t fm;
    float out[7];
    fm6_voice_slot_t *slot;
    int32_t expected_phase;
    uint16_t expected_gain;
    uint8_t expected_left;

    fm6_init(&fm);
    assert(fm6_patch_factory(&fm, 0));
    fm6_note_on(&fm, 60, 100);
    fm6_render(&fm, out, 7);
    slot = &fm.voice[0];
    expected_gain = slot->amp_gain;
    expected_left = slot->amp_left;
    expected_phase = (int32_t)((uint32_t)slot->frame.op[0].phase +
        (uint32_t)slot->frame.op[0].freq * slot->frame.pos);
    assert(expected_gain > 0 && expected_left < 32);

    /* Same-note retrigger reuses the active slot and preserves its ramp/phase. */
    fm6_note_on(&fm, 60, 90);
    assert(slot->live);
    assert(slot->note == 60);
    assert(slot->amp_gain == expected_gain);
    assert(slot->amp_left == expected_left);
    assert(slot->voice.op[0].phase == expected_phase);
}

static void test_patch_publication(void)
{
    fm6_t fm;
    uint8_t patch[FM6_FP_SIZE];
    fm6_init(&fm);
    fm6_patch_copy(&fm, patch);
    assert(patch[FM6_FP_ALG] < 32);
    patch[FM6_FP_ALG] = 31;
    patch[FM6_FP_NAME] = 'T';
    fm6_patch_set(&fm, patch);
    fm6_note_on(&fm, 60, 100); /* audio-side sync consumes the published copy */
    assert(fm.patch[FM6_FP_ALG] == 31);
    assert(fm.patch[FM6_FP_NAME] == 'T');
}

int main(void)
{
    printf("FM6 host state: part=%lu bytes, voice=%lu bytes, slot=%lu bytes\n",
           (unsigned long)sizeof(fm6_t), (unsigned long)sizeof(fm6_voice_t),
           (unsigned long)sizeof(fm6_voice_slot_t));
    test_factory_and_polyphony();
    test_partition_invariance_and_note_events();
    test_upstream_voice_attack_ramp();
    test_retrigger_preserves_voice_state();
    test_patch_publication();
    puts("FM6 six-voice part, factory patch, note events and partitioning: ok");
    return 0;
}
