# FM6 legacy LFO replacement audit

Date: 2026-12-17
Repository: `glitch1981-cmyk/fm1-x0x`
Branch: `work`

## Accepted target

Use one small reusable LFO implementation for FM6, the remaining 303 and TR-909. Each instrument has independent Rate, Depth, Waveform, Destination and Enable settings/state. The original Felucca FM6 LFO is removed as a runtime feature; it must not remain as a second modulation layer.

The replacement must preserve FM6's six-voice synthesis, algorithms, operator envelopes, pitch envelope, feedback, patch selection and all non-LFO patch data.

## Source audit (current branch before code changes)

### Runtime state and timing

- `firmware/src/dsp/fm6.h` embeds both `fm6_part_clock_t clock` and the new `x0x_lfo_t mod_lfo` plus `mod_lfo_value` in `fm6_t`.
- `firmware/src/dsp/fm6_part_clock.h` wraps the legacy Felucca LFO and advances it on a 32-sample part-wide clock.
- `firmware/src/dsp/fm6.c` initializes/resets the legacy clock during init and patch sync, splits rendering at its frame boundary, advances it, and resets it on note-on. The shared LFO is separately advanced and applied to Pitch or Timbre in `fm6_begin_voice_frame()`.
- `firmware/src/dsp/fm6_lfo.h` contains the legacy reset/sample/delay/key-sync implementation.
- `firmware/src/dsp/lfo.h` contains the reusable simplified LFO implementation already used by FM6 as an additive layer.

### Synthesis coupling

- `firmware/src/dsp/fm6_voice.h::fm6_voice_prepare()` currently receives legacy `lfo_value/lfo_delay` and calculates native pitch modulation from patch LPMD/LPMS and amplitude modulation from LAMD. These calculations must be removed from the FM6 voice preparation path.
- The simplified LFO adapter currently supplies additive pitch or modulator-timbre offsets. That adapter remains the only LFO route after replacement.
- Operator amplitude sensitivity (AMS), operator envelopes, pitch envelope, fixed/ratio frequency calculation, algorithm routing, feedback and voice allocation are separate synthesis features and must remain unchanged.
- The 155-byte DX7/Felucca patch layout in `fm6_pitch.h` includes legacy LFO byte positions (LFS, LFD, LPMD, LAMD, LKS, LFW, LPMS). Keep the external 155-byte patch layout and bytes intact for factory/user patch compatibility, but treat these legacy fields as reserved/ignored by the new runtime. Do not shrink or shift the patch format.

### UI and project settings

- `firmware/src/app/ui.c` currently exposes the old patch LFO page and a separate simplified MOD LFO page. Remove the old patch-LFO controls/page and make the simplified page the sole FM6 LFO page.
- `sound_t` in `firmware/src/app/engine.h` stores FM6 simplified LFO settings (rate/depth/wave/destination); the existing project migration defaults older sound objects to Rate=64, Depth=0, Sine, Pitch.
- Preserve the simplified settings and their backward-compatible defaults. Do not migrate old patch LFO values into the new settings: the two control models are not equivalent.
- The 155-byte patch payload remains byte-for-byte compatible; legacy LFO bytes in old patches are ignored, not rewritten.

### Tests and cleanup targets

- `tests/host/fm6_lfo_test.c` and `tests/host/fm6_part_clock_test.c` exercise the legacy implementation and should be removed/replaced with tests proving there is no legacy clock dependency.
- `tests/host/lfo_test.c` already covers the reusable LFO's rate, phase, waveforms, bounds, depth/disable, independent instances and chunk invariance.
- FM6 voice/frame/render tests must be updated only for the changed function contract, then run unchanged synthesis regression assertions.
- Search all code, generated patch tools, UI tests, test harnesses and build manifests for legacy symbols before deleting `fm6_lfo.h` and `fm6_part_clock.h`.

## Expected resource effect

Removing `fm6_part_clock_t` from `fm6_t` should reduce FM6 runtime state. Removing legacy LFO calculations and timing splits should also reduce instructions and code. The shared LFO state remains, so the net static RAM saving must be measured rather than assumed. No new per-sample buffers or static tables are allowed.

Baseline from the last verified target report:
- Static RAM: 97,792 / 98,304 bytes (512 bytes free).
- DSP pool: 335,692 / 344,064 bytes.

No target build or post-change memory measurement has been performed as part of this audit.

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

The old and simplified FM6 LFOs are currently both present and active as separate paths. The clean replacement is technically well scoped: remove the old part-clock/LFO runtime and its UI controls, preserve the patch byte layout for compatibility, and retain the existing simplified LFO adapter. Code changes and verification are still pending.
