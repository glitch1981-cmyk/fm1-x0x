/* SPDX-License-Identifier: GPL-3.0-only */
#include <math.h>
#include <stdio.h>
#include "clay.h"
#include "drone.h"

int main(void)
{
    clay_config_t cfg;
    clay_state_t st;
    drone_t plain, modded;
    float out[CLAY_MODS], a[256], b[256], diff = 0.0f;
    unsigned block, i;

    clay_defaults(&cfg);
    clay_init(&st, 0x12345678u);
    drone_init(&plain);
    drone_init(&modded);
    drone_note_on(&plain, 48, 0.9f);
    drone_note_on(&modded, 48, 0.9f);

    cfg.global[CLAY_ON] = 1;
    cfg.mod[0][CLAY_DEST] = DRONE_LEVEL;
    cfg.mod[0][CLAY_SHAPE] = CLAY_SH_RAMP;
    cfg.mod[0][CLAY_EUCLID] = 16;
    cfg.mod[0][CLAY_AMOUNT] = 127;
    cfg.mod[0][CLAY_DECAY] = 127;
    cfg.mod[0][CLAY_MOD_RATE] = CLAY_RATE_EIGHTH;

    for (block = 0; block < 500u; ++block) {
        clay_process(&cfg, &st, 120.0f, 256u, out);
        drone_modulate(&modded, DRONE_LEVEL, out[0] * 63.0f);
        drone_render(&plain, a, 256);
        drone_render(&modded, b, 256);
        for (i = 0; i < 256u; ++i) {
            if (!isfinite(a[i]) || !isfinite(b[i])) {
                fprintf(stderr, "FAIL: non-finite Drone output\n");
                return 1;
            }
            diff += fabsf(a[i] - b[i]);
        }
    }
    if (diff < 0.01f) {
        fprintf(stderr, "FAIL: CLAY modulation did not change the Drone signal (diff %.6f)\n", (double)diff);
        return 1;
    }
    printf("CLAY -> Drone modulation path: PASS (difference %.4f)\n", (double)diff);
    return 0;
}
