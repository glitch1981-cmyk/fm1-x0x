# FM6 integration scope and preservation rules

Date: 2026-12-17
Repository: glitch1981-cmyk/fm1-x0x
Branch: work

This document supersedes any earlier plan text that proposed changing the remaining 303 or TR-909 UI, sequencer workflow, DSP, parameters, or display.

## Fixed instrument boundaries

### FM6
- Preserve the original FM6 sound engine and its complete original feature set.
- Preserve original FM6 algorithms, patch/macro parameters, parameter ranges, envelopes, modulation, voice behavior, note/chord behavior, and sonic response.
- Adapt the FM6 sequencer interaction and visual presentation using the useful interaction principles and visual language already present in the 303 UI.
- This is a UI/sequencer adaptation for FM6 only. It is not a 303 sound-engine adaptation.
- The adapted FM6 must use the existing shared X0X transport, timing, mixer, and project infrastructure so that it plays correctly alongside the other two parts.

### Remaining 303
- Treat the original 303 implementation as frozen.
- Do not change its DSP, parameters, sequencer behavior, page layout, encoder behavior, recording behavior, or display.
- Do not add FM6-oriented cursor pages or new step-editing workflows to the 303.

### TR-909
- Treat the original TR-909 implementation as frozen.
- Do not change its DSP, parameters, sequencer behavior, drum grid, hit/accent editing, page layout, encoder behavior, or display.

## System integration requirements

FM6, 303, and TR-909 must continue to operate together as the original X0X project intends:
- one coherent transport and tempo;
- correct per-part event timing and note lengths;
- correct shared mixing/output behavior;
- pattern and project operations must not corrupt or reinterpret another part's data;
- FM6 changes must not regress 303 or TR-909 behavior.

## Implementation rules

1. Make changes only in FM6-specific code paths unless a shared integration change is demonstrably required for FM6.
2. If a shared file must be touched, guard the new behavior so it is active only for FM6. Prove with regression tests that 303 and TR-909 behavior is unchanged.
3. Do not modify 303/TR-909 code merely to make the three interfaces look uniform.
4. Do not copy the 303 synthesis engine, 303 parameter model, or 303 recording semantics into FM6.
5. Compare FM6 behavior against the original Felucca FM6 source and preserve the original FM6 engine contract.
6. Trace and fix FM6 distortion at its actual source. Do not reduce gain as a masking workaround.
7. Do not publish a flashable candidate until host tests, emulator UI tests, target build, FM6 golden-render comparison, and memory/CPU checks pass.
8. CI and emulator success are not physical FM-1 validation. Only the user's device test can establish that.

## Required order

1. Preserve a known-good Git checkpoint and inspect all current unrequested 303/TR-909 changes.
2. Revert only changes that alter the original 303 or TR-909 behavior, without disturbing FM6 integration work or shared infrastructure required by FM6.
3. Add regressions proving the 303 and TR-909 paths remain unchanged.
4. Complete FM6 golden-reference comparison against the pinned original Felucca source.
5. Restore and verify all original FM6 macro/patch controls and feature behavior.
6. Trace the FM6 audio path end-to-end and resolve the reported dirty/distorted sound.
7. Adapt the FM6 sequencer UI to the 303 interaction principles while keeping the 303 itself unchanged.
8. Verify that FM6, 303, and TR-909 play together correctly.
9. Only then prepare a firmware candidate for physical FM-1 testing.

## Current checkpoint

At the time this scope was written:
- branch `work` head: `87e0f4319b11022348f10a62e16fc25cc1347d20`;
- latest host workflow: success;
- latest firmware build/attestation workflow: success;
- these CI results do not establish FM6 sonic equivalence or physical FM-1 operation;
- prior commits on this branch introduced 303-specific cursor/STEP UI changes and TR-909 display changes. These are outside the fixed scope above and must be reviewed and safely reverted before further feature work;
- no claim is made that those out-of-scope changes have already been reverted.
