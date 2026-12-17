# Shared LFO integration audit: FM6, 303 and TR-909

Date: 2026-12-17
Repository: `glitch1981-cmyk/fm1-x0x`
Branch: `work`

## Accepted design

One reusable `x0x_lfo_t` implementation is used by all three active instruments. Each instrument owns independent configuration and phase. The 909 has one LFO instance for its part, with the selected drum voice as the target; changing the selected voice retargets modulation without writing into stored drum parameters.

Common controls: Rate 0..127, Depth 0..127, Sine/Triangle/Square and an instrument-specific destination. Depth=0 is the default and must preserve the native signal path exactly. LFO settings are applied to DSP through the audio command queue.

## Implementation verified in source

### Shared primitive

- `firmware/src/dsp/lfo.h` defines the reusable state, rate-to-phase increment, three waveforms, bipolar Q15 output and exact sample-count phase advance.
- Each consumer embeds its own `x0x_lfo_t`; no shared global phase or mutable global modulation value is used.
- The primitive clamps Rate/Depth/Waveform/Destination to the supported ranges.

### FM6

- The legacy Felucca part-clock and native LFO runtime have been removed.
- The simplified LFO is FM6's only LFO and supports Pitch, Timbre and Amp.
- Amp uses existing operator AMS sensitivity; the original operator envelopes and pitch envelope remain separate.
- Legacy LFO bytes remain reserved/ignored to preserve the external 155-byte patch format.
- Detailed resource and host/emulator evidence is in `docs/audits/2026-12-17-fm6-lfo-replacement-audit.md`.

### 303

- `bass303_t` owns an independent LFO state.
- Pitch applies a temporary multiplier to the calculated oscillator increment after the existing slide/slew calculation.
- Filter applies a temporary exponential offset to cutoff before the existing 200..20,000 Hz clamp.
- Amp scales the computed amplitude target before interpolation.
- The LFO does not write Tune, Cutoff, envelope, slide or accent pot values.
- Phase advances by the exact control span; the idle render path also advances phase.
- The modulation branches are skipped at Depth=0/disabled, preserving the original arithmetic path.

### TR-909

- `drum909_t` owns one independent LFO state and a selected voice index.
- Pitch/Tune temporarily modulates oscillator pitch, sample playback rate, or the RS/CP filter centre where Tune is a filter parameter.
- Timbre temporarily modulates the selected voice's Drive/shape input.
- Amp applies temporary gain at the shared per-voice output boundary.
- Only the selected voice receives the LFO; KIT is excluded. Stored `pots`, sample/noise state, choke behavior, pan and send values are not used as modulation storage.
- Filter/shape coefficient updates are bounded to the 32-sample control boundary where required; no per-sample modulation buffer is allocated.
- The 909 LFO phase advances by the exact render length.

## UI, command queue and persistence

- The UI has one LFO page per active instrument, with Rate, Depth, Wave and instrument-specific Dest labels.
- A short LFO button press retains the MIX shortcut. Holding it for at least 500 ms opens the selected part's LFO page for FM6, 303 and 909.
- Changing the selected 909 drum voice calls the target-sync path; only the target voice changes.
- `engine_lfo_set()` packs part, voice, waveform and destination into the existing bounded command queue. The audio ISR applies the command to the appropriate DSP instance; UI code does not write DSP state directly.
- `sound_t` stores independent FM6, 303 and 909 Rate/Depth/Wave/Dest values. Old sound-object payloads missing these fields receive Rate=64, Depth=0, Sine, Pitch defaults. Values are clamped when loading.
- No separate persisted Enable bit exists in `sound_t`; Depth=0 is the safe disabled/default state. The queue treats Depth=0 as disabled.

## Host test coverage present in the repository

- `tests/host/lfo_test.c`: generic phase, waveforms, bounds, depth/disable, independent instances and chunk invariance.
- `tests/host/bass303_lfo_test.c`: all three destinations modulate, Depth=0 is sample-identical, and independent 303 instances do not affect each other.
- `tests/host/drum909_lfo_test.c`: all 11 drum voices and all three destinations, Depth=0 identity, selected-voice isolation and independent 909 instances.
- `tests/run_tests.sh` invokes both instrument LFO tests and the 303/909 golden DSP hash regression.
- Latest host/emulator workflow for commit `72c8fbf1fda922437367e6920c3e1a87b8a76078` completed successfully: run `50143506099`.
- The matching AC79 firmware-build workflow run `50143506392` was cancelled. Therefore this commit does not yet have a successful target-build result.

## Remaining gates

1. Re-run the AC79 firmware build after this audit correction and capture current RAM, DSP-pool and image-size measurements. The previous FM6-only baseline is not a measurement of the three-consumer integration.
2. Add/verify explicit persistence tests for all historical sound-object lengths and round-trip of the three LFO setting groups; source migration logic exists, but this audit does not claim a dedicated LFO migration test.
3. Verify command-queue behavior under parameter floods and simultaneous part changes; the command is bounded and uses the existing queue, but no dedicated LFO queue stress test is identified here.
4. Compare FM6 against the pinned Felucca reference with the legacy LFO neutralized.
5. Perform listening and control checks on a physical FM-1. No physical-device test has been performed.

## Conclusion

The common LFO is already connected in source to FM6, 303 and TR-909. Host-level instrument tests and the host/emulator workflow pass. The old status claiming that 303/909 are not connected is obsolete. This is not yet a flash-approved firmware candidate: the current three-consumer AC79 build/resource report, explicit persistence/queue stress evidence, FM6 upstream reference comparison and physical FM-1 testing remain open.
