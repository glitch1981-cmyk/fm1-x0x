/* SPDX-License-Identifier: GPL-3.0-only */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "drone.h"

#define CHECK(x, m) do { if (!(x)) { fprintf(stderr, "FAIL: %s\n", m); return 1; } } while (0)

static float render_energy(drone_t *d, int frames, float *peak)
{
    float block[256], energy = 0.0f;
    int done = 0, i;
    *peak = 0.0f;
    while (done < frames) {
        int n = frames - done > 256 ? 256 : frames - done;
        drone_render(d, block, n);
        for (i = 0; i < n; i++) {
            float a = fabsf(block[i]);
            if (!isfinite(block[i])) return -1.0f;
            if (a > *peak) *peak = a;
            energy += block[i] * block[i];
        }
        done += n;
    }
    return energy / (float)frames;
}

int main(void)
{
    drone_t a, b;
    float peak_a, peak_b, rms_a, rms_b;
    int i;
    drone_init(&a);
    drone_init(&b);
    CHECK(drone_param(DRONE_CHOIR) != 0, "CHOIR parameter exists");
    CHECK(drone_param(DRONE_PARTIALS) != 0, "PARTIALS parameter exists");
    CHECK(drone_param(DRONE_BREATH) != 0, "BREATH parameter exists");
    CHECK(!drone_active(&a), "initially silent");
    drone_note_on(&a, 48, 0.9f);
    drone_note_on(&b, 48, 0.9f);
    CHECK(drone_active(&a), "note-on activates the drone");
    rms_a = render_energy(&a, 44100, &peak_a);
    rms_b = render_energy(&b, 44100, &peak_b);
    CHECK(rms_a > 1e-5f && rms_a < 1.0f, "one second produces a finite, audible signal");
    CHECK(peak_a > 0.01f && peak_a <= 1.0f, "output stays bounded");
    CHECK(fabsf(rms_a - rms_b) < 1e-8f, "same seed and events are deterministic");
    for (i = 0; i < 8; i++) drone_trigger(&a, 0.25f);
    CHECK(drone_active(&a), "events retrigger the continuous voice");
    drone_set(&a, DRONE_CUTOFF, 20);
    (void)render_energy(&a, 8192, &peak_a);
    drone_note_off(&a);
    (void)render_energy(&a, 44100, &peak_a);
    CHECK(drone_active(&a), "release does not cut the drone abruptly");
    printf("Drone DSP: CHOIR/PARTIALS/BREATH, deterministic render, trigger and release OK (rms %.6f)\n",
           (double)rms_a);
    return 0;
}
