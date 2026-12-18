# Full FM-1 engine and source comparison audit
Date: 2026-12-18
Repository: `glitch1981-cmyk/fm1-x0x`
Branch: `work`
Source commit audited: `4ea42fc1b6fe96373a01d72bd96579947e308cf9`
Audit journal parent: `b2710ebf6e5b217beb2e28ed8be70c3b0e932f42`

## Reference revisions

- Felucca FM6 source: `hugelton/Felucca` `f5b8b5d84fa322ec662f8918d78701a7366345d9`.
- Felucca-Engines submodule used by that source: `9a304aac5b2c29b14f38b8c7777f2dea5531bb92`.
- 303 reference: `charlesvestal/schwung-303` `7680578cdecd91e512cfddb9c9eb07b287fb64f4`.
- 909 reference: `charlesvestal/schwung-9W9` `10cbe5c1e1c9e65b0818bb34644ab1a13092082c`.
- TB-3PO reference: `charlesvestal/schwung-tb3po` `f49d81d05d1e29ae37728a08e30f193892be3bc9`.

The release workflow pins the 303/909/TB-3PO references before running the full test suite. The full Felucca FM6 engine and its engine submodule are not currently built into the X0X reference test.

## CI and target build evidence

- FM6 host/emulator workflow `50379452675`: host and emulator-ui passed.
- Firmware build/test/attestation workflow `50379453063`: target build, `tests/run_tests.sh`, checksum generation, provenance attestation and verification passed.
- Target: `FM-1_900`; package 609,682 B; app image 372,296 B.
- Static RAM `.data + .bss`: 97,816 / 98,304 B (488 B free).
- DSP POOL: 335,700 / 344,064 B (8,364 B free).
- RAM is critically tight. POOL is only 172 B above the configured 8,192 B minimum margin.
- No physical FM-1 installation, controls test or listening test is claimed.

## FM6: verified parity and remaining differences

### Operator/core kernel — verified

`tests/host/fm6_upstream_core_test.c` independently reproduces the pinned Felucca operator/algorithm kernel and compares it with X0X `fm6_span_core_run()`:
- all 32 algorithms;
- 128 deterministic state cases per algorithm;
- full 32-sample and segmented spans;
- every output sample, feedback delay state and final operator phase/gain state.

The reported 8,192 cases pass bit-exactly. This validates the operator/algorithm kernel and arbitrary-span implementation, not the complete instrument engine.

### Patch and macro controls — largely ported

The X0X adapter implements the seven Felucca sound macros with an effective-patch layer:
- ALG, FB, MLVL, MRAT, MEG, VMOD and DTUN.

The UI exposes patch/algorithm/feedback/transpose, the seven macros, per-operator settings, operator envelopes and pitch envelope. The 155-byte patch ABI is retained.

SLOT source handling supports F1..F8 and OWN, with a separate saved OWN patch. Felucca's B1..B32 flash-bank voices are not implemented because this target has no FM6 bank storage. This is a deliberate feature reduction, not full SLOT parity.

### Voice lifecycle and rendering — not yet proven equivalent

X0X has six dedicated FM6 voice slots. The allocator now reuses an active same-note voice, chooses a free slot, then an oldest released voice, and protects the lowest held note when stealing a held voice. Fresh/retrigger state is distinguished.

Felucca's engine framework also supplies a shared part voice policy, voice modes (including UNISON scaling), a dynamic per-block amplitude ramp and modulation context. X0X uses a local six-slot allocator and a fixed 0-to-23,999 / 32-sample fresh-voice ramp. The local tests cover selected allocation and ramp invariants, but no full sample-by-sample Felucca-versus-X0X comparison currently proves:
- fresh note and all envelope stages;
- note-off/release tails;
- same-note retrigger and voice steal;
- six-note polyphony and voice-mode behavior;
- block boundaries and gain-ramp rounding.

The original Felucca voice-mode/UNISON behavior is not exposed as a corresponding FM6 control in the X0X adapter/UI. This is a functional difference to resolve or explicitly accept.

### Modulation differences

The original Felucca FM6 wrapper receives track matrix modulation:
- PIT: pitch/fine-frequency input;
- SHP: feedback input;
- FLT/CUT: modulator-level input.

The X0X adapter does not reproduce the full Felucca track modulation-matrix contract. It has the seven direct FM6 macros and the approved simplified shared LFO instead. The simplified LFO replaces the original Felucca patch LFO; legacy LFO bytes remain in the 155-byte patch layout but are ignored by the runtime. This LFO simplification is intentional. The missing non-LFO matrix routes and associated performance controls are not established as equivalent.

### FM6 output/headroom — unresolved end-to-end

The identified signedness defect in the feedback gain ramp was fixed. The eight factory patches pass the single-voice pre-master ceiling test (worst reported single-note peak 0.686698 against 1.464844).

The same test reports a worst six-note chord peak of 3.033005 before the master chain, but it does not assert a six-voice ceiling. X0X then applies part level/pan/sends, shared FX, master compressor/limiter and final output clamp/scaling. No complete upstream-to-X0X waveform comparison isolates the first divergence through those stages. The master limiter's behavior under the worst FM6 chord has not been qualified by a dedicated integrated stress test.

Do not lower FM6 level or change `FM6_OUTPUT_SCALE` speculatively. The original report of dirty/distorted sound remains an acceptance issue until the end-to-end render and physical device are checked.

## 303 — reference checks pass; preserve native behavior

The 303 port is compared against the pinned Open303 source at 44.1 kHz. The harness covers parameter mapping, note/accent/slide sequences, envelopes, spectral centroid, glide timing, alias behavior, cold-idle behavior and multiple oversampling modes. The exact comparison is tolerance-based because the port and reference use different arithmetic/oversampling implementations.

The shared LFO adapter has an explicit Depth=0 native-path no-op test. The 303's original UI/step workflow was restored after earlier cursor/STEP changes; the current UI retains the original 303 pages and adds only the shared LFO page. The 303 golden DSP hash is part of the full test suite.

## TR-909 — reference checks pass; preserve native behavior

The 909 port is compared against the pinned 9W9 engine. The harness covers drum voices, parameter mapping/defaults, sample/noise behavior, delay-related cases and output metrics; a second double-precision reference copy estimates 9W9's own float-rounding floor.

The shared LFO targets only the selected drum voice. Depth=0 is checked as a native-path no-op and the 909 golden DSP hash is part of the full suite. The original 909 UI/grid workflow was restored; only the LFO page is added.

## Effects, mixer and output

- The 909/303/FM6 parts feed the shared stereo dry mix and per-part reverb/delay sends.
- Delay/master elements are based on the 9W9 lineage; X0X's ROOM reverb is its own eight-line feedback-delay network.
- Master compression, kick-keyed pump, filter and limiter are X0X-specific stages.
- Host tests cover stereo routing, ROOM stability, master processing and the 909/9W9 comparison. These are not a Felucca-wide end-to-end audio reference.
- Final output is clamped and converted to the FM-1 24-bit codec scale. The integrated FM6 six-note/FX/master/clamp chain still needs a measured golden/stress test.

## Sequencer, UI and project data

- One shared sample-accurate scheduler runs 909, 303 and FM6; FM6 retains six chord slots per step.
- FM6 NOTE/TIE/REST behavior, reverse/ping-pong/random direction, live edit, pattern cue, REC and chord entry have host/emulator regression coverage.
- The FM6 TIE marker uses the high bit of the existing velocity byte; `fm6_step_t` remains 8 bytes.
- 303 and 909 retain their separate original editing paths; FM6-specific cursor/chord editing is isolated.
- `load_sound()` accepts the enumerated historical sound-object lengths and initializes missing LFO groups to Rate=64, Depth=0, Sine, Pitch.
- Current persistence scenario verifies six-note chord data and metadata across autosave/reboot. A dedicated test for every historical sound payload length and round-trip of all three LFO groups is still missing.

## Shared LFO

One reusable LFO primitive serves FM6, 303 and 909 with independent per-instrument state and phase. Common controls are Rate, Depth, Wave and instrument-specific Destination. Host tests cover the primitive, the 303/909 adapters and depth-zero no-op behavior. UI and audio-queue routing are present.

Still unverified:
1. explicit sound-object migration and LFO round-trip tests for all historical payload sizes;
2. command-queue stress under repeated simultaneous LFO changes and other parameter/MIDI traffic;
3. behavior when the 1,024-entry queue is full (the current producer drops new commands);
4. worst-case audio CPU load with six FM6 voices, the 303, 909, LFOs, FX and MIDI active together.

## Final verdict

The FM6 operator kernel is bit-exact against the pinned Felucca core, and the 303/909 DSP ports have meaningful pinned-reference regression coverage. The build and automated suite pass.

The current firmware is **not yet proven full-feature/parity equivalent to the original Felucca FM6 engine**. The main open gaps are the complete FM6 voice/render cross-comparison, voice modes/UNISON, the non-LFO modulation-matrix contract, the missing 32-voice patch bank, and end-to-end audio/headroom validation. The shared LFO persistence/queue stress and worst-case CPU checks also remain open. Physical FM-1 acceptance has not been performed.

## Next order

1. Build a host harness that compiles the pinned complete Felucca FM6 wrapper plus its exact engine submodule alongside the X0X adapter. Feed both identical patches and event timelines.
2. Compare all 32 algorithms, velocities, fresh attack, release, retrigger, stealing, six-note chords and supported voice modes. Report sample error, peak, RMS, DC and first divergence.
3. Instrument the X0X FM6 contribution before mix, after part gain, after FX/master, and after codec scaling. Qualify the six-note chord through the master limiter.
4. Resolve the missing original voice-mode and non-LFO modulation behavior; retain only the explicitly approved LFO simplification.
5. Add historical sound migration/LFO round-trip and command-queue stress tests, then measure worst-case CPU.
6. Rebuild and remeasure RAM/POOL after any source changes. Do not grow static memory casually.
7. Only after automated checks pass, install and audition on the physical FM-1.
