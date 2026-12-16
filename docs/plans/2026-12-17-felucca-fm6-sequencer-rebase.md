# Felucca FM6 and sequencer rebase assessment

Date: 2026-12-17
Target repository: glitch1981-cmyk/fm1-x0x
Target branch: work

## Decision

Treat upstream Felucca as the behavioral and DSP reference, and stop extending the current partial FM6 reimplementation until it has been compared against the complete upstream engine.

The user's FM-1 hardware test reported that FM6 sounds dirty/distorted and that both controls and sequencer workflow are inconvenient. This is a failed hardware acceptance test. Do not interpret passing unit tests or CI as evidence of audio fidelity.

## Upstream source inspected

Repository: https://github.com/hugelton/Felucca
Default branch: main
Relevant upstream files:
- firmware/src/eng_fm6.c — complete Felucca FM6 engine wrapper, patch/macro handling, voice allocation hooks, per-block LFO, modulation and render path.
- firmware/src/fm6_core.c — original integer FM6 synthesis core.
- firmware/src/seq.c — Felucca keyboard, arpeggiator, sequencer, transport, clock and note-event scheduling.
- firmware/src/audio.c — I2S/codec audio ISR and final Q15-to-24-bit output path.
- firmware/src/voice.c — shared voice allocation and engine lifecycle contracts.
- firmware/src/fx.c — mix order, sends, buses, master processing and per-part rendering.
Felucca separates firmware/BSP, engine, and HAL components; inspect their exact pinned revisions before copying code.

## Current FM1-X0X implementation boundary

Current branch contains a custom FM6 adapter in firmware/src/dsp/fm6.c and helper headers:
- fm6_voice.h
- fm6_voice_frame.h
- fm6_envelope.h
- fm6_pitch.h
- fm6_span.h
- fm6_part_clock.h

The current wrapper is not the same thing as the complete upstream eng_fm6.c integration. It has its own voice lifecycle, note allocation, frame scheduling, LFO clock and float output conversion. These are all possible sources of behavioral mismatch and must be checked against upstream, not presumed equivalent.

Current sequencer is custom X0X code in firmware/src/seq/sequencer.c, pattern.c and tb3po.c. It has its own track model and event sink. Upstream Felucca seq.c is a substantially broader transport/sequence system, with per-part timing and note event generation. It cannot be dropped in unchanged because its track, song, parameter and engine interfaces differ.

## Required investigation and implementation order

### 1. Establish an upstream golden reference
- Pin the exact Felucca main commit and submodule revisions used for comparison.
- Build a host-side reference harness for upstream fm6_core.c / eng_fm6.c where feasible.
- Render known factory and test patches at identical note, velocity, sample rate and event positions.
- Compare sample buffers numerically (peak, RMS, DC, clipping count, waveform error), not by ear alone.
- Add tests for all 32 algorithms, feedback, fixed/ratio mode, velocity, pitch EG, amplitude EG, LFO waves/delay/key sync, note-off and retrigger.
- Preserve licensing and attribution notices when importing upstream code.

### 2. Replace partial FM6 behavior with the upstream engine contract
- Prefer porting the complete upstream FM6 core and wrapper behavior over maintaining parallel approximations.
- Adapt only the host boundary: voice/event callbacks, memory placement, audio block size, clock source and output format.
- Match upstream note-on/off, retrigger, voice-steal, envelope cadence, LFO cadence, modulation, macro/patch handling and DC treatment.
- Keep the FM6 engine isolated from the TR-909 and remaining 303.
- Do not change output gain to hide distortion until the source of clipping/overrange is identified.

### 3. Trace the complete FM6 signal path on FM-1
Instrument or test each stage:
- operator output and algorithm bus accumulation;
- feedback state;
- per-voice output and polyphonic sum;
- conversion from upstream integer format to X0X mixer format;
- part gain/pan/sends;
- master bus and final DAC scaling.
Check integer overflow, saturation/wrap, float headroom and repeated gain. Confirm sample-rate assumptions: upstream FM6 uses its own voice-rate constants and block cadence, while FM-1 audio hardware has its own exact I2S/CTL configuration.

### 4. Rebase sequencer behavior on Felucca's proven timing/event model
- Study upstream seq.c and its dependencies (clock, pattern/song structures, note scheduling, swing, polymeter, gate/tie, MIDI clock).
- Extract/adapt the transport and deterministic event scheduler rather than copying the whole UI/application layer.
- Preserve the existing X0X instrument set and map its three musical parts to the new scheduler.
- Ensure sample-accurate note-on/off offsets reach FM6; test ties, retriggers, tempo changes, swing, stop/start and external clock.
- Design FM-1 button/knob workflow separately around the device's actual controls. Do not inherit Felucca screen/UI assumptions.

### 5. Acceptance gates before another firmware release
- Full upstream-vs-port golden render tests pass within explicitly documented tolerances.
- No arithmetic overflow/clipping in internal FM6 stages for supported patches and polyphony.
- Measured CPU and RAM headroom on target; current last build had very little RAM margin, so no memory-heavy change without measurement.
- Sequencer timing/event tests pass, including event offsets and note lengths.
- New .fwsc package built only after the above gates; user then tests it on the physical FM-1.

## Non-goals / constraints
- Do not restore the removed 808, Break or second 303.
- Do not alter TR-909 or the remaining 303 while diagnosing FM6.
- Do not redesign the UI before documenting the engine and sequencer control contract.
- Do not claim physical hardware validation unless the user has actually tested the build.

## Explicit sequencer requirement (user clarification, 2026-12-17)

The current X0X sequencer is not accepted as the final workflow: the user finds it inconvenient. Sequencer work is a first-class project requirement alongside FM6, not a later optional polish task. The target is Felucca's sequencing behavior and workflow, adapted to the FM-1 controls and the retained three-part instrument set.

### Upstream behavior to study and preserve where applicable
- 64-step patterns with a clear 16-step page/bank and cursor/playhead behavior.
- Independent per-part length, division/rate, swing and gate; one transport with deterministic per-part scheduling.
- Step entry and live recording, including clear separation between edit cursor and playing position.
- Pattern selection/cueing, chaining and song/section playback/recording.
- Per-part mute, drum-lane hit/accent editing, and clear LED feedback for active steps, beats, cursor and playhead.
- Direction/play modes where supported by the part, plus probability/conditions, ratchets, ties/slides and timing offsets where meaningful for the retained drum, 303 and FM6 parts.
- Stable start/stop/continue, internal/external MIDI clock and tempo behavior.

### FM-1 adaptation constraints
- Do not transplant Felucca's full four-synth-track UI or assume its display/key matrix exists on FM-1.
- Map the behavior onto the retained parts only: TR-909, one 303 and FM6.
- Make common operations direct and discoverable on the FM-1 panel; avoid essential hidden button chords and deep menu navigation.
- Preserve the master-volume control. Use the available navigation/SEL, top-row and 12-button controls, Oct +/- and encoders according to the existing FM-1 hardware map.
- Show the edit cursor, current playhead, selected part/pattern, transport state and step accents clearly. Editing a step must not silently move the playhead or vice versa.
- Destructive clear/reset actions require an explicit confirmation or the already-agreed deliberate hold gesture; they must not change instrument sound settings.
- Keep sequencer storage/project compatibility under test. Do not discard existing pattern content or silently reinterpret old data.

### Implementation gate
First complete a behavior map comparing upstream `seq.c`, `ui_input.c`, `ui.c` and relevant tests against X0X `sequencer.c`, `pattern.c` and its UI. Then port the scheduler/event semantics and redesign the FM-1 interaction flow. Add host tests for step entry, cursor/playhead separation, bank changes, per-part timing, swing, gate/tie, pattern cues, song transitions, transport and MIDI clock before any release build.
