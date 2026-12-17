/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X audio engine: the three parts, the mixer, the send FX and the master, driven by
 * the sequencer. engine_render() runs in the audio ISR; everything else is called
 * from the main loop and reaches the ISR only through the command queue, so the
 * engines' state is only ever touched by one context.
 *
 * Parameters are addressed as (target, voice, index) -> pot value, the same triple
 * the UI pages, the project file and the command queue use:
 *   T_909           voice = track 0..10, or DR_KIT (= 11) for the kit
 *   T_303           voice = 0 (303)
 *   T_FX            fxbus.h params (reverb, delay, master drive / comp), 16 a voice: param k is voice
 *                   k / 16, index k % 16 (voice 0: the first 16; voice 1: TAPE, and those added since)
 *   T_MIX           voice = part 0..2: Level, Rev send, Dly send (2 = FM6) (drums: on top of the per-voice sends)
 *   T_MST           voice 0: master filter + limiter
 */
#pragma once
#include <stdint.h>
#include "../dsp/x0x_param.h"
#include "../seq/sequencer.h"
#include "../seq/motion.h"

enum { T_909, T_303, T_FX, T_MIX, T_MST, NTARGETS };
#define T_PROB NTARGETS                /* a lane's pseudo-target: a step's chance, 5..100 % (not in sound_t);
                                        * voice = part << 4 | drum track (0 on the 303 and FM6) */
enum { PART_909, PART_303, PART_FM6, NPARTS };
#define MIX_PARTS NPARTS
#define MIX_FM6 PART_FM6
/* T_MIX, per part: level, reverb send, delay send, pan (64 = centre) */
enum { MX_LEVEL, MX_REV, MX_DLY, MX_PAN, MX_NPARAMS };
#define NVOICES_MAX 12                 /* a drum machine: 11 tracks + the kit */
#define NPARAMS_MAX 16                 /* params per (target, voice) */
#define FX_VOICE(k) ((k) / NPARAMS_MAX)   /* T_FX's voice and index of fxbus.h's parameter k */
#define FX_INDEX(k) ((k) % NPARAMS_MAX)

/* the sound of a project: every pot of every engine, mirrored here by the main loop */
typedef struct {
    uint8_t v[NTARGETS][NVOICES_MAX][NPARAMS_MAX];
    uint8_t fm6_patch[155];             /* the project-owned six-operator voice */
    int8_t fm6_edit[7];                 /* Felucca sound EDIT macros: ALG..DTUN */
    uint8_t fm6_own_patch[155];          /* independent OWN source; factory selection never overwrites it */
    uint8_t fm6_slot;                    /* 0..7 = F1..F8, 8 = OWN; banks are not implemented */
    uint8_t fm6_lfo_rate;                 /* optional additive LFO: 0..127, default 64 */
    uint8_t fm6_lfo_depth;                /* 0..127; zero is an exact DSP no-op */
    uint8_t fm6_lfo_wave;                 /* 0 sine, 1 triangle, 2 square */
    uint8_t fm6_lfo_dest;                 /* 0 pitch, 1 timbre, 2 amp */
    uint8_t b303_lfo_rate, b303_lfo_depth, b303_lfo_wave, b303_lfo_dest;
    uint8_t d909_lfo_rate, d909_lfo_depth, d909_lfo_wave, d909_lfo_dest;
} sound_t;

extern seq_t seq;                      /* the sequencer (its pattern pointer is the project's) */
/* render stages (the PERF screen): 909, 303, FX, MASTER, SEQ, FM6 */
enum { PR_909, PR_303, PR_FX, PR_MST, PR_SEQ, PR_FM6, ENG_PROF_N };
extern volatile uint32_t eng_prof[ENG_PROF_N], eng_prof_frames;
void engine_motion_enable(int on);                          /* off: lanes do not play (the PERF test) */
void engine_motion_reset(void);                             /* lanes replaced (undo): knobs to their own values */
/* overload guard (engine.c): the platform reports each block's load after rendering it */
void engine_load(uint32_t pct, uint32_t frames);           /* ISR, after engine_render */
void engine_guard_enable(int on);                           /* off: full quality always (the PERF test) */
int engine_guard_active(void);
float engine_fx_dl_wb(void);                                /* ping-pong: an echo's share on the other side */
int engine_fx_dl_ping(void);                                /* ping-pong on (PING WIDTH above 0) */
extern volatile uint32_t eng_guard_count;                   /* times it engaged (PERF screen) */
extern volatile uint8_t eng_step[NTRACKS];   /* playheads for the UI */
extern volatile uint16_t eng_peak[MIX_PARTS];   /* part meters, Q15, decaying (UI) */
extern volatile uint8_t eng_hit[NKIT][NDRUM]; /* each drum track's last hit, 255 = full velocity (the UI lets it fall) */
#define SCOPE_N 256u
extern int16_t eng_scope[SCOPE_N];     /* the last output samples, for the screen */
extern volatile uint32_t eng_scope_w;

void engine_init(pattern_t *patterns, song_t *song, lane_t *lanes, const sound_t *base);
void engine_render(int32_t *out_lr, uint32_t n);   /* ISR: n stereo frames, 24-bit in int32 */

/* parameter descriptors (UI) */
int engine_nvoices(int target);
int engine_nparams(int target, int voice);
const x0x_param_t *engine_param(int target, int voice, int i);
const char *engine_voice_name(int target, int voice);

/* main loop -> ISR */
void engine_set(int target, int voice, int i, int value);   /* queued; the sound_t mirror is the caller's */
void engine_out_loud(int on);          /* 1: the output at the codec's full scale (6 dB hotter than Felucca's) */
void engine_usb_full(int on);          /* 1: engine_render at full level, engine_volume the MASTER knob after */
void engine_volume(int32_t *out_lr, uint32_t n);   /* ISR, after engine_render (and the USB tap) */
void engine_apply_sound(const sound_t *s);                  /* queue every value (load, init) */
void engine_sound_defaults(sound_t *s);                     /* each engine's power-on values */
void engine_sound_centre_drum_pans(sound_t *s);             /* every drum voice's PAN (its last pot) to centre */
void engine_drum(int kit, int voice, float vel);            /* play now (keys) */
void engine_bass_on(int part, int note, int accent, int slide);
void engine_bass_off(int part);
void engine_fm6_note_on(int note, int velocity); /* DX7/FM6 live note input */
void engine_fm6_note_off(int note);
void engine_fm6_all_notes_off(void);
void engine_fm6_midi_channel(int channel); /* 0-15, 0xFF disables live MIDI input */
int engine_fm6_factory(int index); /* main loop: publish one of the eight factory patches */
void engine_fm6_patch_set(const uint8_t patch[155]);
void engine_fm6_edit_set(int index, int value);
void engine_fm6_lfo_set(uint8_t rate, uint8_t depth, uint8_t waveform, uint8_t destination);
void engine_lfo_set(int part, int voice, uint8_t rate, uint8_t depth,
                    uint8_t waveform, uint8_t destination);
void engine_fm6_patch_copy(uint8_t patch[155]);
int engine_fm6_factory_patch(int index, uint8_t patch[155]);
/* motion (seq/motion.h): lanes play into the engine, never into the sound_t mirror */
int engine_motion_part(int target, int voice);              /* the part a parameter's lane follows */
int engine_motion_value(int lane);                          /* what the lane plays now, -1 none */
void engine_motion_rec(int lane);                           /* record a pass from the next step */
void engine_motion_hold(int lane);                          /* the knob wins for a pass */
float engine_gr_db(void);                                   /* master compressor gain reduction (UI meter) */
void engine_master_format(int i, char *buf);                /* a master pot in its unit */
/* MIDI CC (the fixed map: docs/MANUAL.md section 16). A role is a part (PART_*), its CCs on its own channel,
 * or CC_ROLE_MIX: the mixer, the FX and the master, on MIX MIDI CH */
enum { CC_OUT_OFF, CC_OUT_KNOBS, CC_OUT_ALL };
#define CC_ROLE_MIX NPARTS
void engine_cc_config(int mode, int mix_ch);               /* CC OUT; MIX MIDI CH 0-15, SEQ_CH_OFF = none */
int engine_cc_chan(int role);                               /* the role's channel 0-15, SEQ_CH_OFF = none */
int engine_cc_param(int role, int cc, int *t, int *v, int *i);   /* what the CC sets: 1, its pot; 0 nothing */
int engine_cc_of(int t, int v, int i, int *role);           /* the CC a pot sends (never an alias), -1 none */
int engine_cc_send(int t, int v, int i, int val);           /* main loop: the pot's CC out (CC OUT on, room
                                                             * left for the notes): packets sent */
int engine_cc_take(uint32_t *pkt);                          /* main loop: a CC that came in (USB-MIDI), 0 none */
int engine_cc_echo(uint32_t pkt);                           /* 1: a CC the lanes just sent (ALL), come back */
