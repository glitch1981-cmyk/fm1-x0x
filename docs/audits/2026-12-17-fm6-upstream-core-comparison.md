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
