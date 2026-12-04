/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X pattern defaults. */
#include "pattern.h"
#include "tb3po.h"

static const uint8_t BRK_DEFAULTS[BRK_NSET] = {
    25, 60, 20, 50,                   /* complexity, anchor, roll, fill */
    10, 0, 5, 0,                      /* retrig 2x 3x 4x 8x */
    2, 0, 2, 2,                       /* phrase 4 bars, B chance 0, A length 1 bar, B length 1 bar */
};

void pattern_init(pattern_t *p, uint32_t seed_a, uint32_t seed_b)
{
    uint32_t i, b;
    uint8_t *z = (uint8_t *)p;
    for (i = 0; i < sizeof *p; i++)
        z[i] = 0;
    for (i = 0; i < NKIT; i++) {
        p->drum[i].len = 16;
        p->drum[i].rate = RATE_16;
    }
    for (b = 0; b < NBASS; b++) {
        bpart_t *bp = &p->bass[b];
        bp->len = 16;
        bp->rate = RATE_16;
        bp->dir = DIR_FWD;
        bp->transpose = 24;
        tb3po_defaults(&bp->gen, b ? seed_b : seed_a);
        if (b)
            bp->gen.base_oct = 2;     /* 303 B sits an octave above A by default */
        for (i = 0; i < NSTEPS; i++) {
            bp->step[i].note = (uint8_t)(12 * (bp->gen.base_oct + 1) + bp->gen.root);
            bp->step[i].flags = G_REST;
        }
    }
    p->brk.steps = 0;                 /* the break is silent until switched on */
    for (i = 0; i < BRK_NSET; i++)
        p->brk.set[i] = BRK_DEFAULTS[i];
    p->brk.slot_a = 0;                /* retained legacy bytes; old projects still load */
    p->brk.slot_b = 1;
    pattern_darkgen_defaults(p, seed_a ^ (seed_b * 0x9E3779B9u) ^ 0xD4A26B19u);
}

void pattern_darkgen_defaults(pattern_t *p, uint32_t seed)
{
    brkpart_t *b;
    int i;
    if (!p)
        return;
    b = &p->brk;
    if (!seed)
        seed = 0xD4A26B19u;
    b->set[BRK_DG_DENSITY] = 62;
    b->set[BRK_DG_COMPLEXITY] = 34;
    b->set[BRK_DG_GROOVE] = 22;
    b->set[BRK_DG_EVOLUTION] = 28;
    for (i = 0; i < 4; ++i)
        b->set[4 + i] = (uint8_t)(seed >> (8 * i));
    for (i = 8; i < BRK_NSET; ++i)
        b->set[i] = 0;
    b->rsv[0] = BRK_DG_MAGIC;
    b->rsv[1] = BRK_DG_VERSION;
}

int pattern_darkgen_migrate(pattern_t *p, uint32_t seed)
{
    if (!p)
        return 0;
    if (p->brk.rsv[0] == BRK_DG_MAGIC && p->brk.rsv[1] == BRK_DG_VERSION)
        return 0;
    pattern_darkgen_defaults(p, seed);
    return 1;
}

uint32_t pattern_darkgen_seed(const brkpart_t *b)
{
    if (!b)
        return 0xD4A26B19u;
    return (uint32_t)b->set[4] | ((uint32_t)b->set[5] << 8) |
           ((uint32_t)b->set[6] << 16) | ((uint32_t)b->set[7] << 24);
}
