# FM6 upstream core differential comparison

Date: 2026-12-17
Target: X0X FM6 renderer
Reference: hugelton/Felucca `firmware/src/fm6_core.c`
Pinned reference commit: `f5b8b5d84fa322ec662f8918d78701a7366345d9`

## Method

Added `tests/host/fm6_upstream_core_test.c`. It contains an independent reference implementation of the upstream full-block `fm6_core_render()` operator loop, feedback path and 32-algorithm routing. The X0X side calls `fm6_span_core_run()`. The test uses the generated SINE and Exp2 tables and compares raw integer Q24 output and operator/feedback state.

The test deliberately does not call X0X's renderer to calculate its reference result. The reference algorithm-routing table is separately embedded from the pinned upstream source.

## Coverage

- All 32 Felucca FM6 algorithms.
- 128 deterministic randomized operator-state cases per algorithm.
- Full 32-sample block rendering.
- Segmented rendering with a sequence of nonuniform spans within the same 32-sample frame.
- Exact equality of every output sample.
- Exact equality of the two feedback delay values.
- Exact equality of final operator phase and gain state.

Total: 8,192 cases (4,096 full-block and 4,096 segmented comparisons).

## Result

The differential test passed in the FM6 host workflow on commit `1e02bbbebd74f84c764be70ef01eb768db38add4`, workflow run `50148762564`. The same test is included in `tests/run_tests.sh` for the full repository build/test job.

Observed result: bit-exact sample and state match for the tested core kernel, across all algorithms and both rendering modes.

## Scope limitation

This is a core-kernel comparison, not a full end-to-end Felucca engine golden render. It does not yet compare:
- envelope and pitch-envelope state progression across note events;
- factory patch interpretation and all eight macro controls;
- note allocation, voice stealing, retrigger and note-off lifecycle;
- LFO behavior (the old Felucca LFO is intentionally replaced by the approved simplified LFO);
- FM6 part gain, stereo mix, sends, master processing and final codec scaling.

Those checks remain open. The user's earlier report of dirty/distorted FM6 audio must not be dismissed based on this kernel test. Full signal-path/headroom analysis and a physical FM-1 listening test are still required.


## Feedback gain-ramp regression found and fixed (2026-12-17)

The original randomized kernel comparison covered positive gain ramps but did not include a negative gain ramp across successive voice frames. The FM6 headroom sweep exposed a signedness defect in `fm6_span_gain_delta()`: adding the unsigned `FM6_SPAN_FRAME >> 1` rounding term converted a negative signed difference to unsigned before the right shift. For a representative decay from 741455 to 740201, the result was +134217689 instead of -39. This caused the feedback operator gain to jump upward on the next 32-sample frame and produced severe pre-master overload.

Fix: cast the rounding term to `int32_t` before addition. Added explicit sign/rounding regression checks and a factory-patch headroom test. No algorithm table, factory patch, envelope curve, feedback coefficient or output-scale constant was changed.

Post-fix host sweep (velocity 127, 4096 samples per case): all 8 factory patches pass the Felucca single-voice ceiling of 2*VOICE_FS (1.464844 in normalized float units). Worst single-note peak: 0.686698. Worst six-note chord peak: 3.033005. Before the fix, measured peaks reached 23.43 for one voice and 115.67 for six voices.

The FM6 host job passed on commit `ca789359331dd693811ebb97961e53e7137f3c04`, run `50152980319`. The matching full AC79 build/test workflow is queued as run `50152981353`; its completion is still required before calling this firmware candidate build-verified. Physical FM-1 listening remains open.


## Final target-build confirmation (2026-12-17)

The full AC79 build, repository test suite, checksum generation and signed build-provenance attestation all passed on commit `ca789359331dd693811ebb97961e53e7137f3c04`, workflow run `50152981353`. This run includes the negative-ramp assertion and eight-patch headroom regression in `tests/run_tests.sh`.

- FM-1 package: 609682 B, identity `FM-1_900`; application image: 371368 B; loader: 6526 B.
- Static RAM: 97816 / 98304 B (488 B free); DSP pool: 335700 / 344064 B.
- `x0x.fwsc` SHA-256: `22f1cf8ef9c557a26c683ec7ec22ec594c9106b06ecb4ca2c3cba768d31f39e8`.
- `x0x-app.bin` SHA-256: `f418f4976c375f69327e9f943dfe1684a560575074f5cc1ec2fcafa845f2de55`.
- Artifact ID `17161484471`; artifact ZIP SHA-256: `203779c0a0729a70e8e8d72c47ab0480ecf76a610d2fc857220a1cb2db6531ca`.
- Host + emulator workflow `50152980319` also passed, including all 8 factory patch headroom checks.

This is a CI-verified FM-1_900 build suitable for the next physical-device validation step. It is not a release approval: physical FM-1 audio/control acceptance and full end-to-end Felucca engine golden-render comparison remain open.
