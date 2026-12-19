# FM6 paired audio comparison — baseline result

Date: 2026-12-19  
Repository: `glitch1981-cmyk/fm1-x0x`  
Branch: `work`  
Tested code commit: `21923c8f4afb36d2900cfa7ca3cdbed6bb279087`  
GitHub Actions run: https://github.com/glitch1981-cmyk/fm1-x0x/actions/runs/50460310459

## Purpose and method

This is the first paired sample-by-sample render comparison between the complete pinned Felucca FM6 wrapper/voice manager and the X0X FM6 adapter.

Both executables receive the same 155-byte patch and the same event timeline:
- MIDI note 60, velocity 100;
- 44,160 mono samples at 44.1 kHz;
- note-off at sample 22,048;
- 32-sample render blocks.

The eight X0X factory patches are tested. For this engine-only baseline, only the original Felucca patch LFO pitch and amplitude depths (`FP_LPMD`, `FP_LAMD`) are set to zero before the shared patch bytes are supplied to both renderers. This isolates the voice engine from the intentionally replaced Felucca patch LFO. The X0X shared LFO is disabled for this baseline and remains a separate feature to test.

The upstream renderer writes int32 samples; X0X writes float samples. The comparator fits one global scale factor before calculating correlation and normalized RMS error. The fitted scale is approximately 32,768 for every patch, consistent with the different raw output formats.

## Results

| Factory patch | Correlation | Whole-trace NRMSE | Attack NRMSE | Held NRMSE | Release NRMSE |
|---|---:|---:|---:|---:|---:|
| 1 — TINE EP | 0.999999997 | 0.00726% | 0.00453% | 0.00527% | 0.0412% |
| 2 — BELL | 0.999999985 | 0.0174% | 0.00857% | 0.0140% | 0.0367% |
| 3 — ROUND BASS | 0.999999994 | 0.0113% | 0.00810% | 0.0110% | 0.0878% |
| 4 — BRASS SECT | 0.999999993 | 0.0117% | 0.00721% | 0.00886% | 0.0477% |
| 5 — SOFT PAD | 0.999999971 | 0.0239% | 0.556% | 0.0234% | 0.0232% |
| 6 — WOOD BARS | 0.999999960 | 0.0283% | 0.00883% | 0.0472% | 27.03% |
| 7 — DRAWBARS | 0.999999994 | 0.0105% | 0.0104% | 0.0103% | 0.0479% |
| 8 — NYLON PICK | 0.999999978 | 0.0212% | 0.00816% | 0.0232% | 0.707% |

The large relative release error for WOOD BARS is in a nearly silent tail: upstream release RMS is approximately 1.10 int32 units and the fitted absolute error RMS is approximately 0.30 units. Its whole-trace NRMSE is 0.0283%. This should remain visible in the report, but it is not evidence of a large audible mismatch by itself.

SOFT PAD has a 0.556% relative error in the first 2,048 attack samples; its held, release and whole-trace errors remain low. This needs a targeted attack-window check in the next test expansion.

## Six-note chord comparison

A second pass renders six simultaneous notes (60, 64, 67, 71, 74, 77), all at velocity 100, with all six released together at sample 22,048. It uses the same eight factory patches and the same neutral original-LFO baseline.

GitHub Actions run: https://github.com/glitch1981-cmyk/fm1-x0x/actions/runs/50460546478

| Factory patch | Correlation | Whole-chord NRMSE | Held NRMSE | Release NRMSE |
|---|---:|---:|---:|---:|
| 1 — TINE EP | 0.999999986 | 0.0168% | 0.0122% | 0.1105% |
| 2 — BELL | 0.999999928 | 0.0380% | 0.0309% | 0.0796% |
| 3 — ROUND BASS | 0.999999970 | 0.0245% | 0.0240% | 0.1989% |
| 4 — BRASS SECT | 0.999999967 | 0.0258% | 0.0202% | 0.1302% |
| 5 — SOFT PAD | 0.999999925 | 0.0386% | 0.0535% | 0.0312% |
| 6 — WOOD BARS | 0.999999789 | 0.0650% | 0.1175% | 58.92% |
| 7 — DRAWBARS | 0.999999975 | 0.0225% | 0.0220% | 0.1023% |
| 8 — NYLON PICK | 0.999999884 | 0.0482% | 0.0538% | 1.632% |

The apparently large WOOD BARS release percentage again comes from a nearly silent tail: upstream release RMS is approximately 1.93 int32 units and fitted absolute error RMS is approximately 1.14 units. NYLON PICK's release error is approximately 1.78 int32 units RMS. These are small absolute residuals, despite the relative percentage.

Across all eight patches, six-note chord correlation is at least 0.999999789 and whole-trace NRMSE is at most 0.0650%. This supports close parity of the six-voice summed render before the X0X mixer and master chain.

## Note and velocity matrix

The harness was then expanded to test every factory patch at three pitches and three velocities:
- MIDI notes: 36, 60, 84;
- velocities: 32, 80, 127;
- all 8 factory patches;
- 72 additional single-note timelines, each with the same 44,160-sample render and note-off event.

GitHub Actions run: https://github.com/glitch1981-cmyk/fm1-x0x/actions/runs/50460708605

Across all 72 cases:
- minimum correlation: 0.999999786;
- maximum whole-trace NRMSE: 0.0654%;
- worst case: WOOD BARS, MIDI 84, velocity 32;
- fitted X0X-to-upstream gain remains approximately 32,768.

The worst case remains a small absolute waveform residual; it does not indicate a large level or pitch divergence. This expands the evidence beyond the default middle-register, velocity-100 test.

## Retrigger and voice-steal comparisons

Two more event timelines were added for every factory patch. The retrigger case starts one note, retriggers that same note while it is held, then releases it. The steal case starts six held notes, adds a seventh note after 11,008 samples (forcing one of the six voices to be replaced), then releases all notes.

GitHub Actions run: https://github.com/glitch1981-cmyk/fm1-x0x/actions/runs/50460884865

| Factory patch | Retrigger NRMSE | Retrigger correlation | Steal NRMSE | Steal correlation |
|---|---:|---:|---:|---:|
| 1 — TINE EP | 0.0067% | 0.999999998 | 0.0166% | 0.999999986 |
| 2 — BELL | 0.0132% | 0.999999991 | 0.0359% | 0.999999936 |
| 3 — ROUND BASS | 0.0093% | 0.999999996 | 0.0237% | 0.999999972 |
| 4 — BRASS SECT | 0.0115% | 0.999999993 | 0.0259% | 0.999999967 |
| 5 — SOFT PAD | 0.0723% | 0.999999738 | 0.0404% | 0.999999918 |
| 6 — WOOD BARS | 0.0225% | 0.999999975 | 0.0603% | 0.999999818 |
| 7 — DRAWBARS | 0.0105% | 0.999999994 | 0.0229% | 0.999999974 |
| 8 — NYLON PICK | 0.0157% | 0.999999988 | 0.0449% | 0.999999899 |

The worst whole-trace NRMSE is 0.0723% in the retrigger test and 0.0603% in the voice-steal test. Correlation remains above 0.9999997 for all tested patches. Some release-window percentages are elevated where the released signal is very quiet; the whole-trace residual remains small.

These results support close parity for same-note retrigger and six-voice allocation/steal behavior in the tested timeline. They do not yet cover repeated steals, stealing a released voice, multiple simultaneous releases at different times, or a held bass note protected through a long sequence of steals.

## Interpretation

- The full-wrapper baseline now compiles and passes in CI.
- All eight factory patches have correlation above 0.99999996 after one global scale fit.
- Whole-trace NRMSE ranges from 0.00726% to 0.0283%.
- No FM6 DSP source was modified for this test; this commit series adds the paired harness, comparator and CI wiring only.
- The earlier exploratory run with original LFO depths active showed large differences on LFO-bearing patches. The baseline now neutralizes the correct named patch fields (`FP_LPMD` and `FP_LAMD`), so the remaining results are not explained by the original patch LFO.

This is strong evidence that the single-note factory-patch voice render path is closely aligned with Felucca when the intentionally replaced patch LFO is excluded. It is not yet proof of full instrument parity.

## Remaining comparison work

1. Repeat the baseline at multiple MIDI notes and velocities, including low velocity and maximum velocity.
2. Compare six-note chords and the summed output, then test note-off, retrigger and voice stealing under polyphony.
3. Add custom patches that exercise all 32 algorithms, fixed-frequency operators, key scaling, velocity sensitivity and pitch-envelope extremes.
4. Test the shared X0X LFO separately against its own specified behavior; do not compare it as though it were the original Felucca patch LFO.
5. Compare the FM6 part output through the X0X mixer, effects, master limiter and final codec scaling.
6. Re-measure target RAM, DSP POOL and worst-case CPU after any DSP change, then perform physical FM-1 listening and control tests.

No physical FM-1 listening or control test is claimed.
