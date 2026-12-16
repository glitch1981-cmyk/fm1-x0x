/* SPDX-License-Identifier: GPL-3.0-only */
/* 909 stereo pan regression: centred output matches mono bit for bit; hard-left leaves right empty. */
#include <stdio.h>
#include <string.h>
#include "drum909.h"

#define N 256
static int fails;
static void check(int ok, const char *what)
{
    printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
    fails += !ok;
}
static drum909_t mono_engine, stereo_engine;

int main(void)
{
    static float d[N], r[N], y[N], l[N], rr[N], r2[N], y2[N];
    int b, i, v, same = 1, quiet = 1, loud = 0;
    drum909_init(&mono_engine);
    drum909_init(&stereo_engine);
    for (b = 0; b < 300; b++) {
        if (b % 25 == 0)
            for (v = 0; v < DR_NUM; v++) {
                drum909_trigger(&mono_engine, v, 1.0f);
                drum909_trigger(&stereo_engine, v, 1.0f);
            }
        memset(d, 0, sizeof d); memset(r, 0, sizeof r); memset(y, 0, sizeof y);
        memset(l, 0, sizeof l); memset(rr, 0, sizeof rr); memset(r2, 0, sizeof r2); memset(y2, 0, sizeof y2);
        drum909_render(&mono_engine, d, r, y, N);
        drum909_render_st(&stereo_engine, l, rr, r2, y2, N);
        same &= !memcmp(d, l, sizeof d) && !memcmp(d, rr, sizeof d) &&
                !memcmp(r, r2, sizeof r) && !memcmp(y, y2, sizeof y);
    }
    check(same, "909 centred: stereo == mono, bit for bit");
    drum909_init(&stereo_engine);
    drum909_set(&stereo_engine, DR_SD, drum909_nparams(DR_SD) - 1, 0);
    drum909_pan_settle(&stereo_engine);
    for (b = 0; b < 40; b++) {
        if (b == 0)
            drum909_trigger(&stereo_engine, DR_SD, 1.0f);
        memset(l, 0, sizeof l); memset(rr, 0, sizeof rr);
        memset(r2, 0, sizeof r2); memset(y2, 0, sizeof y2);
        drum909_render_st(&stereo_engine, l, rr, r2, y2, N);
        for (i = 0; i < N; i++) {
            quiet &= rr[i] == 0.0f;
            loud |= l[i] > 0.01f || l[i] < -0.01f;
        }
    }
    check(quiet && loud, "hard left: signal on left, nothing on right");
    printf(fails ? "drum pan: %d FAILED\n" : "drum pan: ok\n", fails);
    return fails != 0;
}
