/* SPDX-License-Identifier: GPL-3.0-only */
/* BREAK part: sequencer-driven Dub Techno generator.
 *
 * The legacy A/B loop slots remain available to the UI as phrase selectors and
 * waveform previews; audio is generated procedurally and does not decode samples.
 * Threading: breaks_set_loop, breaks_set and breaks_live may run in the main loop
 * while breaks_step / breaks_render / breaks_stop run in the audio ISR.
 * Output rate is BRK_FS. Float only, no libm, no allocation. */
#pragma once
#include <stdint.h>
#include "x0x_param.h"
#include "../seq/pattern.h"           /* BRK_* settings order */

#define BRK_FS 44100                  /* output sample rate */

typedef struct {
    const uint8_t *adpcm;   /* IMA ADPCM nibbles, low nibble first, initial predictor 0 / index 0 */
    uint32_t nsamples;      /* decoded samples */
    uint32_t rate;          /* 22050 (or 44100) */
    uint8_t bars;           /* musical length of the loop in bars (the user states it; 1..8) */
} brk_loop_t;

/* indices of breaks_param() past the per-pattern settings */
enum { BRK_LEVEL = BRK_NSET, BRK_PITCH, BRK_FILT, BRK_REV, BRK_DLY, BRK_NPARAM };   /* X0X: FILT (#14) */

typedef struct {
    const uint8_t *adpcm;              /* retained for the existing loop-outline UI */
    uint32_t n;                        /* encoded source sample count */
    volatile uint8_t valid;
    uint8_t gen;
    uint8_t rsv[2];
} brk_bank_t;

/* BB Gen's live performance state (perf.h), reduced to this part's keys */
typedef struct {
    int8_t stack[8];                  /* held chord-degree keys, most recent last */
    uint8_t count;
    uint8_t reverse, half, stutter;   /* momentary macros held */
    float rate_mult;                  /* 0.5 while half speed is held */
    float trig_acc;                   /* half-speed trigger gate accumulator */
} brk_perf_t;

typedef struct breaks {
    brk_bank_t bank[2];               /* legacy A/B slot metadata for UI and phrase choice */
    uint8_t set[BRK_NPARAM];          /* parameter values */

    /* transport / generator (BB Gen's breakbeat_t, tick mode) */
    uint8_t running, engine_bank, render_bank;
    int8_t pending_bank;              /* bank to switch to at the next bar, -1 = none */
    int current_slice;
    int bar;                          /* bar of the latest step */
    int trigger_count;                /* triggers since start or the last bank switch */
    float sp16;                       /* output samples per 16th, from the sequencer */
    float spt;                        /* output samples per trigger */
    int32_t trig_left;                /* samples to a pending mid-16th trigger (1/4 bar length) */
    uint8_t step_on;                  /* this step's enable bit */

    /* retrigger (BB Gen's sub-slice) */
    uint8_t sub_div, sub_count;
    int32_t sub_elapsed;              /* output samples since the trigger */
    float sub_len;                    /* output samples per sub-hit */

    /* gate: the step mask, ramped */
    float gate, gate_to;
    uint8_t quiet;                    /* muted by the mixer */

    /* live keys: written by breaks_live, applied by the ISR side */
    volatile uint16_t keys;
    uint16_t keys_seen;
    brk_perf_t perf;

    /* status of the latest trigger (the UI's readout, and the tests' probe) */
    uint32_t st_trigs;                /* triggers fired since init */
    int8_t st_slice, st_bank, st_div, st_bp;
    uint8_t st_forced;
    int8_t pin;                       /* X0X: the next step's own slice of loop A (breaks_pin), -1 = the generator's */
    uint8_t rsv[2];
    float f_g, f_ic1, f_ic2;          /* X0X: FILTER's state-variable filter */
    /* Compact Dub Techno synth: five chord voices, one bass, kick and noise hat. */
    float dub_phase[5], dub_phase2[5], dub_freq[5], dub_lp[5];
    float dub_env, dub_attack;
    float dub_bass_phase, dub_bass_freq, dub_bass_env;
    float dub_kick_phase, dub_kick_env, dub_hat_env, dub_noise_lp;
    uint32_t dub_noise;
    uint8_t dub_step, dub_chord, dub_phrase, dub_rsv;
} breaks_t;

void breaks_init(breaks_t *b);
void breaks_set_loop(breaks_t *b, int which /*0 = A, 1 = B*/, const brk_loop_t *loop);   /* metadata for phrase A/B and loop preview */
void breaks_step(breaks_t *b, int step16, int bar, float samples_per_16th, int enabled);
void breaks_pin(breaks_t *b, int degree);          /* next sequencer event selects chord degree 0-7; -1 = none */
void breaks_stop(breaks_t *b);
void breaks_live(breaks_t *b, int key, int down);  /* 0-7 chord degree, 8 reverse phrase, 9 half speed, 10 stutter */
void breaks_render(breaks_t *b, float *out, int n);  /* WRITES mono, n <= 256 */
void breaks_set_quiet(breaks_t *b, int quiet);
int breaks_silent(const breaks_t *b);               /* the next render writes zeros */
int breaks_nparams(void);
const x0x_param_t *breaks_param(int i);
void breaks_set(breaks_t *b, int i, int value);
int breaks_get(const breaks_t *b, int i);
float breaks_send(const breaks_t *b, int which);
