# 303 / TR-909 shared LFO destination audit

Date: 2026-12-17
Repository: `glitch1981-cmyk/fm1-x0x`
Branch: `work`

## Accepted architecture

One reusable simplified LFO implementation serves FM6, the remaining 303 and the TR-909. Each part owns independent settings and phase; this is not one global modulation signal. LFO defaults to Depth=0, which must be an exact audio no-op. UI changes must reach the DSP through the audio command queue. No LFO may silently alter stored native parameter values.

FM6 replacement is complete and verified separately in `docs/audits/2026-12-17-fm6-lfo-replacement-audit.md`.

## 303 source findings

- There is one 303 part (`NBASS == 1`). Its DSP state is `bass303_t b303[NBASS]`, allocated in the DSP pool.
- `bass303_t` already owns the live oscillator pitch/slew state (`osc_freq`, `slew_y`), filter cutoff/resonance and envelope state.
- `run_control()` calculates the oscillator increment (`n_inc`), filter cutoff (`fc`) and amplitude target (`n_a`) at the existing `BASS303_CTRL == 4` sample control rate. It then interpolates those values across the control span.
- The existing native parameters remain the source of truth: Cutoff, Tune, Volume and their envelopes are not to be overwritten by LFO modulation.

### 303 adapter mapping

Use the shared LFO's three generic destinations with a 303-specific mapping:

- Pitch: apply a multiplicative offset to `n_inc`, after the existing slide/slew calculation. Do not change `osc_freq`, `slew_y` or the stored Tune pot.
- Timbre: apply an exponential offset to `fc` before the existing 200..20,000 Hz clamp. This is the filter-cutoff destination; do not change the stored Cutoff pot or EnvMod envelope.
- Amp: scale `n_a` before it is interpolated into the existing amp path. Do not alter the accent or decay envelopes.

Advance the LFO by the exact control span `m` in `run_control()`. When the voice is idle, advance phase by the idle render length as well, so phase remains time-based. Disabled/Depth=0 must leave the old arithmetic path bit-identical (branch around modulation rather than multiplying by 1 if needed).

## TR-909 source findings

- The 909 is one DSP part with 11 sound voices (BD, SD, LT, MT, HT, RS, CP, CH, OH, CR, RD) plus a non-sounding KIT control row.
- All voices live inside one `drum909_t d909` object in the DSP pool. The engine's native parameter model is already per voice: `drum909_set(d, voice, index, value)` routes into each voice's native tune, decay, level, tone/drive or sample-rate fields.
- BD/SD and toms have per-sample pitch-envelope frequencies in their render loops. Sampled hats/cymbals have 32.32 playback increments. RS and CP use their Tune control as filter centre frequency rather than oscillator pitch.
- Every voice has a native Drive/shape path and output gain. The shared `d9_emit()` boundary is the common per-sample output point.
- A global modulation broadcast to all 11 voices is not acceptable without explicit selection. The UI already has a selected 909 track (`ui.sel[PART_909]`).

### 909 adapter mapping and target rule

- One independent 909-part LFO state; the target is exactly the currently selected drum voice. The KIT row is not a target. Selecting another voice changes the target, not the saved base sound parameters.
- Pitch/Tune: apply a temporary frequency multiplier to BD/SD/tom oscillator frequency and sampled playback rate. For RS/CP, whose Tune is a filter centre, apply the same temporary multiplier to their filter centre and recalculate coefficients at the LFO control boundary.
- Timbre: apply a temporary modulation to that selected voice's Drive/shape input, recalculating shape coefficients at the control boundary; never write the modulated value into `pots` or the user's saved sound.
- Amp: apply a temporary gain at `d9_emit()` for the selected voice only.
- Advance phase by exact samples. Update modulation at a bounded control span (target 32 samples), not once per full 256-sample engine block. Do not allocate a per-sample buffer. Keep noise history, summing order, pan glides and choke behavior unchanged.
- If a particular voice path cannot support a destination without changing its native algorithm or adding expensive per-sample coefficient work, expose only the destinations that have a tested adapter for that voice.

## Persistence and command path

- Add independent 303 and 909 LFO settings to `sound_t`, retaining the existing FM6 fields and appending new fields only (no structure shifts to historical fields).
- Old projects must load with both new LFO depths at zero. Clamp Rate/Depth to 0..127, Waveform to 0..2 and Destination to the supported values. Save migration tests for every historical sound-object payload length.
- Reuse the existing audio command queue. Extend its LFO command payload with a part selector and, for 909, the selected voice target. Keep the ISR update bounded.
- Use the same four-control UI grammar (Rate, Depth, Wave, Dest) for each part. The existing short LFO press remains the MIX shortcut; long press opens the selected part's LFO page. No undocumented-only access path.

## Required verification

- 303: old golden renders remain sample-identical at Depth=0 and when disabled; Pitch/Timbre/Amp each produce a bounded, measurable modulation when enabled; slide, accent, envelope and drive tests remain green.
- 909: every supported voice/destination has an isolated test; only the selected voice changes; other voices, kit parameters, noise sequence, sample choke, pan and sends remain unchanged. Depth=0 is bit-identical for every voice.
- Both: project save/load and all old project migrations; audio command queue and emulator UI; target DSP-pool/RAM/CPU measurements; full 303/909 golden-reference suite.
- Physical FM-1 listening remains a separate acceptance gate.

## Status

Audit only. No 303 or TR-909 LFO code has been changed yet. The 303 adapter is the next implementation unit; the 909 adapter follows after its per-voice tests and control-span integration are designed.
