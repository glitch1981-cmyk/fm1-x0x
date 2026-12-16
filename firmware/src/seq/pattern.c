/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X pattern defaults. */
#include "pattern.h"
#include "tb3po.h"

void pattern_init(pattern_t *p, uint32_t seed_a, uint32_t seed_b)
{
    uint32_t i, b;
    (void)seed_b;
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
        tb3po_defaults(&bp->gen, seed_a);
        for (i = 0; i < NSTEPS; i++) {
            bp->step[i].note = (uint8_t)(12 * (bp->gen.base_oct + 1) + bp->gen.root);
            bp->step[i].flags = G_REST;
        }
    }
    p->fm6.len = 16;
    p->fm6.rate = RATE_16;
    p->fm6.dir = DIR_FWD;
    p->fm6.transpose = 24;
    for (i = 0; i < NSTEPS; ++i) {
        uint32_t n;
        for (n = 0; n < FM6_CHORD_NOTES; ++n)
            p->fm6.step[i].note[n] = 0xffu;
        p->fm6.step[i].velocity = 100;
        p->fm6.step[i].gate = 192;
    }

}
