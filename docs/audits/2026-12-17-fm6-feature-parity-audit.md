# FM6 feature-parity audit against original Felucca

Date: 2026-12-17
Repository: `glitch1981-cmyk/fm1-x0x`
Branch: `work`
Pinned source: `hugelton/Felucca` commit `f5b8b5d84fa322ec662f8918d78701a7366345d`

## Result

The target firmware now builds and the current host/emulator/reference suites pass, including 303/TR-909 DSP reference checks. That does **not** establish FM6 feature parity with Felucca. A source comparison confirms that the current X0X adapter is a narrower integration than the original Felucca FM6 engine.

## Confirmed differences

### 1. Seven sound EDIT macros and SLOT/OWN source selection are integrated

Felucca's `eng_fm6.c` defines eight engine EDIT controls (`P_E0..P_E7`) and applies them in `fm6_sync()` to a cached effective patch. The current X0X adapter has an effective-patch layer for seven controls (ALG, FB, MLVL, MRAT, MEG, VMOD, DTUN), routed through `fm6_edit_set()` and `fm6_build_effective_patch()`. SLOT/OWN is not implemented yet. The original controls are:

- **ALG** — selects the algorithm, with the patch's own algorithm as PAT/default.
- **FB** — offsets patch feedback.
- **MLVL** — adjusts the output level of every modulator (non-carrier), changing brightness.
- **MRAT** — offsets coarse ratio for ratio-mode modulators.
- **MEG** — shifts modulator envelope rates.
- **VMOD** — offsets modulator velocity sensitivity.
- **DTUN** — spreads carrier pitches.
- **SLOT** — selects F1..F8, OWN, and (in the pinned source) B1..B32 bank voices; OWN is preserved when browsing factory/bank patches.

The seven sound-shaping controls are applied to a separate effective patch. SLOT is implemented as project-owned source selection: F1..F8 load the eight built-in factory voices, OWN restores a separately stored 155-byte user patch, and editing while OWN is selected updates that OWN copy. The resolved active patch is still serialized with the project, so playback does not depend on external bank files. B1..B32 are intentionally unavailable because this target has no FM6 bank storage. The seven DSP macros remain separate from the source selector.

**Impact:** the core source-selection ownership behavior is now implemented. Bank-voice selection remains unavailable by design until bank storage exists.

### 2. Felucca's modulation-matrix integration is absent from the FM6 adapter

The pinned Felucca FM6 wrapper explicitly routes the track's matrix destinations into FM6:
- FLT/CUT changes modulator output level (MLVL);
- SHP changes feedback;
- PIT changes pitch/fine frequency;
- the FM6 engine uses the shared per-track LFO and note/voice modulation context.

The X0X adapter calls `fm6_voice_frame_begin()` with a fixed zero detune array and no per-voice modulation inputs, and the direct `fm6_render()` path does not pass the Felucca matrix's CUT/SHP/PIT values. The core comment also states that controller functions were removed from the extracted core because Felucca's matrix supplies them.

**Impact:** modulation behavior that is part of the original FM6 instrument contract is not currently reproduced.

### 3. Voice policy differs from Felucca's engine framework

Felucca registers FM6 as a six-voice engine inside its shared voice framework. Its render path receives the common voice amplitude ramp, voice mode and modulation state, and applies the engine's unison scaling. The X0X adapter has six dedicated FM6 slots and its own allocator/amp ramp. This is a deliberate integration adaptation, but it has not yet been proven equivalent for retrigger, unison/voice modes, stealing, release tails, or interactions with the other parts under CPU pressure.

### 4. LFO: deliberately simplified target behavior

The user has approved simplifying the LFO; a full reproduction of Felucca's more involved LFO/matrix behavior is not a project requirement.

Target FM6 LFO should stay small and practical:
- Rate (speed).
- Depth (amount).
- Waveform: Sine / Triangle / Square.
- One simple destination choice, limited to Pitch or Timbre.

Do not add a complex modulation matrix, multiple routing pages, key-sync modes, delay controls, or extra LFO variants unless a later listening test demonstrates a clear need. Preserve the core FM6 patch and synthesis behavior; simplify only the LFO control/routing layer. Keep the default sound stable when LFO depth is zero.

The legacy part clock and native Felucca LFO have since been removed. The simplified shared LFO is the sole FM6 LFO; the implementation and resource measurements are documented in `docs/audits/2026-12-17-fm6-lfo-replacement-audit.md`. FM6 reference-render parity remains open.

## Audio-path investigation

The X0X route is:

1. `fm6_render(&fm6, fm6_buf, n)` produces a mono float buffer.
2. The FM6 part level / pan / reverb / delay glides are applied in `engine.c`.
3. `fxbus_process_st()` combines the dry and send buses.
4. `master_process_st()` applies the master stage.
5. The final limiter/clamp and codec scaling convert to 24-bit output.

The FM6 adapter currently has its own per-voice amp ramp, DC blocker and `FM6_OUTPUT_SCALE`. These must be compared numerically with Felucca's `VOICE_FS`, shared voice amplitude ramp and FM6 render accumulation before changing any gain. Do not compensate for a suspected mismatch by arbitrarily lowering the FM6 mixer level.

## Required next work

1. Finish the pinned Felucca-vs-X0X FM6 cross-render comparison with the legacy LFO neutralized, using identical patch, note, velocity, sample rate and event timing.
2. Measure target CPU, RAM and clipping/peak headroom with FM6, 303 and TR-909 LFO consumers active together.
3. Keep the 303 and TR-909 native sound paths unchanged; shared-LFO changes must preserve their golden DSP renders at Depth=0.

## Current validation boundary

- Host FM6 tests and emulator UI regressions: pass.
- Target AC79 firmware build and repository test command: pass.
- 303/TR-909 DSP golden renders and pinned reference comparisons: pass.
- FM6 SLOT/OWN source selection: implemented; host integration test pending CI.
- FM6 Felucca feature parity and golden-render comparison: **not yet passed**.
- Physical FM-1 testing: **not performed**.

No flashable candidate is approved until the FM6 parity, audio-path, and resource gates above pass.


## Follow-up source comparison (2026-12-17)

Pinned upstream source was inspected directly at `f5b8b5d84fa322ec662f8918d78701a7366345d`:

- `eng_fm6.c::fm6_render()` computes the FM6 signal from the upstream per-note bus, subtracts the note's DC state, and multiplies it by the shared voice framework's `m->amp0` / `m->amp1` ramp. The ramp endpoint is multiplied by `VOICE_FS` (or the unison-specific `VOICE_FS * 2 / 5`), then interpolated over the fixed 32-sample FM6 block.
- `voice.c` shows that `amp0` is the previous shared envelope output and `amp1` is the newly computed envelope output (including velocity unless the engine owns its envelope). Thus the upstream amplitude trajectory depends on the actual patch envelope, note velocity, voice mode and release state.
- Current X0X `fm6.c::fm6_render()` instead advances a fixed `0 -> 23999` per-voice ramp over 32 rendered samples, independent of the patch envelope and velocity, and then applies `FM6_OUTPUT_SCALE`. The current X0X `fm6_voice_init()` does initialize operator envelopes, but the adapter's output gain path does not consume the same shared amplitude-envelope endpoints as Felucca.

**Correction after tracing the upstream shared voice code:** the fixed 32-sample ramp is not by itself a confirmed defect. Felucca registers FM6 with `ownenv = 1`; `voice.c` therefore forces the shared envelope endpoint to full scale (`env = 32767`) and sets `amp1 = env` without velocity multiplication. From silence, `amp0` is zero and the endpoint ramps to `VOICE_FS` over 32 samples. This is consistent in shape with X0X's 0-to-23999 ramp, but numeric equivalence still needs proof. Felucca's operator envelopes—not the shared amplitude ADSR—control the FM6 note's attack/decay/release. Velocity sensitivity is applied inside the operator envelopes.

**Unverified equivalence (not a confirmed defect):** X0X uses a fixed `0 -> 23999` ramp with a per-sample increment of `749`; Felucca derives the gain ramp from `VOICE_FS`, `amp0`, and `amp1` using integer Q15 multiplication and a 32-sample block interpolation. The source shapes are compatible, but the final endpoint, per-sample rounding, block boundary and retrigger trajectory have not been compared numerically. The value `23999` must not be labelled wrong or correct until that comparison is run. Do not change the ramp or `FM6_OUTPUT_SCALE` speculatively.

### Reference-test evidence and missing bridge

The pinned upstream tree contains `tests/fm6_test.c`. Its host test covers all 32 algorithms, operator envelope stages and completion, retrigger from silence and while sounding, factory-patch DC/peak limits, the seven sound macros, patch formats and cost. This is useful upstream regression coverage, but it is **not** a cross-build sample comparison against this X0X adapter.

The current X0X host suite has focused tests for the extracted operator/core behavior, envelope state, voice-frame partitioning and engine wiring. It does not yet instantiate the pinned Felucca engine and X0X adapter in one executable with a shared patch/event stream. The repository's existing FM6 GitHub Actions workflow runs the isolated X0X DSP tests and emulator UI tests; it does not run the upstream Felucca hostsim test.

**Next implementation gate (required before DSP calibration):**

1. Pin and make available the complete upstream reference inputs needed by `tests/fm6_test.c` (Felucca commit `f5b8b5d84fa322ec662f8918d78701a7366345d`, including its `Felucca-Engines` submodule at `9a304aac5b2c29b14f38b8c7777f2dea5531bb92` and the exact generated tables/configuration).
2. Add a deterministic cross-render fixture. Feed the same 155-byte factory/user patch, note, velocity, sample rate and event timeline to upstream and X0X. Capture both the raw FM6 per-note bus and the final FM6 contribution before the global mixer.
3. Compare note-on from silence, retrigger while sounding, note-off/release, velocity 30/100/127, all 32 algorithms, and six simultaneous notes. Report max absolute error, RMS error, peak, DC mean and first differing sample; do not hide a mismatch behind a mixer gain adjustment.
4. Compare the gain ramp separately at every one of its 32 sample positions and at the next block boundary. Only then decide whether `FM6_AMP_FULL`, `FM6_AMP_STEP`, or `FM6_OUTPUT_SCALE` needs a change.
5. Run the existing X0X regression suite and target build after any correction. Physical FM-1 validation remains a separate required gate.

No parity fix is claimed by this audit update. The next code change must be driven by the cross-render report, not by visual inspection of constants.


## Shared LFO status correction (2026-12-17)

The FM6-only implementation milestone is complete, and the shared LFO has since also been connected to the remaining 303 and TR-909. The older statements in this document that 303/909 are not connected, or that the 303/909 paths are merely frozen pending connection, are superseded by `docs/audits/2026-12-17-lfo-303-909-destination-audit.md`. The 303/909 consumers have instrument-level tests and their zero-depth behavior is checked against native output. A successful AC79 build/resource report for the combined three-consumer state is still required; the matching build workflow run was cancelled. Physical FM-1 validation and FM6 upstream reference-render comparison remain open.


## FM6 feedback ramp and headroom correction (2026-12-17)

A concrete audio regression was found and fixed. `fm6_span_gain_delta()` mixed a signed gain difference with an unsigned frame-rounding constant. During a falling envelope, a correct -39 step became +134217689. The feedback operator therefore jumped to an excessive gain on the next 32-sample frame, explaining the previously observed dirty/distorted FM6 output. The rounding term is now explicitly signed. Added a direct negative-ramp regression and an eight-factory-patch pre-master headroom test.

Post-fix: worst single-voice peak 0.686698, below the Felucca-derived ceiling 1.464844; worst six-note chord peak 3.033005. The DSP host job passed on `ca789359331dd693811ebb97961e53e7137f3c04` (run `50152980319`). The matching AC79 full build/test run `50152981353` is still queued. This fixes the identified arithmetic fault; it does not replace physical FM-1 listening or the full end-to-end Felucca render comparison.


## Final target-build confirmation (2026-12-17)

The full AC79 build, repository test suite, checksum generation and signed build-provenance attestation all passed on commit `ca789359331dd693811ebb97961e53e7137f3c04`, workflow run `50152981353`. This run includes the negative-ramp assertion and eight-patch headroom regression in `tests/run_tests.sh`.

- FM-1 package: 609682 B, identity `FM-1_900`; application image: 371368 B; loader: 6526 B.
- Static RAM: 97816 / 98304 B (488 B free); DSP pool: 335700 / 344064 B.
- `x0x.fwsc` SHA-256: `22f1cf8ef9c557a26c683ec7ec22ec594c9106b06ecb4ca2c3cba768d31f39e8`.
- `x0x-app.bin` SHA-256: `f418f4976c375f69327e9f943dfe1684a560575074f5cc1ec2fcafa845f2de55`.
- Artifact ID `17161484471`; artifact ZIP SHA-256: `203779c0a0729a70e8e8d72c47ab0480ecf76a610d2fc857220a1cb2db6531ca`.
- Host + emulator workflow `50152980319` also passed, including all 8 factory patch headroom checks.

This is a CI-verified FM-1_900 build suitable for the next physical-device validation step. It is not a release approval: physical FM-1 audio/control acceptance and full end-to-end Felucca engine golden-render comparison remain open.
