# FM6 arbitrary-span renderer — control and event semantics

Date: 2026-12-15
Status: corrected design; supersedes the initial shared-frame sketch where it conflicts with this document.

## Source behavior verified

The Felucca wrapper calls `fm6_block()` once per part block to update the shared LFO, then calls `fm6_render()` once per active voice. Each `fm6_render()` calls `fm6_note_compute()` once. That function advances each operator envelope and the pitch envelope once per control block, computes the operator frequency/level targets, and invokes the 32-sample algorithm renderer.

The operator renderer ramps gain from the previous block value to the new target over exactly 32 samples. Its phase and feedback state are advanced through those 32 samples. The LFO is shared per part and advances once per block. The wrapper rejects any render length other than 32.

Therefore, a single shared global frame cursor is not sufficient to describe every voice after a note event occurs between X0X render boundaries. A note may begin or be released at an arbitrary sample, and its envelope/control frame must be restarted without disturbing the phase or envelope clocks of other active voices.

## Renderer architecture

Use a persistent **per-voice 32-sample control frame**, plus a persistent **per-part LFO control state**.

### Per-voice state

Extend the note/operator state with:
- `frame_pos` in 0..31;
- each operator's `gain_start` and `gain_target` for the current frame;
- the current operator frequency and existing phase/feedback state;
- the current frame's pitch/modulation values needed by the operator renderer.

At the start of a voice frame:
1. Call the existing note-control calculation once: advance its six amplitude envelopes and pitch envelope, and calculate each operator's frequency and target level.
2. Save each operator's previous output gain as `gain_start`; calculate and save the new `gain_target`.
3. Set `frame_pos = 0`.

For an arbitrary render request, render only:
`min(requested_length, 32 - frame_pos)` samples.
The operator kernel must accept an offset and count. Its gain ramp must use the same 32-sample integer increment as the original path, starting at the exact absolute frame offset; it must not restart or re-divide the ramp at each caller boundary. Advance phase and feedback only for the samples actually rendered. When `frame_pos` reaches 32, prepare the next voice frame.

This keeps every voice's envelope and operator-control cadence independent of X0X's variable render-span partitioning.

### Per-part LFO state

Keep the LFO shared by the DX7 part, as in Felucca. Advance its sample and delay state on its own persistent 32-sample cadence. A render-call boundary must not advance or reset it.

A note-on resets the patch's LFO delay/sync state using the existing `fm6_lfo_key()` semantics. Refresh the part LFO value at that event so the new note starts with the reset LFO state; all other voices on the part observe the same shared LFO from that point onward. Do not give each voice an independent LFO.

### Exact event semantics

- **Note-on:** allocate/init the voice at the exact X0X event sample, initialize its oscillator/feedback state according to fresh/retrigger rules, reset that voice's 32-sample frame origin to the event sample, and prepare its first control frame immediately. Its first rendered sample is the event sample.
- **Note-off:** apply `fm6_note_key(..., 0)` at the exact event sample, reset that voice's control-frame origin there, and prepare the release frame immediately. The release ramp therefore begins at the event sample rather than waiting for the next X0X or LFO boundary.
- Other voices keep their own frame positions and are not reset by a note event on a different voice.
- Voice stealing, repeated pitches, overlapping notes, stop, mute, panic, pattern changes, and project load must use stable note identity and must not leave a stuck voice.

Resetting the affected voice's frame origin on note-on/note-off is an intentional adaptation for X0X's sample-accurate event model. At events exactly on a 32-sample boundary, the result must match the original Felucca path. Mid-frame event behavior is validated separately and documented as the X0X adaptation.

## Operator kernel refactor

Refactor the current fixed loops to accept `offset` and `count`:
- Compute the original rounded 32-sample gain increment once per voice frame.
- Initialize the local gain at the same repeated-addition value it would have at `offset`; preserve integer rounding.
- Run only `count` samples.
- Advance the oscillator phase by exactly `count * freq`.
- Advance the feedback delay by exactly the rendered samples.
- Keep the algorithm buses local to each rendered subrange, preserving the original bus `has[]` initialization/add semantics.

The original 32-sample render path must remain available in host tests as the reference. Do not implement arbitrary spans by padding, rounding event positions, or rendering/discarding samples before an event.

## Regression tests

1. Compare original and refactored renders for events on 32-sample boundaries, including all 32 algorithms, feedback, fixed/ratio operators, velocity scaling, pitch envelope, LFO, and envelope stages.
2. Render the same continuous note using partitions 1, 7, 13, 31, 32, 33 and mixed partitions. Samples and final DSP state must be invariant to caller partitioning.
3. Inject note-on and note-off at each offset 0..31. Verify silence before note-on, first note sample at the event, release beginning at the event, and continuity of unaffected voices.
4. Verify phase, feedback, LFO and envelope state after many irregular partitions against an equivalent uninterrupted render.
5. Test retrigger, overlapping/repeated notes, voice stealing, stop, mute, panic, pattern change, and project reload.
6. Measure CPU and RAM on FM-1 for one through six voices, then with 303, 909, shared FX and master active.

## Integration constraints

- Keep X0X's sequencer and transport. Never quantize its event positions to 32-sample boundaries.
- The FM6 module must own all voice state in the audio context. Main-loop patch changes must be published through an X0X-safe handoff.
- Keep the Apache-2.0 license and all upstream copyright/attribution notices on the msfa-derived core.
- Keep Felucca's GPL-3.0-only wrapper attribution for any adapted wrapper logic, but do not import Felucca's application types, editor framework, or sequencer.
- Generate only the minimal FM6 tables needed by X0X; do not introduce a dependency on the complete Felucca-Engines submodule solely for table generation.
- Do not remove existing instruments or alter project/storage formats in this DSP milestone.

## Acceptance gate

The DSP adapter is not ready for sequencer/UI integration until:
- boundary-aligned output matches the original 32-sample reference;
- arbitrary render partitioning is invariant;
- note-on/note-off take effect at their exact event samples;
- all host tests pass;
- target CPU/RAM measurements are recorded.


## X0X audio-engine integration boundary (verified)

The current X0X audio engine renders each variable-length sequencer span in `render_sub()`. It has fixed 256-sample scratch buffers and currently renders the two TB-303 instances directly into `out_l` / `out_r`, then mixes them into the shared dry/reverb/delay buses before FX. The FM6 part must therefore:

- have its own mono scratch buffer sized for the maximum X0X render span (256 samples), with no allocation in the ISR;
- render only the current `render_sub()` span and add its output to the DX7 part's dry bus, then use the existing per-part level/pan/reverb/delay glide and meter path;
- keep its six `fm6_note_t` voice states in statically allocated audio-engine state (estimated core state 6 x 244 bytes before adapter/frame additions; verify final size and pool/RAM placement);
- keep patch editing and UI/main-loop writes out of live DSP state, publishing immutable patch snapshots to the audio side using the X0X handoff convention;
- add a separate DX7 render-stage profiler entry or deliberately revise the profiler enum and UI labels together; do not silently charge its cost to the 303 stage;
- re-evaluate the overload guard: the current guard only changes 303 oversampling and 808 decay, so it does not protect the FM6 CPU budget.

The existing host test harness is `tests/run_tests.sh` with C DSP tests under `tests/host/`. Add FM6 renderer tests there and register them in the runner. The current host suite has no FM6-specific test or FM6 target yet. Host reference tests should compile the preserved Felucca 32-sample path separately from the X0X adapter so the comparison is not self-referential.

This remains a DSP-only milestone: do not yet alter `seq_sink_t`, `pattern_t`, project serialization, part IDs, UI routing, or remove 808/303B/Break. Those changes follow only after the isolated FM6 module and its host tests pass.


## First isolated implementation slice

Added `firmware/src/dsp/fm6_span.h` with helpers for the original 32-sample gain-ramp delta, exact repeated-addition seek to an absolute frame offset, and one-sample advance. Added `tests/host/fm6_span_test.c` and registered it in `tests/run_tests.sh`.

The test compares segmented spans for every chunk size 1..32 and all offsets against the original full-frame repeated-addition sequence over rising, falling, zero, and large integer ramps. The standalone C test was compiled with `-std=c99 -O2 -Wall -Wextra -Werror` and passed in the local execution environment. This validates only the gain-ramp helper; it does not validate the FM6 core, audio output, firmware build, or target CPU/RAM.

The helper is not yet wired into an operator kernel. The upstream core and its table generator still need to be ported/refactored, with a separate preserved 32-sample reference path before the DSP adapter can pass its acceptance gate.


## Operator-kernel implementation slice

Added an arbitrary-span non-feedback operator kernel to `firmware/src/dsp/fm6_span.h`. It accepts the original frame's starting phase and gain endpoints plus an absolute frame offset and a local span count. It preserves the original rounded 32-sample gain delta, advances gain before each sample, derives phase using 32-bit wraparound, supports an optional modulation input, and supports add/replace output semantics.

Extended `tests/host/fm6_span_test.c` to compare a synthetic full-frame reference loop against every two-way split and every fixed chunk size from 1 through 32. The test uses a generated 1025-entry sine table and covers modulation input and additive output. The test runner links `-lm` for the generated sine table.

This is not yet a port of `fm6_core.c`: the feedback operator kernel, algorithm buses, note/envelope/LFO control, patch handling, and independent Felucca reference-render comparison remain outstanding. The new kernel is not wired into the production engine. No complete test suite or target firmware build has been run in this step.


## Feedback operator kernel implementation slice

Added `fm6_span_op_fb_run()` to the isolated span helper. It mirrors the upstream feedback loop's exact per-sample order: derive modulation from the two prior outputs, advance gain, evaluate the modulated sine, write/add the sample, then shift the two-sample feedback history. The caller must preserve `fb[0..1]` across sequential spans; unlike phase and gain, feedback history cannot be reconstructed from an offset without rendering earlier samples.

Extended the host test with an independent full-frame feedback loop and comparisons for chunk sizes 1..32, including final feedback delay state. This is still a helper-level test, not a comparison against a separately compiled upstream FM6 core. No algorithm-bus or production-engine integration is included.


## Six-operator algorithm-bus slice

Added the 32 upstream FM6 algorithm routing rows and a span renderer for the six operators. It rebuilds the two modulation buses for each requested subrange, applies the upstream bus-presence/add/replace rules and routes the designated feedback operator through the persistent two-sample delay state. Operator frame origins and gain endpoints remain immutable inputs, so every subrange uses the same absolute frame offset.

The host test compares a complete 32-sample render with sequential partitions of sizes 1–32 for all 32 algorithms, including feedback history. This validates the helper's own algorithm routing and partition invariance, but is not yet a golden comparison against upstream `fm6_core.c`; envelope/LFO preparation, note state, patch decoding and integration remain outstanding.


## Upstream operator-renderer audit — 2026-12-15

Read-only comparison target: `hugelton/Felucca` commit `f5b8b5d84fa322ec662f8918d78701a7366345d9`, file `firmware/src/fm6_core.c` (blob `9b56f30f7cac84c37c327fd63fcc7e90bee33ed9`).

The current `firmware/src/dsp/fm6_span.h` was checked against the upstream implementation:

- All 32 `FM6_ALG` routing rows match byte-for-byte.
- `FM6_THRESH` is 1120 in both implementations.
- Input/output bus extraction, `has[]` presence tracking, first-writer replace behavior, subsequent add behavior, and silent-operator clearing match `fm6_core_render()`.
- The feedback route condition `(f & 0xc0) == 0xc0` and fallback when the input bus is absent match the upstream renderer.
- The feedback operator's two-sample history update order, gain-before-sample ramp, modulated phase calculation, output add/replace, and phase advance match `fm6_op_fb()`.
- The non-feedback operator uses the same Q24 phase wrap, optional modulation input, gain-before-sample ramp, Q15 sine interpolation, 64-bit multiply, and arithmetic shift as `fm6_op_run()`.
- The arbitrary-span implementation derives phase at an absolute frame offset with 32-bit wraparound and seeks gain by repeated addition, preserving the original per-sample sequence.

This audit establishes source-level correspondence for the copied algorithm table and the isolated operator/bus kernels. It is **not** a complete golden-render comparison: the current tests compare the helper against independent synthetic loops and compare its own algorithm renderer across partitions. They do not compile or execute the preserved upstream FM6 core.

### Voice-control facts for the next adapter layer

The same source inspection verified the responsibilities that must be ported before the renderer can be considered a usable instrument:

- `fm6_note_init()` initializes six operator envelopes, pitch envelope, operator pitch bases, fixed/ratio mode flags, and—only for a fresh voice—phase, output gain, feedback history and DC state.
- `fm6_note_key()` advances all six amplitude-envelope key states and the pitch-envelope key state.
- `fm6_note_compute()` advances the pitch envelope and each operator amplitude envelope once per control frame; computes LFO pitch/amplitude modulation, fixed or ratio operator frequencies, velocity/keyboard scaling effects already stored in the envelopes, carrier-dependent modulator level offset, and clamped operator input levels; then invokes the algorithm renderer.
- `fm6_lfo_sample()` and `fm6_lfo_delay()` are part-level control updates performed once per block, not once per voice.
- `fm6_note_done()` uses carrier identity and envelope release/sustain state to decide when a voice can be retired. Voice lifecycle must preserve this behavior or explicitly test a documented adaptation.

The next implementation slice must therefore port or isolate the exact note-control math and its required generated tables, then wrap it in the already specified per-voice control-frame cursor and shared per-part LFO clock. Do not add guessed approximations for envelopes, pitch, LFO or voice retirement.

### Remaining validation gates

1. Keep the independent full-frame algorithm/operator reference test separate from the production span implementation; ideally also compile the preserved upstream core as a second oracle when its generated tables are available.
2. Compare all 32 algorithms and feedback output/state against the independent reference at frame-aligned events.
3. Compare envelope, pitch-envelope, LFO, fixed/ratio frequency, velocity and note lifecycle state against upstream.
4. Exercise arbitrary partitions and note-on/note-off at every offset 0..31.
5. Run the host suite and target firmware build, then measure FM-1 CPU/RAM. None of those validations is claimed by the source audit.


## Independent full-frame algorithm reference test — 2026-12-15

Extended `tests/host/fm6_span_test.c` with a separate full-frame reference implementation of the upstream algorithm renderer. It has its own literal copy of the 32 routing rows and independently executes the original 32-sample bus, threshold, add/replace, operator and feedback loops. The all-algorithm partition test now compares the segmented span renderer against this independent full-frame result, including output samples and final feedback history, rather than comparing the span renderer only against its own unsegmented call.

This is a source-derived host reference, not a build of the complete upstream `fm6_core.c`: it does not validate note envelopes, pitch envelope, LFO, patch decoding, generated-table math or the complete engine wrapper. The test has been added but has not been executed in this environment.


## FM6 envelope primitives — 2026-12-15

Added `firmware/src/dsp/fm6_envelope.h` as an isolated integer-control layer, adapted from the pinned Felucca `fm6_core.c` source:

- Ported the amplitude-envelope state and transitions: four rates/levels, rate scaling, output-level conversion, static-stage sample counters, attack/decay/release increments, key transitions and 32-sample control cadence.
- Ported the pitch-envelope state and transitions, including the original 100-entry rate and level curves and caller-supplied `FM6_PENV_UNIT`.
- Kept patch decoding, operator frequency/level math, LFO, voice lifecycle, audio rendering and engine integration out of this layer.
- Added `tests/host/fm6_envelope_test.c` for attack/release and pitch-envelope transitions and registered it in `tests/run_tests.sh`.

The tests are registered but have not been executed here. This milestone is a standalone control primitive, not a complete FM6 voice and not a claim of end-to-end upstream parity.


## FM6 part-shared LFO primitives — 2026-12-15

Added `firmware/src/dsp/fm6_lfo.h`, adapted from the pinned Felucca FM6 core:

- Ported patch-driven LFO reset using the original rate, delay, waveform and key-sync patch fields.
- Ported all six waveform modes, including sample-and-hold PRNG update order, plus the original delay ramp and key-reset semantics.
- The API takes the generated LFO delta table, LFO unit and sine table as explicit inputs; no Felucca-Engines submodule or generated-table dependency is introduced here.
- Documented and preserved the part-level ownership rule: one LFO state per FM6 part, sampled once per 32-sample control frame and shared by its voices.
- Added `tests/host/fm6_lfo_test.c` and registered it in `tests/run_tests.sh`.

This remains a standalone LFO primitive. It has not yet been connected to FM6 voice control or audio rendering, and tests have not been run in this environment.


## FM6 fixed-point pitch and operator scaling primitives — 2026-12-15

Added `firmware/src/dsp/fm6_pitch.h` with source-derived integer helpers:

- The 155-byte voice patch field offsets, including the exact six-operator and global parameter layout.
- Exp2 mantissa interpolation, log-frequency-to-phase-increment conversion, note log-frequency, ratio/fixed oscillator base calculations, detune/fine offsets, velocity scaling, keyboard rate scaling and breakpoint/curve level scaling.
- Generated-table inputs (`FM6_EXP2`, `FM6_FREQ_R`, `FM6_DETUNE`, `FM6_FINE`) remain explicit function arguments or constants to avoid an implicit Felucca-Engines dependency.
- Added `tests/host/fm6_pitch_test.c` for fixed-point math and ratio/fixed mode behavior; registered it in `tests/run_tests.sh`.

These are standalone primitives only. Factory table generation, patch decode/sanitization, integration with envelope/LFO/voice state and arbitrary-span rendering remain outstanding. The tests have not been executed in this environment.


## FM6 fixed-point pitch and scaling primitives — 2026-12-15

Added `firmware/src/dsp/fm6_pitch.h` with source-derived integer helpers:

- The 155-byte voice patch field offsets, including the exact six-operator and global parameter layout.
- Exp2 mantissa interpolation, log-frequency-to-phase-increment conversion, note log-frequency, ratio/fixed oscillator base calculations, detune/fine offsets, velocity scaling, keyboard rate scaling and breakpoint/curve level scaling.
- Generated-table inputs (`FM6_EXP2`, `FM6_FREQ_R`, `FM6_DETUNE`, `FM6_FINE`) remain explicit function arguments to avoid an implicit Felucca-Engines dependency.
- Added `tests/host/fm6_pitch_test.c` and registered it in `tests/run_tests.sh`.

These are standalone primitives only. Factory table generation, patch decode/sanitization, integration with envelope/LFO/voice state and arbitrary-span rendering remain outstanding. The tests have not been executed in this environment.


## FM6 per-voice control preparation — 2026-12-15

Added `firmware/src/dsp/fm6_voice.h` to assemble the previously isolated envelope and pitch primitives into Felucca-derived per-voice control state:

- Added the per-voice six-operator state, base pitches, feedback history, pitch envelope, key state and DC-blocker state.
- Ported note initialization, fresh/retrigger phase and feedback behavior, per-operator envelope initialization, ratio/fixed base pitch setup and key-down/key-up transitions.
- Ported the per-control-frame preparation math: pitch envelope, LFO pitch modulation, amplitude modulation, carrier/modulator level offset, operator frequency and clamped level targets.
- Ported the carrier-aware voice-retirement predicate and made the feedback-to-shift mapping explicit.
- Added `tests/host/fm6_voice_test.c` and registered it in `tests/run_tests.sh`.

This layer prepares operator targets but does not yet own the frame cursor, gain/phase commit, arbitrary-span rendering, part-shared LFO scheduling, patch publication or audio mixing. It is not connected to `engine.c`; the new host test has not been executed. Actual state size must be measured with the target compiler rather than inferred from upstream comments.


## FM6 part clock and per-voice arbitrary-span frame adapter — 2026-12-15

Added:

- `firmware/src/dsp/fm6_part_clock.h`: a persistent part-shared LFO clock with independent 32-sample boundaries, a query for samples remaining until the next LFO tick, and an immediate part-wide LFO key reset/value refresh.
- `firmware/src/dsp/fm6_voice_frame.h`: a per-voice control-frame adapter that prepares envelopes/operator targets once, renders consecutive arbitrary subranges through `fm6_span_core_run()`, and commits phase/gain state only when the 32-sample voice frame completes.
- A mid-frame cut operation that commits the already-rendered phase and gain at the exact event offset before restarting that voice's control frame. It must be called before a fresh `fm6_voice_init()` on note-on, because fresh initialization resets phase/gain/feedback/DC state. `frame_begin()` also cuts a still-active frame for ordinary key-off/retrigger paths where voice state has not already been reset.
- Tests for part-LFO tick boundaries/key reset and voice-frame partition/event-cut state; both are registered in `tests/run_tests.sh`.

Important remaining integration rules:

1. The audio adapter must split each X0X render span at both the next part-LFO tick and each active voice's remaining frame samples, as well as at sequencer events.
2. Before note-on, call `fm6_voice_frame_cut()`, then `fm6_voice_init()`, reset the part LFO via `fm6_part_clock_key()`, and begin the affected voice frame. Note-off must apply `fm6_voice_key(..., 0)` at the event sample and immediately begin that voice's release frame.
3. Other voices retain their own frame positions when the shared LFO resets; they consume the new part LFO value only when their own next control frame is prepared.
4. These adapters still do not implement Felucca's per-voice amp ramp/DC post-processing, patch snapshot handoff, six-voice allocator, X0X scratch/mixer integration or profiler accounting.

The new tests are registered but have not been executed here. No production audio-engine integration or target build is claimed.


## Standalone FM6 generated tables — 2026-12-15

Added `tools/gen_fm6_tables.py` and integrated it into `tools/build.py generate()`:

- Generates the exact 1025-point Q15 SINE table, 1025-point Q30 Exp2 mantissa table, 100 LFO deltas, 128 detune entries and 100 fine-pitch entries required by the Felucca FM6 integer core.
- Emits the FM6 LFO/pitch-envelope units, frequency scale and amplitude-modulation constants at the audited 44.1 kHz / 32-sample control rate.
- Uses the source formulas directly and does not import or add the Felucca-Engines submodule.
- Added `tests/host/fm6_tables_test.py` to validate generated table sizes and required constants; registered it in `tests/run_tests.sh`.

The generator has been source-reviewed but not executed in this environment. The current firmware does not yet include the generated header in a production FM6 translation unit.


## FM6 host-test workflow — 2026-12-15

Added `.github/workflows/fm6-host.yml` to compile and execute the isolated FM6 C tests (span, envelope, LFO, pitch, voice control, part clock and voice-frame adapter) and run the standalone table-generator test on pushes to `work` and manual dispatch. This workflow intentionally does not claim to build target firmware or run the full project suite.


## FM6 isolated host validation — 2026-12-15

GitHub Actions run `49656757637` (push commit `355f1442209cc1e3fdc973bdf02f64169348c1cd`) completed successfully:

- C99 compilation with `-O2 -Wall -Wextra -Werror` passed for the span, envelope, LFO, pitch, voice-control, part-clock and voice-frame tests.
- All seven C test executables passed, including all 32 algorithm partitions and mid-frame event-cut state checks.
- The standalone FM6 table generator ran and its Python shape/constant checks passed.

The first workflow run exposed an over-broad test assertion that expected the amplitude envelope to remain monotonic across both attack and decay. The assertion was corrected to check monotonicity only during attack; the next run passed.

This validates the isolated host DSP layers and table generator only. It does not validate a separately compiled upstream full-core golden render, full X0X host suite, target firmware build, FM-1 CPU/RAM, audio-engine integration, or device behavior.


## Standalone FM6 six-voice part renderer — 2026-12-15

Added `firmware/src/dsp/fm6.h` and `firmware/src/dsp/fm6.c`:

- Six-voice allocator with oldest-voice stealing, note-on/note-off and all-notes-off.
- Generated INIT and eight factory patches in the original 155-byte voice format; patch sanitization follows Felucca's per-field maxima.
- Main-loop patch publication through two immutable buffers; the audio side consumes the published snapshot at a render boundary.
- Part-shared LFO clock, independent per-voice control frames, arbitrary-span operator rendering, mid-frame event cuts, feedback state and per-voice DC blocker.
- The part renders mono float output for the X0X mixer. Output scaling now follows Felucca-Engines' `VOICE_FS=24000` and the original Q24-to-output shift, assuming a full Q15 voice amplitude. X0X master/mixer calibration and comparison on FM-1 hardware are still outstanding.
- Added `tests/host/fm6_engine_test.c`: factory patch load, six-voice allocation/stealing, patch publication, note-on/note-off and output equivalence between whole and irregularly partitioned renders.
- Added generated patch headers to `tools/build.py generate()`, added `dsp/fm6.c` to optimized DSP units, and extended the FM6 CI workflow / full host runner to compile this part.

### Validation

GitHub Actions run `49657762112` passed on commit `91372caea0e8b905f396cbdfd99042ddd830bb43`:

- All seven existing FM6 primitive/frame C tests passed.
- Both generated-table and factory-patch Python tests passed.
- The integrated `fm6.c` six-voice part compiled with strict host warnings and its runtime/partition tests passed.

This remains a standalone DSP part. It is not yet connected to `engine.c`, X0X sequencer note sinks, project persistence, mixer sends/meters, UI, or the FM-1 target build. The provisional output normalization is not yet device-calibrated.


## X0X engine live-MIDI integration — 2026-12-15

Connected the standalone FM6 part to the X0X audio engine without changing sequencer part IDs or project layout:

- `engine.c` owns a statically allocated `fm6_t` and a 256-sample mono scratch buffer; `fm6_init()` runs during `engine_init()`.
- FM6 renders in every audio subspan, is mixed centered into the dry L/R buses before shared FX, and has a dedicated `PR_FM6` profiler stage displayed on the PERF page.
- Added main-loop queued live note-on, note-off and all-notes-off APIs, plus factory-patch and custom-patch publication APIs.
- Added live USB/DIN MIDI note routing on a separate default channel 6 (zero-based channel 5); the channel can be changed or disabled with `engine_fm6_midi_channel()`. Channel 5 does not collide with the current defaults for 909/808/303A/303B/Break.
- FM6 output scale now follows the Felucca-Engines `VOICE_FS=24000` and original Q24-to-output scaling, with a full Q15 voice amplitude. Hardware gain calibration remains open.
- Added `dsp/fm6.c` to the target's optimized DSP units and extended the PERF stage labels/layout.

### Integration limitations

- This is live MIDI / engine rendering only. FM6 is not yet a sequencer part: no pattern note/velocity/gate model, sample-accurate sequencer sink, song/mute integration or MIDI sequence echo.
- It is currently centered and dry-only, with no independent mixer level/pan/reverb/delay controls or peak meter.
- No project-owned patch serialization, factory slot UI/editor, macros, operator pages or persistent FM6 channel setting yet.
- The target firmware build has not been run; the host CI compiles and exercises `fm6.c`, not the full platform-dependent `engine.c` or target SDK build.


## FM6 X0X engine host wiring validation — 2026-12-15

The expanded FM6 CI run `49658673529` passed on commit `3051d9894dbc1485204915900548d272fcea98ca`:

- All isolated DSP and integrated `fm6.c` tests passed.
- Table and factory-patch generators passed.
- A source-wiring check verified that `engine.c` initializes and renders FM6, routes MIDI note events, exposes patch/note APIs, records `PR_FM6`, and that the PERF UI and target build list include FM6.
- Host ABI footprint measured by the compiler: `sizeof(fm6_voice_t)=296` bytes, `sizeof(fm6_voice_slot_t)=408` bytes, `sizeof(fm6_t)=2960` bytes. This supersedes the earlier rough 244-byte-per-voice estimate. Target ABI / static RAM placement still needs a target build.

The wiring test is structural only; it does not compile the full platform-dependent `engine.c`. No target firmware build or hardware test is claimed.


## FM6 mixer and meter integration — 2026-12-15

Extended the existing mixer without changing the five sequencer track IDs:

- Added `MIX_PARTS = NPARTS + 1` and a mixer-only FM6 strip at voice index 5 of `T_MIX`. The five sequencer parts remain unchanged at this stage.
- Expanded mix level, pan, reverb-send, delay-send glide state and peak-meter storage to six sources.
- Routed FM6 through the same `mix_targets()` / `add_glide()` path as the other instruments: independent level, pan, reverb send, delay send and meter.
- Extended the MIX view to six strips and six black-key selections, including FM6 level/pan/reverb/delay controls.
- FM6 remains non-mutable by the five-part sequencer mute mask; its level control can silence it. A dedicated FM6 mute is deferred to the sequencer-part migration.

Validation: GitHub Actions run `49660033095` passed on commit `640e30bcbe9b55c948788f6fce6dd54f851f0abf`. It compiled and ran the integrated FM6 part tests and passed the structural check for engine, profiler, mixer, meter, UI and target-build registration. The full platform-dependent `engine.c` and target firmware still have not been compiled in CI.


## Project-owned FM6 patch persistence — 2026-12-15

Added the 155-byte FM6 voice patch to `sound_t`, so it is saved atomically with the existing `OBJ_SOUND` object rather than consuming a new flash object ID:

- `engine_sound_defaults()` seeds the sound object with the generated FM6 INIT voice.
- `engine_apply_sound()` publishes the project's patch into the audio-side FM6 patch handoff.
- Added `project_fm6_factory()` and `project_fm6_patch_set()` to copy factory voices into the project, sanitize edits through the FM6 patch setter, and retain the sanitized result in `proj.sound.fm6_patch`.
- Bumped `PROJ_SND_REV` from 7 to 8. An older sound object with the previous size fails the exact object-size check and falls back to project defaults; legacy project import is not part of this migration.
- Added a compile-time assertion that the expanded sound object plus its object header fits `PLAT_STORE_MAX`.

GitHub Actions run `49660708729` passed on commit `1f4c7b561901e73ac7dfdb2de0ea5d1f6aa6f841`, including the FM6 DSP suite, generated table/patch tests and source-level persistence wiring check.

The patch is now part of saved project sound data, but the FM6 factory browser, patch editor, operator pages, macro editing and UI dirty/save integration have not yet been built. Full project/target compilation is still outstanding.
