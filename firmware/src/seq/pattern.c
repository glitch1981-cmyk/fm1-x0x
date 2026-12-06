/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X pattern defaults. */
#include "pattern.h"
#include "tb3po.h"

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
    p->grids.x = 128;
    p->grids.y = 128;
    p->grids.randomness = 0;
    p->grids.density[0] = 128;
    p->grids.density[1] = 128;
    p->grids.density[2] = 128;
    p->grids.seed = (seed_a ^ seed_b) & 0xFFFFu;
    if (!p->grids.seed)
        p->grids.seed = 0x21u;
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
    p->drone.len = 16;
    p->drone.rate = RATE_16;
    for (i = 0; i < NSTEPS; i++) {
        p->drone.note[i] = 48;
        p->drone.velocity[i] = 100;
    }
}
