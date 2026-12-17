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
    assert(fm.patch_buf[fm.patch_seen][FM6_FP_ALG] == 31);
    assert(fm.patch_buf[fm.patch_seen][FM6_FP_NAME] == 'T');
}


static void test_legacy_patch_lfo_fields_are_ignored(void)
{
    fm6_t a, b;
    uint8_t patch_a[FM6_FP_SIZE], patch_b[FM6_FP_SIZE];
    float out_a[256], out_b[256];
    uint32_t i;

    fm6_default_patch_copy(patch_a);
    for (i = 0; i < FM6_FP_SIZE; ++i)
        patch_b[i] = patch_a[i];
    /* These positions remain in the 155-byte DX7 patch ABI, but the legacy
     * Felucca LFO controls no longer affect the FM6 runtime. */
    patch_b[FM6_FP_LFS] = 99u;
    patch_b[FM6_FP_LFD] = 0u;
    patch_b[FM6_FP_LPMD] = 99u;
    patch_b[FM6_FP_LAMD] = 99u;
    patch_b[FM6_FP_LKS] = 1u;
    patch_b[FM6_FP_LFW] = 5u;
    patch_b[FM6_FP_LPMS] = 7u;

    fm6_init(&a);
    fm6_init(&b);
    fm6_patch_set(&a, patch_a);
    fm6_patch_set(&b, patch_b);
    fm6_note_on(&a, 60u, 110u);
    fm6_note_on(&b, 60u, 110u);
    fm6_render(&a, out_a, 256u);
    fm6_render(&b, out_b, 256u);
    for (i = 0; i < 256u; ++i)
        assert(out_a[i] == out_b[i]);
}

static void test_felucca_edit_macro_layer(void)
{
    fm6_t fm;
    uint8_t base[FM6_FP_SIZE];
    uint32_t carriers, k;
    const int32_t meg = 63 * 40 / 64;

    fm6_init(&fm);
    assert(fm6_patch_factory(&fm, 0));
    fm6_patch_copy(&fm, base);
    fm6_edit_set(&fm, 0, 32);   /* algorithm 32 -> index 31 */
    fm6_edit_set(&fm, 1, 7);    /* feedback offset */
    fm6_edit_set(&fm, 2, 63);   /* modulator level */
    fm6_edit_set(&fm, 3, 16);   /* ratio coarse */
    fm6_edit_set(&fm, 4, 63);   /* slower modulator envelopes */
    fm6_edit_set(&fm, 5, 7);    /* velocity sensitivity */
    fm6_edit_set(&fm, 6, 127);  /* maximum carrier spread */
    fm6_note_on(&fm, 60, 100);  /* consumes the published EDIT state */

    assert(fm.effective_alg == 31);
    assert(fm.effective_fb == (base[FM6_FP_FB] + 7 > 7 ? 7 : base[FM6_FP_FB] + 7));
    assert(fm.edit[2] == 63);
    carriers = fm6_voice_carriers(31);
    for (k = 0; k < 6; ++k) {
        uint32_t op_index = 5u - k;
        const uint8_t *src = base + op_index * FM6_FP_OP;
        const uint8_t *dst = fm.effective_patch + op_index * FM6_FP_OP;
        if ((carriers >> op_index) & 1u) {
            assert(memcmp(src, dst, FM6_FP_OP) == 0);
        } else {
            uint32_t j;
            if (!src[FM6_FP_MODE]) {
                int coarse = src[FM6_FP_FC] + 16;
                assert(dst[FM6_FP_FC] == (coarse > 31 ? 31 : coarse));
            } else {
                assert(dst[FM6_FP_FC] == src[FM6_FP_FC]);
            }
            for (j = 0; j < 4; ++j) {
                int rate = (int)src[FM6_FP_R1 + j] - meg;
                assert(dst[FM6_FP_R1 + j] == (rate < 0 ? 0 : rate));
            }
            assert(dst[FM6_FP_KVS] == 7);
        }
    }
    assert(memcmp(fm.patch_buf[fm.patch_seen], base, FM6_FP_SIZE) == 0); /* EDIT never mutates stored patch */

    /* MLVL and DTUN must both alter the rendered signal, not just UI state. */
    {
        fm6_t dry, edited;
        float a[128], b[128];
        uint32_t i;
        int differs = 0;
        fm6_init(&dry);
        fm6_init(&edited);
        assert(fm6_patch_factory(&dry, 0));
        assert(fm6_patch_factory(&edited, 0));
        fm6_edit_set(&edited, 2, 63);
        fm6_edit_set(&edited, 6, 127);
        fm6_note_on(&dry, 60, 100);
        fm6_note_on(&edited, 60, 100);
        fm6_render(&dry, a, 128);
        fm6_render(&edited, b, 128);
        for (i = 0; i < 128; ++i)
            if (a[i] != b[i]) { differs = 1; break; }
        assert(differs);
    }

    /* Out-of-range values are clamped at the publication boundary. */
    fm6_edit_set(&fm, 1, 99);
    fm6_note_on(&fm, 61, 100);
    assert(fm.edit[1] == 7);
    assert(fm.effective_fb == 7);
}


static void test_mod_lfo_zero_depth_is_exact_noop(void)
{
    unsigned destination;
    for (destination = X0X_LFO_PITCH; destination <= X0X_LFO_AMP; ++destination) {
        fm6_t base, zero;
        float a[512], b[512];
        uint32_t i;
        fm6_init(&base);
        fm6_init(&zero);
        assert(fm6_patch_factory(&base, 0));
        assert(fm6_patch_factory(&zero, 0));
        fm6_mod_lfo_set(&zero, 91, 0, X0X_LFO_SQUARE, (uint8_t)destination, 1);
        fm6_note_on(&base, 60, 110);
        fm6_note_on(&zero, 60, 110);
        fm6_render(&base, a, 512);
        render_chunks(&zero, b, 512);
        for (i = 0; i < 512; ++i)
            assert(a[i] == b[i]);
    }
}

static void test_mod_lfo_pitch_timbre_and_chunking(void)
{
    fm6_t dry, pitch, timbre, amp, split;
    float a[512], b[512], c[512], d[512], amp_out[512];
    uint8_t patch[FM6_FP_SIZE];
    uint32_t i;
    int pitch_diff = 0, timbre_diff = 0, amp_diff = 0;

    fm6_default_patch_copy(patch);
    patch[FM6_FP_ALG] = 0; /* one carrier with active modulators */
    for (i = 0; i < 6u; ++i)
        patch[i * FM6_FP_OP + FM6_FP_AMS] = 3u;
    fm6_init(&dry);
    fm6_init(&pitch);
    fm6_init(&timbre);
    fm6_init(&amp);
    fm6_init(&split);
    fm6_patch_set(&dry, patch);
    fm6_patch_set(&pitch, patch);
    fm6_patch_set(&timbre, patch);
    fm6_patch_set(&amp, patch);
    fm6_patch_set(&split, patch);
    fm6_mod_lfo_set(&pitch, 64, 127, X0X_LFO_SQUARE, X0X_LFO_PITCH, 1);
    fm6_mod_lfo_set(&timbre, 64, 127, X0X_LFO_SQUARE, X0X_LFO_TIMBRE, 1);
    fm6_mod_lfo_set(&amp, 64, 127, X0X_LFO_SQUARE, X0X_LFO_AMP, 1);
    fm6_mod_lfo_set(&split, 77, 83, X0X_LFO_SINE, X0X_LFO_PITCH, 1);
    fm6_note_on(&dry, 60, 110);
    fm6_note_on(&pitch, 60, 110);
    fm6_note_on(&timbre, 60, 110);
    fm6_note_on(&amp, 60, 110);
    fm6_note_on(&split, 60, 110);
    fm6_render(&dry, a, 512);
    fm6_render(&pitch, b, 512);
    fm6_render(&timbre, c, 512);
    fm6_render(&amp, amp_out, 512);
    render_chunks(&split, d, 512);
    for (i = 0; i < 512; ++i) {
        if (a[i] != b[i]) pitch_diff = 1;
        if (a[i] != c[i]) timbre_diff = 1;
        if (a[i] != amp_out[i]) amp_diff = 1;
        assert(isfinite(d[i]));
        assert(isfinite(amp_out[i]));
    }
    assert(pitch_diff);
    assert(timbre_diff);
    assert(amp_diff);
    assert(amp.mod_lfo.destination == X0X_LFO_AMP);
    assert(pitch.mod_lfo.destination == X0X_LFO_PITCH);
    assert(timbre.mod_lfo.destination == X0X_LFO_TIMBRE);
    {
        fm6_t whole;
        float e[512];
        fm6_init(&whole);
        fm6_patch_set(&whole, patch);
        fm6_mod_lfo_set(&whole, 77, 83, X0X_LFO_SINE, X0X_LFO_PITCH, 1);
        fm6_note_on(&whole, 60, 110);
        fm6_render(&whole, e, 512);
        for (i = 0; i < 512; ++i)
            assert(d[i] == e[i]);
        assert(split.mod_lfo.phase == whole.mod_lfo.phase);
        assert(split.mod_lfo_value == whole.mod_lfo_value);
    }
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
    test_legacy_patch_lfo_fields_are_ignored();
    test_felucca_edit_macro_layer();
    test_mod_lfo_zero_depth_is_exact_noop();
    test_mod_lfo_pitch_timbre_and_chunking();
    puts("FM6 six-voice part, shared LFO Pitch/Timbre/AMP, legacy-field compatibility, zero-depth identity and partitioning: ok");
    return 0;
}
