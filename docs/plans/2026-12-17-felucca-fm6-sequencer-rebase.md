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

## Progress: first Felucca-style cursor slice (2026-12-17)

The behavior comparison is recorded in `docs/audits/2026-12-17-sequencer-comparison.md`.

Implemented in `firmware/src/app/ui.c`:
- One persistent edit cursor shared by the selected 909, 303 and FM6 part; the audio playhead remains independent.
- In SEQ view, PRESETS moves the cursor. SELECT retains its page/list navigation role. PRESETS retains pattern selection outside SEQ.
- OCT +/- navigate all four 16-step banks, preserve the within-bank cursor position and stop at the physical 64-step boundary. Banks remain editable even when the loop length is shorter, preserving X0X's existing ability to enter steps before increasing LEN.
- The cursor is shown on the 909 grid and 303 roll; FM6 uses the same cursor as its selected chord step.
- Part/pattern/length changes cannot leave the cursor outside the 64-step storage range.

Regression coverage:
- `tests/host/emu_test.mjs` exercises cursor movement, all four banks, the 64-step boundary, bank return and playhead/cursor independence.
- `web/emu/build.sh` now builds the actual FM6 source and generated FM6 tables/patches.
- `.github/workflows/fm6-host.yml` runs the emulator regression with a pinned Emscripten SDK and Pillow for font generation.
- Emulator result: 168,021 samples, peak 0.261, maximum difference from host reference 3.05e-5; screen and LEDs rendered.
- Host FM6/sequencer workflow passed.
- Target build and full repository tests passed on `d064bc51c77776fa766a60c3bd7cbccc9847f060` (the build job's tested code commit); package identity FM-1_900, 609,682 bytes. Image 357,340 bytes; RAM .data+.bss 96,952 / 98,304 bytes; pool 335,856 / 344,064 bytes. Firmware package SHA-256: `9f1bd3818a3dc36e0a4a1a8daa2cd03622a9dfc4aaceae46074302b179274390`.
- This is CI/emulator validation only. It is not a physical FM-1 test and does not close the FM6 golden-reference or macro-control gates. Do not issue this package as the next user-installable candidate yet.

### Second interaction slice: 303 cursor step page (2026-12-17)

Implemented in `firmware/src/app/ui.c`:
- Added a dedicated `STEP` page after `SEQUENCE` and `KEYS` for the 303.
- The PRESETS encoder selects the step; the four right encoders edit NOTE, GATE, ACCENT and SLIDE directly without holding a step key.
- Note editing does not leave a preview voice latched; held-step editing retains its original audition behavior.
- Steps prewritten beyond the current loop length are now drawn dimly in the 303 roll rather than being invisible.

Regression coverage:
- The emulator test selects the 303, moves to a cursor step, enters the STEP page, and changes note, gate, accent and slide without pressing/holding a step key.
- Emulator UI job passed: 168,021 audio samples, peak 0.261, max difference from host reference 3.05e-5; screen and LEDs rendered.
- Host FM6/sequencer workflow passed.
- Target build and full repository tests passed on `7aa0253f55ddad53881d3fe2239409225619fcc6`. Package identity FM-1_900, 609,682 bytes; image 358,728 B; RAM .data+.bss 96,952 / 98,304 B; pool 335,856 / 344,064 B. Package SHA-256: `84b6fb4226c67c1a9e472aab14c54b1c4ddeb70d8c2e950727282bfcb17300ee`.
- This remains CI/emulator validation only. No physical FM-1 test has been performed; the package is not an install candidate while FM6 golden-reference and macro-control work remains incomplete.

### Next sequencer work
1. Improve the 909 grid's hit/accent editing and show inactive-but-prewritten steps clearly beyond the current loop length.
2. Audit FM6 chord entry, velocity, gate and slot controls against the shared cursor and make any missing operations direct.
3. Separate 303 step recording from live keyboard recording and verify note entry/advance behavior.
4. Finish pattern cue/chain/song workflow and explicit recording/clear safety.
5. Add emulator and host regressions for every interaction before the next package is offered.


### Validation refresh: FM6 LFO access and current target build (2026-12-17)

Code head: `6ee1e2ee4f15e7609d36d1183db72bf7e79d27f6` on `work`.

- FM6 LFO panel access is now a long-press action on the physical LFO key (600 ms in the emulator regression); a short press retains the existing MIX shortcut. A short press from the MOD LFO page returns to MIX. This avoids breaking the existing MIX interaction.
- Host FM6 DSP tests passed in workflow `50107984764`.
- FM-1 browser emulator UI regression passed in workflow `50107984764`.
- AC79 target build and repository tests passed in workflow `50107986138`; artifact checksum and build-provenance verification also passed.
- Target package identity: `FM-1_900`, `x0x.fwsc` 609,682 B. Image 360,748 B; RAM `.data + .bss` 97,792 / 98,304 B (512 B remaining); DSP pool 335,692 / 344,064 B. The small BSS margin is a constraint: any further static allocation requires a fresh target memory report.
- `x0x.fwsc` SHA-256: `98eb0b89ceb35021fd1dc571de6b21a9e6611dca1a69b92ee77ea05894de3f08`.
- `x0x-app.bin` SHA-256: `4b13ef03b218e099731dec626de82561bac06ac59ec6f3af3a89d30728b3e128`.
- Artifact `packages`: [workflow run 50107986138](https://github.com/glitch1981-cmyk/fm1-x0x/actions/runs/50107986138), artifact ID `17142225709`; ZIP SHA-256: `e8ecd32097895ee7ad79d45e6631f5b7c4e25b40a8cc906cfa1d77d98a4aa86f`.

This is a successful CI build, not a release/flash approval. The FM6 upstream golden-render comparison and remaining feature-parity gates are still open, and no physical FM-1 test has been performed. Do not offer this package as the next install candidate until those gates are closed.

### FM6 sequencer coverage audit

Already covered by host tests:
- Six simultaneous chord notes on one step, shared velocity, gate timing and note-off for every note.
- Replacement by the next step's chord and release on transport Stop.
- FM6 mute isolation and independent part mute bit.
- FM6 part cueing alongside the other parts and external-clock alignment with the 909 transport.

Still requiring direct regression coverage:
- FM6 keyboard recording of multiple notes into one step, including duplicate-note handling and slot wrap/selection.
- Editing an existing chord slot versus adding/removing a note through the shared cursor; preview and release behavior.
- Pattern save/load round-trip for all six note slots, velocity, gate, length, rate, direction and transpose.
- FM6-specific gate behavior under tempo changes, swing, cue/chain/song transitions and stop/continue.

The existing sequencer scheduler already supplies a common sample-timed transport to the 909, 303 and FM6. Keep that scheduler and FM6's six-note chord representation; the required work is to complete and verify FM6's recording/editing workflow, not to replace its polyphonic steps with monophonic 303 NOTE/TIE/REST semantics.

### FM6 keyboard recording regression and target build refresh (2026-12-17)

Code head: `82d540ed4aa0c1e4ac0d8d0636f6c9f174845a15` on `work`.

- Added emulator-visible test hooks for FM6 chord slots, velocity/gate metadata, selected step and REC state.
- Added UI regression coverage for recording simultaneous notes into one step, reusing an existing slot for duplicate pitches, adding further notes without damaging existing slots, filling all six chord slots, and checking default velocity 100 / gate 192.
- Host FM6 DSP and emulator UI workflows passed. Emulator comparison: 168,021 samples, peak 0.261, maximum difference from host 3.05e-5; screen and LEDs rendered.
- AC79 target build and full repository tests passed in workflow `50113609964`; checksum and signed build-provenance verification passed.
- Package identity: `FM-1_900`; `x0x.fwsc` 609,682 B; image 360,748 B; RAM `.data + .bss` 97,792 / 98,304 B (512 B free); DSP pool 335,692 / 344,064 B.
- `x0x.fwsc` SHA-256: `98eb0b89ceb35021fd1dc571de6b21a9e6611dca1a69b92ee77ea05894de3f08`.
- `x0x-app.bin` SHA-256: `4b13ef03b218e099731dec626de82561bac06ac59ec6f3af3a89d30728b3e128`.
- Artifact `packages`: [workflow run 50113609964](https://github.com/glitch1981-cmyk/fm1-x0x/actions/runs/50113609964), artifact ID `17142254563`; ZIP SHA-256: `973362ee89b1521c83523e2210b2060c1ab4ccff77cb5b58157c81e064710071`.
- The package is a CI-verified build artifact, not a release candidate: upstream FM6 golden-render comparison, remaining feature-parity gates and physical FM-1 acceptance are still open.
- RAM margin is only 512 B. Avoid new static allocations; any change to memory layout must be followed by a fresh target memory report.

Next direct FM6 sequencer regressions: live recording while transport is running, editing/removing an individual chord slot, and pattern save/load round-trip for all six notes plus velocity/gate and part timing settings.

### Live FM6 recording while playing: regression and target build (2026-12-17)

Code head: `dc268af1bc7c4621039951be686b4d5a156282aa` on `work`.

- Added a test-only FM6 playhead accessor; no target runtime state or static storage was added.
- Emulator regression starts transport, enables REC during playback, finds a free chord slot on the current FM6 playhead, records a note and verifies it is written to that playing step rather than the independent edit cursor. The edit cursor is checked to remain unchanged.
- Host FM6 DSP and emulator UI workflow `50124557035` passed. Emulator: 168,021 samples, peak 0.261, maximum difference from host 3.05e-5; screen and LEDs rendered.
- AC79 target build, full repository tests and signed provenance/checksum verification passed in workflow `50124557805`.
- Package remains `FM-1_900`, `x0x.fwsc` 609,682 B; image 360,748 B; RAM `.data + .bss` 97,792 / 98,304 B (512 B free); DSP pool 335,692 / 344,064 B.
- Firmware SHA-256 remains `98eb0b89ceb35021fd1dc571de6b21a9e6611dca1a69b92ee77ea05894de3f08`; app binary SHA-256 remains `4b13ef03b218e099731dec626de82561bac06ac59ec6f3af3a89d30728b3e128`.
- Artifact `packages`: [workflow run 50124557805](https://github.com/glitch1981-cmyk/fm1-x0x/actions/runs/50124557805), artifact ID `17149248878`; ZIP SHA-256: `19cc0e0b302c9ca6d141bd1f8b1eeec04b11010ede5dfd6cf4957f3fc739f7da`.
- This is still CI/emulator validation only, not physical FM-1 acceptance or release approval. Upstream golden-render and remaining feature-parity gates remain open.


### FM6 feedback gain-ramp signedness fix and headroom regression (2026-12-17)

- Root cause: `fm6_span_gain_delta()` added the unsigned expression `FM6_SPAN_FRAME >> 1` to a signed negative gain difference. A normal decay from 741455 to 740201 therefore produced +134217689 instead of -39. The feedback operator gain jumped on the following 32-sample frame, causing the observed FM6 digital overload.
- Fix: cast the rounding term to `int32_t` before addition. No FM6 algorithms, factory patch bytes, envelope curves, feedback coefficient, LFO settings or output scale were changed.
- Regression coverage: explicit positive/negative gain-step checks; a pinned Felucca core differential test for all 32 algorithms and full/segmented blocks; and a pre-master headroom sweep of all eight factory patches at velocity 127.
- Post-fix host result: all eight factory patches pass the Felucca-derived single-voice ceiling 1.464844. Worst single-note peak 0.686698; worst six-note chord peak 3.033005. The prior broken build reached 23.43 single-voice and 115.67 six-voice peaks.
- Host + emulator workflow `50152980319` passed on commit `ca789359331dd693811ebb97961e53e7137f3c04`; host tests include the negative-ramp and headroom regressions. FM6 core differential test also passed.
- AC79 build and full repository test workflow `50152876194` passed on the actual signed-ramp fix commit `534d5bdff8cd60de003af4ecb0d509f37a0b8dad`. Build metrics: image 371368 B; RAM `.data + .bss` 97816 / 98304 B (488 B free); DSP pool 335700 / 344064 B; package 609682 B, identity `FM-1_900`. Package SHA-256: `22f1cf8ef9c557a26c683ec7ec22ec594c9106b06ecb4ca2c3cba768d31f39e8`; app binary SHA-256: `f418f4976c375f69327e9f943dfe1684a560575074f5cc1ec2fcafa845f2de55`. Build artifact ID `17162607164`, ZIP SHA-256 `f6c2521858f4d50cf2c09611d0c627f8ac199987d9f47e6221301333f26742eb`.
- A second full target build/test run `50152981353` completed successfully on the later test-integrated commit `ca789359331dd693811ebb97961e53e7137f3c04`. It reran the complete repository suite with the negative-ramp and headroom regressions included. Package SHA-256 remained `22f1cf8ef9c557a26c683ec7ec22ec594c9106b06ecb4ca2c3cba768d31f39e8`; final artifact ID `17161484471`, ZIP SHA-256 `203779c0a0729a70e8e8d72c47ab0480ecf76a610d2fc857220a1cb2db6531ca`. The build is suitable for physical-device validation, not yet a release approval.
- Physical FM-1 listening/controls test remains open. The package is a candidate for on-device validation, not a release approval. The full end-to-end Felucca engine golden render remains open beyond the verified core-kernel comparison.
