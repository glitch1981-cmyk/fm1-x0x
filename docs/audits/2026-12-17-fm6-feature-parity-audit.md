# FM6 feature-parity audit against original Felucca

Date: 2026-12-17
Repository: `glitch1981-cmyk/fm1-x0x`
Branch: `work`
Pinned source: `hugelton/Felucca` commit `f5b8b5d84fa322ec662f8918d78701a7366345d`

## Result

The target firmware now builds and the current host/emulator/reference suites pass, including 303/TR-909 DSP reference checks. That does **not** establish FM6 feature parity with Felucca. A source comparison confirms that the current X0X adapter is a narrower integration than the original Felucca FM6 engine.

## Confirmed differences

### 1. The eight original FM6 EDIT macros are not integrated

Felucca's `eng_fm6.c` defines eight engine EDIT controls (`P_E0..P_E7`) and applies them in `fm6_sync()` to a cached effective patch:

- **ALG** — selects the algorithm, with the patch's own algorithm as PAT/default.
- **FB** — offsets patch feedback.
- **MLVL** — adjusts the output level of every modulator (non-carrier), changing brightness.
- **MRAT** — offsets coarse ratio for ratio-mode modulators.
- **MEG** — shifts modulator envelope rates.
- **VMOD** — offsets modulator velocity sensitivity.
- **DTUN** — spreads carrier pitches.
- **SLOT** — selects F1..F8, OWN, and (in the pinned source) B1..B32 bank voices; OWN is preserved when browsing factory/bank patches.

In the X0X port, `firmware/src/dsp/fm6.c` renders directly from `fm->patch`; it does not build an effective patch from these eight controls. `firmware/src/app/engine.h` has no FM6 engine-edit target, and `engine.c`'s `engine_nparams()` / `engine_param()` / `apply_param()` have no FM6 edit-parameter route. The UI exposes a factory-patch selector and raw patch-byte pages, but not the original eight macro controls or SLOT/OWN behavior.

**Impact:** the FM6 patch can be loaded and edited at byte level, but the original Felucca macro layer and its sound-shaping behavior are absent. This is a confirmed feature gap, not a speculative audio issue.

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

The current adapter still initializes its part clock with a fixed `SINE` source. Implementation and tests for the simplified LFO remain outstanding; no parity or completion claim is made yet.

## Audio-path investigation

The X0X route is:

1. `fm6_render(&fm6, fm6_buf, n)` produces a mono float buffer.
2. The FM6 part level / pan / reverb / delay glides are applied in `engine.c`.
3. `fxbus_process_st()` combines the dry and send buses.
4. `master_process_st()` applies the master stage.
5. The final limiter/clamp and codec scaling convert to 24-bit output.

The FM6 adapter currently has its own per-voice amp ramp, DC blocker and `FM6_OUTPUT_SCALE`. These must be compared numerically with Felucca's `VOICE_FS`, shared voice amplitude ramp and FM6 render accumulation before changing any gain. Do not compensate for a suspected mismatch by arbitrarily lowering the FM6 mixer level.

## Required next work

1. Add a field-by-field table mapping all 155 patch bytes and all eight Felucca EDIT controls to the X0X representation.
2. Implement the effective-patch layer and FM6-only EDIT parameter routing, preserving the original ranges, defaults, clamping and SLOT/OWN semantics where storage allows.
3. Implement the approved simple FM6 LFO (Rate, Depth, Sine/Triangle/Square, Pitch/Timbre destination). Do not port the full Felucca modulation matrix solely for parity; retain only modulation routes required by the simplified controls and prove that depth zero leaves the patch sound unchanged.
4. Compare the X0X renderer against pinned Felucca reference renders at identical patch, note, velocity, sample rate and event timing. Include one voice, six-voice chords, retrigger, release, algorithm/feedback extremes, fixed/ratio operators and LFO variants.
5. Measure target CPU, RAM and clipping/peak headroom with FM6 alone and with 303 + 909 playing.
6. Keep the 303 and TR-909 paths frozen. Any shared integration changes must be guarded and covered by existing regression suites.

## Current validation boundary

- Host FM6 tests and emulator UI regressions: pass.
- Target AC79 firmware build and repository test command: pass.
- 303/TR-909 DSP golden renders and pinned reference comparisons: pass.
- FM6 Felucca feature parity and golden-render comparison: **not yet passed**.
- Physical FM-1 testing: **not performed**.

No flashable candidate is approved until the FM6 parity, audio-path, and resource gates above pass.
