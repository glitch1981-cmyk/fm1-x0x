## 2026-12-16 — first linked three-part image and FM6 HAL cleanup

- The linker now completes after PERF's three scenarios were changed to reuse one pattern buffer: image 356,232 B, RAM .data+.bss 96,928 / 98,304 B, POOL 335,856 / 344,064 B. RAM headroom is 1,376 B and POOL headroom is 8,208 B.
- The remaining build gate flagged two unnecessary volatile-pointer casts in FM6's ordinary RAM byte-copy/zero helpers. Removed volatile qualification; these are normal memory buffers, not MMIO.
- FM6 DSP host tests pass on the three-part UI cleanup commit. The full build and full regression suite must pass on the HAL cleanup commit before firmware is considered ready.

## 2026-12-16 — right-size the PERF benchmark and include FM6

- Replaced three resident benchmark patterns with one reusable pattern. PERF now builds each scenario only after the previous playback has stopped, preserving all three measurements while releasing two complete pattern buffers from RAM.
- Replaced the obsolete "ALL FIVE" scenario name with "ALL THREE" and made that scenario exercise FM6; the worst-case scenario now drives dense six-note FM6 chords as well as the 909.
- Updated stale five-part and breakbeat descriptions. This is a RAM ownership change in the diagnostic benchmark, not a change to the 909 or 303 DSP.
- Target build and the full scenario regression are required to confirm the new memory map and the benchmark state transitions.

## 2026-12-16 — remove stale mixer glide slots

- The first clean three-part firmware link exposed a six-row `mix_glide` initializer still attached to the reduced three-part `MIX_PARTS` array. The compiler warned about excess initializers; the linker reported a 144-byte RAM overflow.
- Reduced the initializer to the three live parts (909, 303, FM6). This removes exactly three unused six-control glide rows (144 bytes) and eliminates the out-of-bounds initializer rather than hiding the linker diagnostic.
- Rebuild required to verify the RAM boundary and produce a fresh map; no claim of a successful link yet.

## 2026-12-16 — single-303 integration fixes

- Updated the performance-pattern initializer and keyboard-recording lookup to the one-part 303 model.
- Removed the stale sample-editor service call from the FM-1 main loop; the editor source and implementation are not part of this branch's source tree.
- These are compile/integration cleanups only. Full firmware build and memory map remain unverified until CI completes.

## 2026-12-16 — full instrument-removal audit checkpoint

- Re-read the active engine, sequencer, pattern, project, UI, boot, editor, host simulator, build and test sources before changing the instrument model.
- Confirmed that 808, 303B and BREAK are coupled to positional pattern/track IDs, MIDI routing, project serialization, UI operations and host scenarios; cleanup must be coordinated rather than implemented by hiding UI pages or merely dropping DSP objects.
- Recorded target symbol sizes from the corrected JieLi objdump diagnostics: 808 state 3,652 B, BREAK state 6,284 B, 909 state 7,532 B, FM6 state 2,960 B, FX state 17,956 B, and delay buffer 176,400 B. Baseline link still overflows RAM by 18,744 B and POOL by 12,144 B.
- Documentation-only checkpoint. No source behavior, instrument code, project schema or memory placement changed.

## 2026-12-16 — correct JieLi objdump symbol parsing

- Replaced the brittle regular-expression parser with token-based section detection for `.bss` and `.pool` symbol rows; JieLi/GNU symbol columns are variable-width.
- Expanded the no-match diagnostic to include up to 30 non-empty symbol-table lines and the line count, so a format mismatch is visible in CI.
- Fixed diagnostic line endings. Diagnostic-only: no instrument, DSP, audio-buffer, or memory-layout changes.

## 2026-12-16 — robust RAM/POOL symbol diagnostics

- Made `objdump -t` symbol parsing tolerant of JieLi/GNU spacing and section variants.
- Emit a short raw-format preview when no symbols match, so the next CI failure identifies the actual toolchain output.
- Diagnostic-only; no firmware behavior or memory ownership changes.

# Changelog

## 2026-12-16 — use bundled objdump for memory symbol diagnostics

- Replaced the unavailable `common/bin/nm` call with the JieLi toolchain's bundled `common/bin/objdump -t` symbol table, which reports object symbol sizes and section ownership.
- Diagnostic-only; no firmware behavior or memory layout changed.

## 2026-12-16 — symbol-level linker memory diagnostics

- On a RAM/POOL link failure, the build now follows the largest map contributors into their object files and prints the largest zero-initialized symbols. This identifies the specific buffers to optimize without guessing or changing instrument features.
- No firmware behavior or memory layout changed; this is diagnostic-only.

## 2026-12-16 — linker memory diagnostics

- The firmware linker now writes `build/x0x.map`. When RAM or POOL overflows, the build prints the largest contributing input sections so the next memory reduction can target the actual owners.

## 2026-12-16 — FM6 host-test trigger coverage

- Added the top-level `firmware/src/dsp/fm6.c` adapter to the FM6 host workflow path filters. Changes to the adapter now run the engine-level FM6 host test as well as the isolated DSP tests.

## 2026-12-16 — FM6 adapter target libc compatibility

- Removed the target `<string.h>` dependency from `dsp/fm6.c`; the adapter now uses bounded byte-copy and byte-zero helpers for its fixed-size patch and state buffers.
- The helpers use explicit volatile destination stores to prevent the freestanding target compiler from lowering these operations back into unavailable libc calls.
- This follows the earlier `project.c` patch-copy fix. Full target build is being rerun; host DSP tests remain a separate check.

## 2026-12-16 — FM6 project patch copy and target libc compatibility

- Removed the unavailable target `<string.h>` dependency from the unity-built project module; its only use was `memmove` when publishing an FM6 patch.
- Replaced that call with a bounded 155-byte staging copy, preserving overlap-safe behavior when the source aliases the project patch.
- LFO design remains one shared instance per FM6 part with the original waveform, rate, delay and key-sync behavior; no unnecessary rewrite was made.
- Target build is being rerun to expose any subsequent integration issues.

All project changes are recorded here. Development takes place only on the `work` branch.

## 2026-12-15 — Project-owned FM6 voice persistence

- Added the 155-byte FM6 patch to `sound_t`, persisted inside the existing `OBJ_SOUND` object; no new flash object ID was consumed.
- `engine_sound_defaults()` supplies the generated INIT patch and `engine_apply_sound()` publishes the saved project patch to FM6.
- Added project APIs to select factory patches and sanitize/publish edits while retaining the sanitized bytes in the project.
- Bumped `PROJ_SND_REV` to 8 and added a compile-time object-size fit assertion. Previous sound-object layouts fall back to defaults; legacy project import is intentionally not preserved.
- GitHub Actions run `49660708729` passed all FM6 DSP/part/generator tests and the source-level project-persistence wiring check.
- The factory browser, patch editor, operator pages/macros and UI dirty/save flow remain outstanding; no full project or target build is claimed.

## 2026-12-15 — FM6 shared mixer, sends and peak meter

- Added a sixth mixer-only source at `T_MIX` voice index 5 while preserving the existing five sequencer part IDs.
- Expanded mixer glide and peak-meter arrays to six sources; FM6 now uses the common level/pan/reverb-send/delay-send path and meter.
- Extended the MIX UI with a sixth FM6 strip and black-key selection for its four mixer controls.
- GitHub Actions run `49660033095` passed the isolated FM6 DSP/part tests and the structural engine/mixer/UI/build wiring check.
- FM6 is not yet a sequencer part and is not included in the sequencer mute mask. Full platform-dependent engine compilation and target firmware build remain outstanding.

## 2026-12-15 — FM6 X0X engine wiring check and RAM footprint

- Added a structural host check for the `engine.c` FM6 render/MIDI/patch/profiler hooks, public APIs, PERF label and optimized target build registration.
- Expanded FM6 CI run `49658673529` passed on `3051d9894dbc1485204915900548d272fcea98ca`, including all DSP, generator, six-voice part and engine-wiring checks.
- Host compiler footprint: `fm6_voice_t` 296 bytes, `fm6_voice_slot_t` 408 bytes, `fm6_t` 2960 bytes. This supersedes the earlier approximate 244-byte voice estimate; target ABI and memory placement remain unmeasured.
- The structural wiring check is not a full `engine.c` compile. No target firmware build or hardware validation is claimed.

## 2026-12-15 — FM6 live MIDI integration in X0X engine

- Added the FM6 part state and mono scratch buffer to `engine.c`; initialized it with the audio engine and render it inside each audio subspan.
- Mixed FM6 centered into the shared dry buses before FX; added the `PR_FM6` profiler stage and PERF label.
- Added queued live note-on/off/all-notes-off APIs, factory/custom patch publication APIs and USB/DIN MIDI input routing on zero-based channel 5 by default (configurable/disableable).
- Added `dsp/fm6.c` to optimized target DSP compilation.
- Replaced the provisional 1/6 scale with Felucca-Engines `VOICE_FS=24000` and the original Q24 output conversion. Hardware calibration remains outstanding.
- Sequencer pattern integration, mixer controls/sends/meters, patch persistence/editor, MIDI channel persistence and full target build remain outstanding. Host CI does not compile the platform-dependent `engine.c`.

## 2026-12-15 — FM6 standalone six-voice part renderer

- Added `firmware/src/dsp/fm6.h` / `fm6.c`: six-voice allocation/stealing, note events, INIT/eight factory patches, patch sanitization and two-buffer patch publication.
- Connected the per-voice arbitrary-span frames and part-shared LFO clock into a mono renderer with feedback continuity and per-voice DC blocking.
- Added a host test for factory patch loading, polyphony, note events, patch publication and irregular-span partition invariance.
- Added factory patch generation to `tools/build.py` and `dsp/fm6.c` to the optimized DSP units.
- GitHub Actions run `49657762112` passed: all FM6 primitive tests, both table/patch generators, and the integrated six-voice renderer test compiled and passed with strict host warnings.
- The part is still not wired to X0X `engine.c`, sequencer, mixer, UI or project persistence. The current 1/6 polyphonic output normalization is provisional and needs comparison with Felucca's output wrapper and FM-1 gain staging; no target build or device calibration is claimed.

## 2026-12-15 — FM6 isolated host tests passed

- GitHub Actions run `49656757637` passed on commit `355f1442209cc1e3fdc973bdf02f64169348c1cd`.
- Seven FM6 C host tests compiled with C99, `-O2 -Wall -Wextra -Werror` and passed: span/algorithms, amplitude+pitchenvelope, LFO, pitch, voice control, part clock and voice-frame/event-cut.
- The standalone FM6 table generator executed and its Python array-size/scalar checks passed.
- The first run caught an invalid test expectation across an attack-to-decay transition; the test was narrowed to assert monotonicity within the attack stage, then the complete isolated workflow passed.
- This does not claim full upstream-core parity, full project suite, target build, FM-1 resource measurements or hardware validation.

## 2026-12-15 — FM6 host-test workflow

- Added `.github/workflows/fm6-host.yml` to compile/run the isolated FM6 C tests and validate the standalone FM6 table generator on `work` pushes or manual dispatch.
- The workflow is scoped to DSP host tests and does not replace the complete project test suite or target firmware build.
- Workflow file is active in GitHub Actions. A run has not yet appeared in the Actions runs API, so no test result is claimed.

## 2026-12-15 — Standalone FM6 lookup-table generation

- Added `tools/gen_fm6_tables.py` to generate the exact FM6 SINE, Exp2, LFO delta, detune and fine-pitch tables plus the fixed-point FM6 scalar constants.
- Integrated the generator into `tools/build.py generate()`; no Felucca-Engines submodule or runtime floating-point math is required.
- Added `tests/host/fm6_tables_test.py` to check generated table dimensions and constants, and registered it in `tests/run_tests.sh`.
- Generator source was reviewed against the pinned Felucca and Felucca-Engines formulas; it has not been executed here. The generated header is not yet consumed by a production FM6 translation unit.

## 2026-12-15 — FM6 part clock and per-voice span frame adapter

- Added `firmware/src/dsp/fm6_part_clock.h` for a part-shared 32-sample LFO clock with explicit split boundaries and immediate note-on LFO reset/value refresh.
- Added `firmware/src/dsp/fm6_voice_frame.h` to prepare per-voice control targets once per frame and render arbitrary consecutive spans using the span renderer.
- Added a mid-frame cut that commits the exact rendered phase/gain at an event offset; documented that it must precede a fresh note initialization so pre-event phase state is not lost.
- Added host tests for part clock reset/ticks and per-voice partial-frame cut/completion; registered both in `tests/run_tests.sh`.
- Audio-engine integration must still split at part and voice frame boundaries and sequencer events. Amp ramp/DC processing, voice allocation, patch handoff, mixer/profiler integration and target validation remain outstanding. Tests have not been run.

## 2026-12-15 — FM6 per-voice control preparation

- Added `firmware/src/dsp/fm6_voice.h` assembling the envelope and pitch primitives into per-voice FM6 state.
- Ported note initialization, fresh/retrigger state handling, six operator envelope/base-pitch setup, note key transitions, per-frame pitch/AM LFO modulation, operator frequency/level targets and carrier-aware voice retirement.
- Kept the frame scheduler, arbitrary-span render cursor, part LFO scheduling, patch handoff and audio mixer integration outside this module.
- Added `tests/host/fm6_voice_test.c` and registered `fm6-voice` in `tests/run_tests.sh`.
- No production engine integration or target build is claimed; tests have not been run. The target compiler must establish actual voice-state RAM size.

## 2026-12-15 — FM6 part-shared LFO and fixed-point pitch primitives

- Added `firmware/src/dsp/fm6_lfo.h` with six LFO waveform modes, patch-driven rate/delay reset, key sync and delay-ramp transitions. The caller owns one LFO per part and samples it once per 32-sample control frame.
- Added `firmware/src/dsp/fm6_pitch.h` with the Felucca 155-byte voice patch offsets, Exp2/frequency conversion, note log-frequency, ratio/fixed operator pitch, detune/fine and keyboard/velocity/breakpoint scaling helpers.
- Kept generated table inputs explicit; no Felucca-Engines dependency was added.
- Added `tests/host/fm6_lfo_test.c` and `tests/host/fm6_pitch_test.c`; registered both in `tests/run_tests.sh`.
- These are isolated primitives, not yet a complete FM6 voice adapter. Tests have not been run and no target build or full-core parity is claimed.

## 2026-12-15 — FM6 fixed-point pitch and scaling primitives

- Added `firmware/src/dsp/fm6_pitch.h` with Felucca-derived patch offsets, Exp2/frequency conversion, note log-frequency, ratio/fixed operator pitch, detune/fine, velocity, keyboard-rate and breakpoint/curve scaling helpers.
- Kept generated-table dependencies explicit rather than importing Felucca-Engines or assuming generated headers exist.
- Added `tests/host/fm6_pitch_test.c` and registered `fm6-pitch` in `tests/run_tests.sh`.
- The pitch helpers are not yet assembled into a complete voice-control or audio path; tests have not been run and no target build is claimed.

## 2026-12-15 — FM6 part-shared LFO primitives

- Added `firmware/src/dsp/fm6_lfo.h` with the original six LFO waveform modes, rate/delay reset, key sync and delay-ramp state transitions.
- Corrected and verified the Felucca voice-patch offsets for LFS, LFD, LKS and LFW.
- Kept the LFO explicitly part-shared; callers must advance it once per 32-sample control frame, not once per voice.
- Added `tests/host/fm6_lfo_test.c` and registered `fm6-lfo` in `tests/run_tests.sh`.
- LFO primitives are not yet connected to the FM6 voice adapter; tests have not been executed and no full-core parity or target build is claimed.

## 2026-12-15 — FM6 amplitude and pitch envelope primitives

- Added `firmware/src/dsp/fm6_envelope.h` with the integer amplitude-envelope and pitch-envelope state machines adapted from the pinned Felucca FM6 core.
- Preserved the 32-sample envelope cadence, static-stage counters, rate/level curves, key-down/key-up transitions and pitch-envelope unit scaling.
- Added host transition tests in `tests/host/fm6_envelope_test.c` and registered `fm6-envelope` in `tests/run_tests.sh`.
- This is an isolated DSP control layer; patch decoding, LFO, operator calculations, voice lifecycle and audio integration remain outstanding. Tests have not been run in this environment.

## 2026-12-15 — FM6 independent algorithm reference test

- Added a separate full-frame reference implementation to `tests/host/fm6_span_test.c`, with an independent copy of all 32 routing rows and the upstream 32-sample operator, bus and feedback update loops.
- Changed the all-algorithm partition test to compare the arbitrary-span renderer against this independent reference, checking output samples and final feedback state for every algorithm and chunk size 1–32.
- This reference covers the algorithm/operator layer only; it is not a compilation of the complete upstream core and does not cover note envelopes, pitch envelope, LFO, patch decoding or the engine wrapper.
- The test has not been executed in this environment; no host-suite pass or target build is claimed.
- Updated the FM6 arbitrary-span plan with the new test scope and remaining validation gates.

## 2026-12-15 — FM6 upstream operator-renderer audit

- Compared the X0X span helper with `hugelton/Felucca` `fm6_core.c` at pinned commit `f5b8b5d84fa322ec662f8918d78701a7366345d9`.
- Verified the 32 algorithm rows byte-for-byte and confirmed matching threshold, bus routing/presence, add/replace, feedback selection, feedback delay update order, Q24 phase wrap, gain ramp, sine interpolation and operator arithmetic.
- Inspected upstream note initialization, key transitions, envelope/pitch/LFO control, operator frequency/level preparation and voice-retirement logic; recorded the exact responsibilities for the next adapter layer.
- Clarified that current host tests still lack an independently compiled upstream golden-render comparison; no full-core parity, host-suite pass, target build, or FM-1 CPU/RAM result is claimed.
- Updated `docs/plans/2026-12-15-fm6-arbitrary-span-renderer.md` with source references, verified equivalences and remaining acceptance gates.

## 2026-12-15 — FM6 UI, patch and CPU requirements

- Recorded the three operator-editing pages, eight non-destructive FM6 macros, project-owned patch requirements and Felucca's SysEx patch formats.
- Recorded Felucca's estimated FM6 CPU cost (~4.5% per voice, ~27% for six held voices by its own estimate); actual combined X0X target load remains unmeasured.
- Set the first FM6 milestone to one DX7 part, factory voices, an editable project-owned patch, operator editing and persistence. Defer the 32-voice flash bank/editor command family until core integration and SysEx voice tests pass.
- No firmware or DSP source code was changed.

## 2026-12-15 — X0X/FM6 timing and integration audit

- Mapped the X0X sequencer sink, pattern structures, audio ISR, live-note command queue, variable-length render spans, mixer/sends/meters and optimized build units.
- Identified a critical timing mismatch: Felucca FM6 renders fixed 32-sample blocks, while X0X splits rendering at sample-accurate sequencer events into arbitrary spans. A direct copy would not work; the FM6 DSP must be adapted without quantizing note events.
- Recorded the required FM6 lookup-table generation, six-voice memory budget, ISR ownership rules, note-off/panic handling and integration sequence in the migration plan.
- No firmware or DSP source code was changed.

## 2026-12-15 — Felucca FM6 and sequencer source audit

- Located the actual FM6 implementation in `hugelton/Felucca`, not `felucca-bsp`; the latter is the hardware/BSP layer. `Felucca-Engines` also does not contain FM6.
- Identified `firmware/src/eng_fm6.c` (GPL-3.0-only) and `firmware/src/fm6_core.c` (Apache-2.0, integer-C msfa/Dexed core), plus the FM6 editor, operator UI, patch storage, bank storage, generated patches, and dedicated tests.
- Confirmed the FM6 implementation provides six-operator FM, 32 algorithms, six voices per part, a 155-byte voice model, 128-byte packed voices, and tested single-voice / 32-voice SysEx paths. Full DX7 compatibility still requires variant/behavior verification.
- Confirmed Felucca uses one generic sequencer for all instruments; FM6 is connected through ordinary note events and engine callbacks. There is no separate FM6-only sequencer to transplant.
- X0X already has its own sample-accurate shared sequencer and transport. Its sink currently lacks a generic melodic note part, so integration requires adding a DX7 note/gate/velocity event path rather than importing Felucca's entire sequencer.
- Recorded the engine adapter boundary, ISR/command-queue risks, source paths, test coverage, and licensing obligations in the migration plan.
- No source code or upstream repository was modified; this was a read-only source audit.

## 2026-12-15 — Reuse-first DX7 integration scope

- Clarified that this is not a rewrite of the existing X0X instruments: retain the current TB-303 A and TR-909 engines.
- Remove only the unwanted 808, TB-303 B, and Break components after dependency mapping.
- Felucca is a read-only source for its already-working DX7/FM6 engine and associated sequencer; isolate and adapt those components into X0X instead of implementing a new DX7 engine.
- Keep X0X as the sole development base and reuse its FM-1 controls, interface, shared transport, mixer, FX, MIDI, and platform services.
- No legacy X0X project files need to be preserved or imported. Define a clean project format for DX7 + one TB-303 + TR-909; continue verifying system settings, backup integrity, and platform storage.
- Updated `docs/plans/2026-12-15-dx7-303-909-migration.md` to reflect this reuse-first approach.

## 2026-12-15 — Architecture audit and migration plan

- Completed a first-pass reference map across the audio engine, sequencer, pattern model, project persistence, UI, startup loop, sample editor, build graph, and regression tests.
- Confirmed that UI and persistence depend heavily on positional part IDs; the new part model and project migration must be designed before deleting engines.
- Identified the current overload guard as 303/808-specific; it must be reworked for DX7 rather than carried over unchanged.

- Added `docs/plans/2026-12-15-dx7-303-909-migration.md`.
- Mapped the current coupling across the build, DSP/audio engine, sequencer/pattern model, project persistence, UI, tests/assets, and platform/update foundation.
- Recorded the required cleanup and integration order, including a clean new project format with no legacy X0X project import.
- No firmware, DSP, UI, sequencer, storage, or platform code was changed.
- Full baseline build/test has not yet been run; target toolchain and SDK prerequisites must be confirmed.

## 2026-12-15 — Project baseline and repository rules

- Established `glitch1981-cmyk/fm1-x0x` as the sole firmware project foundation.
- Reserved `main` as an unchanged copy of the upstream X0X baseline.
- Designated `work` as the only development branch.
- Restricted all repository writes and commits to this repository and its `work` branch.
- Other repositories may be consulted as references only; do not modify them.
- Before removing or replacing components, map dependencies and verify the build and tests.
- Record each logical change here and commit it separately.
- Target instrument set: existing X0X TB-303 A and TR-909 plus the existing Felucca DX7/FM6 engine and sequencer, integrated with shared transport, mixer, effects, MIDI, and project storage.

This entry records project policy and scope; no instrument engines or firmware components have been changed.

## 2026-12-15 — FM6 arbitrary-span renderer design

- Inspected the Felucca FM6 operator kernels and confirmed that their 32-sample assumption affects phase advancement, gain interpolation, envelope progression, and control updates—not just the public render wrapper.
- Specified a persistent 32-sample control-frame adapter that renders arbitrary subranges without resetting control cadence or moving sequencer events.
- Defined sample-accurate mid-frame note-on/note-off behavior, phase/feedback continuity, partition-invariance tests, event-offset tests, and FM-1 CPU/RAM acceptance gates.
- Added `docs/plans/2026-12-15-fm6-arbitrary-span-renderer.md`.
- No firmware/DSP source code was changed; no build or firmware tests were run.

## 2026-12-15 — FM6 control-frame design correction

- Rechecked the Felucca call order: `fm6_block()` advances the part-shared LFO once per block, while `fm6_note_compute()` advances each voice's envelopes and operator targets once per block.
- Refined the arbitrary-span design to use persistent per-voice 32-sample frames and a separate per-part LFO clock. This avoids resetting unaffected voices when a note event occurs mid-frame.
- Defined note-on and note-off to restart only the affected voice's control-frame origin at the exact sequencer event sample; boundary-aligned events remain comparable to the original Felucca renderer.
- Specified offset/count operator kernels that preserve the original 32-sample integer gain-ramp rounding, phase advancement, feedback state, and algorithm-bus semantics.
- Superseded the initial shared-frame sketch with `docs/plans/2026-12-15-fm6-arbitrary-span-renderer.md`.
- No firmware/DSP source code was changed. A local checkout/build could not be run in this execution environment; the GitHub repository was inspected through its API.


## 2026-12-15 — FM6 X0X audio-engine boundary audit

- Verified the exact X0X `render_sub()` integration point: variable spans up to 256 samples, shared dry/send buses, per-part mix glides, meters, and a separate profiler stage.
- Specified a dedicated preallocated mono FM6 scratch buffer and six-voice state in the audio engine; identified the existing overload guard as insufficient for FM6 unless its CPU budget is incorporated.
- Located the existing host DSP test harness (`tests/run_tests.sh`, `tests/host/`) and recorded that FM6 tests and runner registration do not yet exist.
- Kept this milestone isolated: no sequencer, pattern, project format, UI, part-ID, or instrument-removal changes before the standalone FM6 DSP tests pass.
- Updated the FM6 arbitrary-span plan. No firmware/DSP source code was changed and no build/tests were run.


## 2026-12-15 — FM6 span gain helper and host test

- Added an isolated helper for the original 32-sample FM6 operator gain ramp, preserving the rounded delta and repeated-addition sequence when seeking to an arbitrary frame offset.
- Added a host test covering all chunk sizes from 1 to 32 and all frame offsets across rising, falling, zero, and large integer ramps; registered it in `tests/run_tests.sh`.
- Compiled and ran the standalone C test locally with strict warnings; it passed. This is a helper-level test only, not an FM6 audio/core or firmware test.
- The helper is not yet connected to FM6 operators. No sequencer, UI, project format, storage, or instrument-removal changes were made.


## 2026-12-15 — FM6 arbitrary-span operator kernel

- Added a non-feedback FM6 operator kernel that renders an arbitrary subrange of the original 32-sample frame while preserving the original gain-ramp rounding, per-sample update order, phase wrap, modulation input, and add/replace behavior.
- Extended the FM6 host test to compare segmented calls with a synthetic full-frame reference for every two-way split and chunk sizes 1–32; linked the test with `libm` for its generated sine table.
- This is a kernel-level test only. It does not yet cover feedback, algorithm buses, envelopes, LFO, the complete Felucca core, or target firmware. The production engine is unchanged.


## 2026-12-15 — FM6 feedback operator span kernel

- Added a feedback-operator subrange kernel that preserves the upstream two-sample feedback delay state across sequential arbitrary-span calls and matches the upstream per-sample update order.
- Added a separate full-frame reference loop and partition tests for chunk sizes 1–32, checking every output sample and final feedback state.
- The helper remains isolated: no FM6 algorithm-bus/core adapter or production audio-engine integration yet. No test execution or target firmware build is claimed in this commit.


## 2026-12-15 — FM6 six-operator algorithm span renderer

- Added all 32 upstream algorithm routing rows and a six-operator span renderer with two local modulation buses.
- Preserved per-algorithm bus presence/add semantics and feedback routing; operator frame origins remain stable across subrange calls.
- Added all-algorithm partition-invariance tests for chunk sizes 1–32, including feedback delay state.
- This remains a DSP helper layer, not a complete FM6 core adapter. No upstream golden-render comparison, test execution, or target build is claimed.

## 2026-12-16 — Restore complete host-test coverage

- Restored the TB-3PO reference comparison test that was still invoked by the sequencer test runner.
- Removed the orphaned host WAV-slot/IMA-ADPCM loader, which no longer has slot storage or a command path in the single-instrument project.
- Linked the FM6 DSP implementation into the MIDI CC host test, matching the engine's retained FM6 implementation.
- Firmware build passed on the preceding CI run; the full host suite is being rerun after these test-harness corrections.

## 2026-12-16 — Correct FM6 host and MIDI CC routing

- Linked the retained FM6 DSP implementation into the host simulator, resolving its missing FM6 symbols.
- Made FM6's MIDI CC role accept only its four mixer controls; MIX MIDI CH aliases 102–104 are no longer misread as FM6 controls.
- Kept the regression expectation at 67 mapped CCs for the retained 909, 303, FM6 mixer and master/mix map.

- Added a direct regression check that FM6 never claims the MIX MIDI CH part-level CC aliases 102–104.
