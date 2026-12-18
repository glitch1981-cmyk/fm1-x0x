# FM6 pinned-reference CI results

Date: 2026-12-18
Branch: `work`
X0X commit tested: `86bece75e30023bb27848adea813c2dfaaddb94c` (reference workflow) / `105ade4a562946f2ddbcf6d56b1937e959d4427a` (current branch head at audit time)

## Reproducible source inputs

- Felucca: `hugelton/Felucca@f5b8b5d84fa322ec662f8918d78701a7366345d9`
- Felucca-Engines: `9a304aac5b2c29b14f38b8c7777f2dea5531bb92`, resolved through the pinned Felucca submodule gitlink.
- Felucca BSP: exact submodule gitlink from the same Felucca revision.
- CI generates the original Felucca tables, FM6 factory patches and sample header before compiling its unmodified `tests/fm6_test.c` against `tests/hostsim.c`.

## CI results

- Original Felucca FM6 reference regression: PASS.
  Run: https://github.com/glitch1981-cmyk/fm1-x0x/actions/runs/50383400082
- X0X FM6 DSP host tests: PASS.
  Run: https://github.com/glitch1981-cmyk/fm1-x0x/actions/runs/50383400143

The original Felucca regression passed its 32-algorithm carrier-count checks, operator-envelope stages and voice retirement, deterministic fresh-note rendering, click-free same-note retrigger, factory-patch DC/clipping checks, macro direction tests, patch/SysEx format checks, and six-voice engine cap.

Reference measurements printed by Felucca's own test:
- Worst factory-patch peak: 22,850 with `VOICE_FS = 24,000`.
- Worst absolute mean/DC: 5.7.
- Attack-to-L1 timing at operator rates 60 / 80 / 99: 78 / 8 / 1 control blocks.
- The original test explicitly reports that host instruction cost is not measured on this Linux runner.

## What this establishes — and what it does not

This is the first CI run that compiles and executes the complete pinned original Felucca FM6 wrapper through its own host simulation and real Felucca-Engines submodule. It establishes that the reference environment is reproducible and that the upstream engine's own regression suite passes.

The separate X0X FM6 host suite also passes at the same workflow revision.

**This is not yet a sample-by-sample Felucca-versus-X0X render comparison.** The two suites currently validate each implementation independently. The next required test is a paired renderer that feeds identical 155-byte patches and event timelines into both engines, exports raw per-sample audio, and reports gain-normalized error, correlation, peak/RMS/DC and first divergence. It must cover fresh attack, release, retrigger, six-note chords, voice stealing and non-LFO modulation routes.

No firmware DSP source was changed for this CI integration. No physical FM-1 listening or control test was performed.
