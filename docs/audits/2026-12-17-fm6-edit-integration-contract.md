# FM6 EDIT integration contract

Date: 2026-12-17
Repository: glitch1981-cmyk/fm1-x0x
Branch: work
Reference: hugelton/Felucca `f5b8b5d84fa322ec662f8918d78701a7366345d`, `firmware/src/eng_fm6.c`

## Purpose

Restore the eight Felucca FM6 EDIT controls without changing the 155-byte voice format or rewriting the user's patch. The renderer must consume an effective patch derived from the stored patch plus the EDIT values. The stored patch remains the source of truth for project save/load and raw patch editing.

## Control contract

| Index | Control | Range | Default | Felucca behavior |
|---:|---|---:|---:|---|
| E0 | ALG | 0..32 | 0 | 0 = patch algorithm; 1..32 selects algorithm 0..31 |
| E1 | FB | -7..7 | 0 | Add to patch feedback, clamp 0..7 |
| E2 | MLVL | -64..63 | 0 | Modulator output-level offset; one unit = 24 microsteps; renderer combines this with matrix CUT |
| E3 | MRAT | -16..16 | 0 | Add to coarse frequency (0..31) for ratio-mode modulators only |
| E4 | MEG | -64..63 | 0 | Shift each modulator envelope rate; `meg = clamp(E4,-64,63)*40/64`, then each R1..R4 becomes clamp(rate - meg, 0, 99) |
| E5 | VMOD | -7..7 | 0 | Add to modulator velocity sensitivity, clamp 0..7 |
| E6 | DTUN | 0..127 | 0 | Carrier detune spread; `step = E6*(12*13981)/127` Q24 log-frequency units |
| E7 | SLOT | 0..40 | 0 | F1..F8 = factory slots 0..7; OWN = 8; B1..B32 = 9..40 where the optional bank voice exists |

## Effective-patch algorithm

For every rebuild:

1. Copy the complete sanitized 155-byte stored patch to a separate effective-patch buffer.
2. Select algorithm: if E0 is 1..32, use E0-1; otherwise use the patch's `ALG & 31`.
3. Select feedback: clamp(`patch.FB + E1`, 0, 7).
4. Ask the original FM6 carrier-mask routine for the selected algorithm. Operator order is the original patch order; do not infer carriers from the current patch's algorithm when E0 overrides it.
5. For each operator:
   - Clear its detune entry before applying anything.
   - If it is a carrier, assign the next carrier spread multiplier from `{0,+1,-1,+2,-2,+3}` times the Q24 step and do not apply modulator edits to it.
   - Otherwise, when frequency mode is ratio (`MODE == 0`), clamp `COARSE + E3` to 0..31.
   - Shift all four envelope rates by subtracting MEG and clamp each to 0..99.
   - Clamp `VEL SENS + E5` to 0..7.
6. Preserve all other bytes exactly, including fixed-frequency operators, levels, envelopes on carriers, pitch EG, LFO settings, transpose, and voice name.
7. Reinitialize/reset the FM6 LFO from the effective patch when the patch or any EDIT control changes, following Felucca's `fm6_lfo_reset()` behavior.

The effective patch and selected algorithm/feedback/detune values must be the only inputs used by the FM6 voice renderer. The stored patch must never be modified by EDIT application.

## SLOT ownership contract

- SLOT is a patch-source selector, not a stored patch byte.
- When leaving OWN for a factory/bank slot, preserve the current OWN patch separately.
- Returning to OWN restores that saved patch.
- Loading a factory/bank patch must not destroy the saved OWN patch.
- An empty bank slot must be rejected and the previous SLOT value retained.
- Project/preset serialization must store the resolved 155-byte patch; bank slot numbers must not become a dependency for later playback.
- If bank storage is not implemented in this target, expose only F1..F8 and OWN; do not show nonfunctional B1..B32 entries.

## Integration boundaries

- FM6 EDIT state must be stored with the FM6 sound/project state and restored on project load.
- EDIT writes must reach the audio side through the existing command/publication boundary; do not write ISR-owned effective-patch memory from the UI/main loop.
- FM6-only routing is required. Do not change 303 or TR-909 parameter descriptors, queues, rendering, or UI behavior.
- Keep raw patch-byte editing independent of EDIT controls.
- Do not compensate for missing modulation or gain parity by changing mixer level.

## Required regression tests

1. Defaults reproduce the unmodified patch byte-for-byte in the effective buffer; algorithm and feedback equal the patch values; all detunes are zero.
2. Each E0 value 1..32 selects the expected algorithm; E0=0 restores patch algorithm.
3. E1 extremes clamp feedback to 0 and 7.
4. E2 is passed as the original MLVL microstep offset and combines with CUT in the render path.
5. E3 changes only ratio-mode modulator coarse values; fixed-mode operators and carriers remain unchanged.
6. E4 changes only modulator R1..R4, including exact integer rounding at both extremes.
7. E5 changes only modulator velocity sensitivity and clamps 0..7.
8. E6 uses the exact Q24 conversion and carrier order for at least 1, 2, 3 and 6 carriers.
9. Patch replacement invalidates/rebuilds the effective cache; EDIT changes do likewise; unchanged state does not rebuild each audio block.
10. SLOT OWN round-trip preserves the original own patch; invalid/empty slots do not alter it.
11. Existing 303/TR-909 golden-render and emulator regressions remain unchanged and pass.

## Implementation status (2026-12-17)

Implemented and committed on branch `work`:

- Seven sound macros ALG, FB, MLVL, MRAT, MEG, VMOD and DTUN are stored in `sound_t.fm6_edit[7]`.
- The FM6 UI exposes them on EDIT / EDIT 2 pages. Signed controls use offset UI ranges but retain their original signed values in project data.
- Main-loop changes enter the audio ISR through a dedicated `C_FEDIT` command; the DSP applies them to an effective patch, leaving the stored 155-byte patch untouched.
- Project loading accepts both the previous sound payload size and the extended payload. Older projects default the appended EDIT values to zero; loaded values are clamped to the source-defined ranges.
- Host FM6 DSP tests and browser-emulator UI build pass at branch head `b464ce2946f43d55fa67b50962ae3ef23ee867d0`.
- AC79 target firmware build, repository test suite, artifact checksum verification and signed source-provenance verification pass at the same head.
- Target memory report: image 358,840 B; `.data + .bss` 97,984 / 98,304 B; DSP pool 335,000 / 344,064 B. The 1,024-byte FM6 scratch buffer was moved from the DSP pool to BSS; the FM6 source patch snapshot remains separate for safe publication.
- Verified package artifact: workflow run `50036385626`, artifact `17107421418`. `x0x.fwsc` SHA-256 `616238734f0c87f926bfa161920ae0671599fa7e9d0f933474291de2f310ac4f`; `x0x-app.bin` SHA-256 `7886a47a1eb478c625637f72ebf7999f8ef4541dea4d9d90756d116af8da9b24`.

Implemented in the current work branch:

- SLOT selects F1..F8 or OWN. OWN is stored as a separate 155-byte patch; changing to factory slots never overwrites it, and returning to OWN restores it.
- Earlier sound objects migrate by treating their previously resolved FM6 patch as OWN. B1..B32 remain hidden/unavailable until bank storage is implemented.

Not implemented or not yet parity-verified:
- The full Felucca modulation matrix, including CUT/SHP/PIT routing. MLVL currently reaches the modulator-level input, but CUT is not combined with it.
- Original LFO waveform/key-sync/reset behavior and complete patch-field parity.
- Golden audio comparison against the pinned upstream FM6 engine, target CPU/RAM/headroom qualification and physical FM-1 testing.

No flashable candidate is approved.
