/* SPDX-License-Identifier: GPL-3.0-only */
/* Host tests for the offline 808 MAP groove generator. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../../firmware/src/seq/drum_gen.h"
#include "../../firmware/src/dsp/drum808.h"

static const int target[DG_CHANNELS] = {D8_BD, D8_SD, D8_CH, D8_OH};
static const int lengths[] = {16, 32, 48, 64};

static void fill_unrelated(dpart_t *d)
{
    int v, s;
    for (v = 0; v < NDRUM; v++) {
        if (v == D8_BD || v == D8_SD || v == D8_CH || v == D8_OH) continue;
        for (s = 0; s < NSTEPS; s += (v % 5) + 2)
            sm_set(d->hit[v], s);
    }
}

static void assert_preserved(const dpart_t *a, const dpart_t *b)
{
    int v, s, unrelated;
    assert(a->len == b->len);
    assert(a->rate == b->rate);
    assert(!memcmp(a->rsv, b->rsv, sizeof a->rsv));
    for (v = 0; v < NDRUM; v++) {
        if (v != D8_BD && v != D8_SD && v != D8_CH && v != D8_OH)
            assert(!memcmp(a->hit[v], b->hit[v], sizeof a->hit[v]));
        for (s = a->len; s < NSTEPS; s++)
            assert(sm_get(a->hit[v], s) == sm_get(b->hit[v], s));
    }
    for (s = a->len; s < NSTEPS; s++)
        assert(sm_get(a->accent, s) == sm_get(b->accent, s));
    for (s = 0; s < a->len; s++) {
        unrelated = 0;
        for (v = 0; v < NDRUM; v++)
            if (v != D8_BD && v != D8_SD && v != D8_CH && v != D8_OH)
                unrelated |= sm_get(a->hit[v], s);
        if (unrelated)
            assert(sm_get(a->accent, s) == sm_get(b->accent, s));
    }
}

static int same_targets(const dpart_t *a, const dpart_t *b)
{
    int i;
    for (i = 0; i < DG_CHANNELS; i++)
        if (memcmp(a->hit[target[i]], b->hit[target[i]], sizeof a->hit[0])) return 0;
    return 1;
}

static void test_new_and_preservation(void)
{
    int li, style, ch;
    for (li = 0; li < (int)(sizeof lengths / sizeof lengths[0]); li++) {
        for (style = 0; style < DG_NSTYLES; style++) {
            dpart_t d = {0}, before;
            drum_gen_cfg_t cfg = {0xACE1u, 0xACE1u, 0, {72, 42, 68, 42}, {0, 0, 0, 0}};
            drum_gen_edit_t edit;
            int result;
            d.len = (uint8_t)lengths[li];
            d.rate = RATE_16;
            fill_unrelated(&d);
            for (ch = 0; ch < NSW; ch++) d.accent[ch] = 0xA55AA55Au;
            before = d;
            cfg.style = (uint8_t)style;
            result = drum_gen_new(&d, &cfg, &edit);
            assert(result == DG_CHANGED || result == DG_UNCHANGED);
            assert(!memcmp(&d, &before, sizeof d)); /* prepare must be read-only */
            assert(cfg.rng == 0xACE1u && cfg.map_seed == 0xACE1u && cfg.style == style);
            assert(!memcmp(cfg.fill, (uint8_t[]){72,42,68,42}, sizeof cfg.fill));
            assert(!memcmp(cfg.offset, (uint8_t[]){0,0,0,0}, sizeof cfg.offset));
            drum_gen_apply(&d, &cfg, &edit);
            assert_preserved(&before, &d);
            for (ch = 0; ch < DG_CHANNELS; ch++) {
                int hits = 0, step;
                for (step = 0; step < d.len; step++) hits += sm_get(d.hit[target[ch]], step);
                assert(hits > 0); /* every generated lane contributes at every supported length */
            }
        }
    }
}

static void test_styles_differ(void)
{
    dpart_t out[DG_NSTYLES];
    int style, ch, different = 0;
    for (style = 0; style < DG_NSTYLES; style++) {
        drum_gen_cfg_t cfg = {0xBEEF, 0xBEEF, (uint8_t)style, {72,42,68,24}, {0,4,0,2}};
        drum_gen_edit_t edit;
        memset(&out[style], 0, sizeof out[style]);
        out[style].len = 64;
        assert(drum_gen_new(&out[style], &cfg, &edit) == DG_CHANGED);
        drum_gen_apply(&out[style], &cfg, &edit);
    }
    for (style = 1; style < DG_NSTYLES; style++)
        if (!same_targets(&out[0], &out[style])) different++;
    assert(different == 2);
    for (ch = 0; ch < DG_CHANNELS; ch++)
        assert(target[ch] >= 0);
}

static void test_zero_fill(void)
{
    dpart_t d = {0};
    drum_gen_cfg_t cfg = {0x3456, 0x3456, DG_TECHNO, {72,42,68,0}, {0,0,0,0}};
    drum_gen_edit_t edit;
    int step;
    d.len = 16;
    assert(drum_gen_new(&d, &cfg, &edit) == DG_CHANGED);
    for (step = 0; step < d.len; step++)
        assert(!sm_get(edit.hit[DG_OPEN_HAT], step));
}

static void test_short_and_invalid_lengths(void)
{
    dpart_t d = {0}, before;
    drum_gen_cfg_t cfg = {0x2468, 0x2468, DG_TECHNO, {72,42,68,42}, {0,0,0,0}};
    drum_gen_edit_t edit;
    int result;
    d.len = 1;
    d.rate = RATE_16;
    fill_unrelated(&d);
    before = d;
    result = drum_gen_new(&d, &cfg, &edit);
    assert(result == DG_CHANGED || result == DG_UNCHANGED);
    drum_gen_apply(&d, &cfg, &edit);
    assert_preserved(&before, &d);
    d.len = 0;
    assert(drum_gen_new(&d, &cfg, &edit) == DG_INVALID);
    d.len = NSTEPS + 1;
    assert(drum_gen_new(&d, &cfg, &edit) == DG_INVALID);
}

static void test_mutate(void)
{
    dpart_t d = {0}, before;
    drum_gen_cfg_t cfg = {0x1234, 0x5678, DG_BREAKBEAT, {72,42,68,24}, {0,4,0,2}};
    drum_gen_edit_t edit;
    int result;
    d.len = 64;
    assert(drum_gen_new(&d, &cfg, &edit) == DG_CHANGED);
    drum_gen_apply(&d, &cfg, &edit);
    before = d;
    result = drum_gen_mutate(&d, &cfg, &edit);
    assert(result == DG_CHANGED || result == DG_UNCHANGED);
    assert(!memcmp(&d, &before, sizeof d));
    if (result == DG_CHANGED) {
        drum_gen_apply(&d, &cfg, &edit);
        assert_preserved(&before, &d);
        assert(!same_targets(&before, &d));
    }
}

int main(void)
{
    test_new_and_preservation();
    test_styles_differ();
    test_zero_fill();
    test_mutate();
    test_short_and_invalid_lengths();
    puts("808 MAP generator: styles, 16/32/48/64-step lengths, read-only preparation,");
    puts("four target lanes, unrelated voices, shared accents and MUTATE invariants passed");
    return 0;
}
