/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdio.h>
#include "pattern.h"

int main(void)
{
    pattern_t p;
    uint32_t seed = 0x1234ABCDu;
    pattern_init(&p, 11u, 22u);
    assert(p.brk.rsv[0] == BRK_DG_MAGIC);
    assert(p.brk.rsv[1] == BRK_DG_VERSION);
    assert(p.brk.set[BRK_DG_DENSITY] == 62);
    assert(p.brk.set[BRK_DG_COMPLEXITY] == 34);
    assert(p.brk.set[BRK_DG_GROOVE] == 22);
    assert(p.brk.set[BRK_DG_EVOLUTION] == 28);
    assert(pattern_darkgen_migrate(&p, seed) == 0);

    /* A pre-generator project has no marker. Its old BREAK settings are
     * intentionally replaced with safe defaults, while its struct footprint stays fixed. */
    p.brk.rsv[0] = p.brk.rsv[1] = 0;
    p.brk.set[0] = 99;
    assert(pattern_darkgen_migrate(&p, seed) == 1);
    assert(pattern_darkgen_seed(&p.brk) == seed);
    assert(p.brk.set[BRK_DG_DENSITY] == 62);
    assert(p.brk.set[BRK_DG_COMPLEXITY] == 34);
    assert(p.brk.set[BRK_DG_GROOVE] == 22);
    assert(p.brk.set[BRK_DG_EVOLUTION] == 28);
    assert(pattern_darkgen_migrate(&p, seed + 1u) == 0);
    assert(sizeof(brkpart_t) == 36u);

    puts("darkgen pattern storage: ok");
    return 0;
}
