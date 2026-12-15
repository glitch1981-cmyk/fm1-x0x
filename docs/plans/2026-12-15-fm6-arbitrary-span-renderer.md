# FM6 arbitrary-span renderer design

Date: 2026-12-15
Status: design gate; no DSP implementation yet.

## Problem confirmed from source

The X0X audio engine calls `render_sub()` with the exact distance to the next sequencer event. `engine_render()` repeatedly renders those spans and advances the sequencer at the boundary. A span can be shorter than 32 samples.

Felucca's FM6 core is not merely optimized for 32 samples: its DSP state transitions are defined around `FM6_N == CTL == 32`. The operator kernels iterate exactly 32 samples, advance phase by `freq << 5`, interpolate gain over 32 samples, and envelope/control updates consume 32 samples per call. The Felucca wrapper also rejects render lengths other than 32.

Consequently, padding a short X0X span to 32, rounding events to a 32-sample boundary, or restarting the core on each span would change timing or audio state and is not acceptable.

## Required behavior

- X0X remains the owner of sample-accurate event scheduling.
- FM6 note-on and note-off take effect at the exact sample where the sequencer splits the render.
- The FM6 control-rate cadence remains anchored to a continuous 32-sample timeline; a render call boundary must not reset that cadence.
- Operator phase, feedback history, amplitude envelopes, pitch envelope, LFO phase/delay, and gain interpolation must be continuous across any number of arbitrary render spans.
- A render span may be 1..256 samples and may cross one or more FM6 control boundaries.
- No allocation, blocking, or main-loop patch mutation occurs in the audio ISR.

## Proposed implementation: persistent 32-sample control frame

Do not make the FM6 control rate depend on X0X render-call sizes. Give each voice/part persistent control-frame state:

1. A control-frame position in the range 0..31, shared by the FM6 part so all active voices remain aligned.
2. At the start of a control frame, update envelope/pitch-envelope/LFO control values exactly once, using the existing 32-sample update semantics.
3. Snapshot each operator's starting and target gain for this frame, plus the frequency/control values used during the frame.
4. Render only the requested subrange up to either the X0X span end or the next 32-sample boundary, whichever comes first.
5. For each operator, evaluate the existing linear gain ramp at the subrange's absolute frame offsets. Start phase at the saved phase plus frequency times the frame offset; advance phase only by the number of samples actually rendered.
6. Preserve the two FM algorithm buses and their initialization/add semantics for each rendered subrange. Feedback history must advance sample-by-sample and remain continuous between subranges.
7. At position 32, commit the operator end gains and begin the next control frame. Continue until the caller's requested span is consumed.

This requires refactoring the operator kernels and algorithm renderer to accept `offset` and `count`, rather than assuming `FM6_N`. The current `fm6_note_compute()` combines control updates with a full-block render; split it into (a) control-frame preparation and (b) arbitrary subrange rendering. Preserve the original 32-sample path as a reference/test mode.

## Event semantics

- A note-on at an arbitrary sample must update note allocation and initialize/retrigger the voice at that exact point. Its first generated sample is the event sample, not the next control-frame boundary.
- A note-off must switch the operator and pitch envelopes at the exact event sample. The envelope's control-rate progression may retain the existing 32-sample update cadence, but release state must be marked at the event boundary and applied to the next rendered sample.
- If note-on/off occurs mid-control-frame, do not reset the frame position or other voices' control-frame state.
- Stop, mute, panic, pattern change, project load, and voice stealing must release/retire the relevant notes without leaving stuck voices.

## Reference and regression tests

Before connecting the sequencer or UI:

1. Render fixed notes/patches through the untouched Felucca 32-sample path and the refactored path in 32-sample calls; compare output samples and final voice state.
2. Render the same material using irregular partitions (including 1, 7, 13, 31, 32, 33, and mixed partitions summing to the same duration); output must match the reference path within a documented fixed-point tolerance.
3. Inject note-on and note-off at every offset 0..31. Confirm the first affected sample and release transition occur at the exact offset.
4. Exercise feedback algorithms, multiple carriers, fixed-frequency and ratio operators, pitch envelope, LFO delay, velocity scaling, retrigger, and voice completion.
5. Test overlapping notes, repeated pitches, voice stealing, panic, stop and all-notes-off.
6. Measure cycles and RAM on FM-1 with one through six voices, then with 303, 909, FX and master active.

## Implementation constraints

- Keep the Apache-2.0 notice and license for `fm6_core.c`; preserve Dexed/msfa attribution and upstream copyright notices.
- Keep Felucca's GPL-3.0-only wrapper attribution where adapted, while implementing an X0X-native adapter rather than importing Felucca app/engine types.
- Do not import Felucca's sequencer or UI framework.
- Do not add a Felucca-Engines dependency solely for the SINE/pitch tables; isolate the minimal licensed table-generation input.
- No X0X source changes are authorized by this design note. The next code change should be a separately testable FM6 DSP module and host-side tests.

## Acceptance gate

The adapter is ready for sequencer integration only when arbitrary-span rendering is partition-invariant against the 32-sample reference, event offsets are sample-accurate, and host tests pass. Do not change the X0X sequencer to accommodate the FM6 block size.
