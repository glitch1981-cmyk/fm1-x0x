# FM6 legacy LFO replacement audit

Date: 2026-12-17
Repository: `glitch1981-cmyk/fm1-x0x`
Branch: `work`

## Accepted target

Use one small reusable LFO implementation for FM6, the remaining 303 and TR-909. Each instrument has independent Rate, Depth, Waveform, Destination and Enable settings/state. The original Felucca FM6 LFO is removed as a runtime feature; it must not remain as a second modulation layer.

The replacement must preserve FM6's six-voice synthesis, algorithms, operator envelopes, pitch envelope, feedback, patch selection and all non-LFO patch data.

## Source audit and implementation result

### Runtime state and timing

- `firmware/src/dsp/fm6.h` no longer embeds `fm6_part_clock_t`; it retains only the reusable `x0x_lfo_t mod_lfo` plus `mod_lfo_value`.
- `firmware/src/dsp/fm6_part_clock.h` was deleted; the old 32-sample part-wide LFO clock is gone.
- `firmware/src/dsp/fm6.c` no longer initializes, resets, advances or schedules around the legacy clock. The simplified LFO is the sole FM6 LFO and is applied to Pitch or Timbre in `fm6_begin_voice_frame()`.
- `firmware/src/dsp/fm6_lfo.h` was deleted, including the old reset/sample/delay/key-sync implementation.
- `firmware/src/dsp/lfo.h` remains the reusable simplified LFO implementation and is now FM6's only LFO.

### Synthesis coupling

- `firmware/src/dsp/fm6_voice.h::fm6_voice_prepare()` no longer receives legacy LFO values and no longer calculates legacy Felucca pitch/amplitude modulation. Pitch envelope and operator envelopes remain intact. The shared LFO Amp destination reuses the existing operator AMS sensitivity mapping with the shared Depth; old LAMD/LPMD/LPMS controls are not used.
- The simplified LFO adapter is the only LFO route after replacement. It supports Pitch, modulator Timbre and Amp. Amp uses the existing per-operator AMS sensitivity bytes, so the operator-level AMS control remains functional; the old patch-level LAMD depth is replaced by the shared LFO Depth.
- Operator amplitude sensitivity (AMS), operator envelopes, pitch envelope, fixed/ratio frequency calculation, algorithm routing, feedback and voice allocation are separate synthesis features and must remain unchanged.
- The 155-byte DX7/Felucca patch layout in `fm6_pitch.h` includes legacy LFO byte positions (LFS, LFD, LPMD, LAMD, LKS, LFW, LPMS). The external 155-byte patch layout and bytes remain intact for factory/user patch compatibility; these legacy fields are reserved/ignored by the new runtime. The UI now marks them reserved and does not expose them as controls.

### UI and project settings

- `firmware/src/app/ui.c` currently exposes the old patch LFO page and a separate simplified MOD LFO page. Remove the old patch-LFO controls/page and make the simplified page the sole FM6 LFO page.
- `sound_t` in `firmware/src/app/engine.h` stores FM6 simplified LFO settings (rate/depth/wave/destination); the existing project migration defaults older sound objects to Rate=64, Depth=0, Sine, Pitch.
- Preserve the simplified settings and their backward-compatible defaults. Do not migrate old patch LFO values into the new settings: the two control models are not equivalent.
- The 155-byte patch payload remains byte-for-byte compatible; legacy LFO bytes in old patches are ignored, not rewritten.

### Tests and cleanup targets

- `tests/host/fm6_lfo_test.c` and `tests/host/fm6_part_clock_test.c` were deleted. The FM6 engine test now verifies that changing legacy LFO bytes in an otherwise identical 155-byte patch does not change rendered samples.
- `tests/host/lfo_test.c` already covers the reusable LFO's rate, phase, waveforms, bounds, depth/disable, independent instances and chunk invariance.
- FM6 voice/frame/render tests must be updated only for the changed function contract, then run unchanged synthesis regression assertions.
- Search all code, generated patch tools, UI tests, test harnesses and build manifests for legacy symbols before deleting `fm6_lfo.h` and `fm6_part_clock.h`.

## Expected resource effect

Removing `fm6_part_clock_t` from `fm6_t` should reduce FM6 runtime state. Removing legacy LFO calculations and timing splits should also reduce instructions and code. The shared LFO state remains, so the net static RAM saving must be measured rather than assumed. No new per-sample buffers or static tables are allowed.

Baseline from the last verified target report:
- Static RAM: 97,792 / 98,304 bytes (512 bytes free).
- DSP pool: 335,692 / 344,064 bytes.

The native 100-entry LFO delta table and its generator constants were removed from `tools/gen_fm6_tables.py`; this removes 400 bytes of generated lookup data. The part-clock state and native LFO calculation code were also removed.

Verified AC79 build, run `50138758707` (success):
- Firmware image: 359,128 bytes, down from 360,748 bytes (-1,620 bytes).
- Static RAM `.data + .bss`: 97,792 / 98,304 bytes (unchanged).
- DSP pool: 335,656 / 344,064 bytes, down from 335,692 bytes (-36 bytes).
- Host `sizeof(fm6_t)`: 3,104 bytes, down from 3,140 bytes (-36 bytes).
- `x0x.fwsc`: 609,682 bytes; SHA-256 `429870fe632d955fd7110ff874a86175d57ddde28f79caf6078934efb1c376ce`.
- Host tests, full `tests/run_tests.sh`, FM6 integration/persistence scenarios and emulator UI/audio comparison all passed. Emulator reference: 168,021 samples, peak 0.261, max host difference 3.05e-5, screen and LEDs true.

No physical FM-1 test has been performed. The upstream Felucca FM6 golden-render comparison remains open.

## Safe implementation sequence

1. Remove legacy LFO inputs/calculations from the FM6 voice preparation contract while preserving AMS and pitch-envelope behavior.
2. Remove the part-clock state, 32-sample LFO timing split, legacy key-sync and patch-sync calls from the FM6 adapter.
3. Keep the simplified LFO as FM6's sole LFO and preserve disabled/Depth=0 exact no-op behavior.
4. Remove the obsolete native FM6 LFO UI page/parameters; retain a single simplified page.
5. Keep the 155-byte patch ABI intact and ignore legacy LFO bytes.
6. Remove obsolete headers/tests only after repository-wide reference checks; add regression coverage for FM6 LFO-off baseline and six-voice rendering.
7. Run all host tests, emulator/UI tests, AC79 firmware build and resource reports. Compare FM6 output against the pinned Felucca baseline with its legacy LFO neutralized.
8. Only then connect the same reusable LFO implementation to 303 and TR-909, each with independent settings/state and audited destination mappings.

## Audit conclusion

The old FM6 native LFO runtime, part clock, lookup table, UI page and dedicated host tests have been removed. The simplified shared LFO is now the sole FM6 LFO, with Pitch, Timbre and Amp destinations; Amp retains operator AMS sensitivity. The original 155-byte patch ABI is retained, with legacy patch-level LFO byte positions reserved and ignored. Host tests, emulator checks, full firmware test suite, AC79 build and package attestation pass. Verified savings: 1,620 bytes firmware image, 36 bytes DSP pool/FM6 state, plus the 400-byte generated table removal. Static `.data + .bss` is unchanged. Physical FM-1 acceptance and upstream FM6 reference audio comparison remain open.


## Follow-up signal-path correction (2026-12-17)

The FM6 feedback gain-ramp signedness defect discovered during the post-integration headroom sweep has been fixed in `fm6_span_gain_delta()`. The old expression promoted negative decay differences to unsigned because the frame rounding constant was unsigned. The corrected signed rounding term prevents the feedback operator from jumping to a huge positive gain at a frame boundary. The new headroom regression checks all eight factory patches at velocity 127; worst single-note pre-master peak is 0.686698 against the Felucca-derived 1.464844 ceiling. See `docs/audits/2026-12-17-fm6-upstream-core-comparison.md` for measurements and test evidence. The AC79 build after this DSP fix remains pending, and physical FM-1 listening is still required.


## Final target-build confirmation (2026-12-17)

The full AC79 build, repository test suite, checksum generation and signed build-provenance attestation all passed on commit `ca789359331dd693811ebb97961e53e7137f3c04`, workflow run `50152981353`. This run includes the negative-ramp assertion and eight-patch headroom regression in `tests/run_tests.sh`.

- FM-1 package: 609682 B, identity `FM-1_900`; application image: 371368 B; loader: 6526 B.
- Static RAM: 97816 / 98304 B (488 B free); DSP pool: 335700 / 344064 B.
- `x0x.fwsc` SHA-256: `22f1cf8ef9c557a26c683ec7ec22ec594c9106b06ecb4ca2c3cba768d31f39e8`.
- `x0x-app.bin` SHA-256: `f418f4976c375f69327e9f943dfe1684a560575074f5cc1ec2fcafa845f2de55`.
- Artifact ID `17161484471`; artifact ZIP SHA-256: `203779c0a0729a70e8e8d72c47ab0480ecf76a610d2fc857220a1cb2db6531ca`.
- Host + emulator workflow `50152980319` also passed, including all 8 factory patch headroom checks.

This is a CI-verified FM-1_900 build suitable for the next physical-device validation step. It is not a release approval: physical FM-1 audio/control acceptance and full end-to-end Felucca engine golden-render comparison remain open.
