// SPDX-License-Identifier: GPL-3.0-only
// The browser build (build/emu/x0x.wasm) against the host simulator: boot, half a second, a kick
// on steps 1 and 9, PLAY, three seconds of it; the audio must match the simulator's WAV to its
// 16-bit rounding, and the screen and the lights must be drawn.
//   node tests/host/emu_test.mjs build/emu/x0x.wasm HOST.wav
import fs from "fs";
const [wasmPath, wavPath] = process.argv.slice(2);
let mem;
const clock = { clock_time_get: (id, p, out) => { new DataView(mem.buffer).setBigUint64(out, 0n, true); return 0; } };
const { instance } = await WebAssembly.instantiate(fs.readFileSync(wasmPath), { wasi_snapshot_preview1: clock });
const ex = instance.exports;
mem = ex.memory;
ex._initialize();
ex.web_boot();
const out = [];
const render = (ms) => {
  const n = Math.round(ms * 44.1);
  for (let d = 0; d < n; d += 128) {
    const k = Math.min(128, n - d);
    ex.web_render(k);
    out.push(...new Float32Array(mem.buffer, ex.web_out_l(), k));
  }
};
// as the host script's tapkey (60 ms held, 30 released) and tap (40, 40): kick, steps 1 and 9, PLAY
const tapkey = (k) => { ex.web_keys(1 << k); render(60); ex.web_keys(0); render(30); };
const tapButton = (b) => { ex.web_buttons(1 << b); render(40); ex.web_buttons(0); render(40); };
render(500);
tapkey(1);
tapkey(0);
tapkey(14);
ex.web_buttons(1 << 10);
render(40);
ex.web_buttons(0);
render(3000);
const wav = fs.readFileSync(wavPath);
const host = new Int16Array(wav.buffer, wav.byteOffset + 44, (wav.length - 44) >> 1).filter((_, i) => i % 2 === 0);
const n = Math.min(host.length, out.length);
let diff = 0, peak = 0;
for (let i = 0; i < n; i++) { diff = Math.max(diff, Math.abs(host[i] / 32767 - out[i])); peak = Math.max(peak, Math.abs(out[i])); }
// 303 and TR-909 keep their original PRESETS behavior: it selects patterns, not steps.
tapButton(10);                                    // stop the audio fixture before UI-only checks
tapButton(9);                                     // SEQ
const drumCursor = ex.web_test_cursor();
ex.web_enc(2, 5); render(40);                     // PRESETS: cue a pattern on the 909
if (ex.web_test_cursor() !== drumCursor)
  throw new Error("TR-909 PRESETS unexpectedly moved the FM6 edit cursor");
tapButton(13); tapButton(13); tapButton(13);     // 909 bank navigation remains independent of FM6 cursor
if (ex.web_test_spage() !== 3 || ex.web_test_cursor() !== drumCursor)
  throw new Error("TR-909 bank navigation changed the FM6 edit cursor");
tapButton(12); tapButton(12); tapButton(12);
if (ex.web_test_spage() !== 0 || ex.web_test_cursor() !== drumCursor)
  throw new Error("TR-909 bank return changed the FM6 edit cursor");

// The persistent cursor belongs to FM6 only and remains independent of its playhead.
ex.web_enc(1, 1); render(40);                     // 909 -> 303
ex.web_enc(1, 1); render(40);                     // 303 -> FM6
ex.web_enc(2, -64); render(40);                   // reset FM6 cursor to step 1
ex.web_enc(2, 5); render(40);                     // PRESETS moves the FM6 edit cursor
if (ex.web_test_cursor() !== 5 || ex.web_test_spage() !== 0)
  throw new Error("FM6 cursor did not move to step 6");
tapButton(13); tapButton(13); tapButton(13);     // all four 16-step banks remain editable at LEN 16
if (ex.web_test_spage() !== 3 || ex.web_test_cursor() !== 53)
  throw new Error("FM6 did not reach the fourth 16-step bank");
ex.web_enc(2, 20); render(40);                    // the absolute cursor is bounded by 64 stored steps
if (ex.web_test_cursor() !== 63 || ex.web_test_spage() !== 3)
  throw new Error("FM6 cursor did not clamp to step 64");
tapButton(13);                                    // OCT+ cannot leave the fourth bank
if (ex.web_test_spage() !== 3 || ex.web_test_cursor() !== 63)
  throw new Error("FM6 bank navigation escaped the 64-step pattern");
tapButton(12); tapButton(12); tapButton(12);     // return to the first bank
if (ex.web_test_spage() !== 0 || ex.web_test_cursor() !== 15)
  throw new Error("FM6 did not return to the first bank");
tapButton(10); render(600);                       // PLAY advances the playhead without moving the edit cursor
if (ex.web_test_cursor() !== 15 || ex.web_test_playhead() === 0)
  throw new Error("FM6 playhead moved the edit cursor or did not advance");
tapButton(10);                                    // stop after the cursor/playhead check

// Selecting 303 must not turn PRESETS into a step cursor.
ex.web_enc(1, -1); render(40);                    // select the 303
const bassCursor = ex.web_test_cursor();
ex.web_enc(2, 4); render(40);                     // PRESETS retains pattern-cue behavior
if (ex.web_test_cursor() !== bassCursor)
  throw new Error("303 PRESETS unexpectedly moved the FM6 edit cursor");
ex.web_enc(1, 1); render(40);                     // return to FM6
ex.web_enc(2, -64); render(40);
ex.web_enc(2, 5); render(40);
ex.web_keys(1 << 9); render(40);                  // white key 6: chord note at cursor step 6
const chordKeyLit = ex.web_lit_keys() !== 0;
ex.web_keys(0); render(40);

// The 303-style FM6 hold gesture copies the six-note chord into the next step as TIE.
ex.web_keys(1 << 0); render(60);                    // hold step 1 (white key 1)
ex.web_keys((1 << 0) | (1 << 2)); render(40);      // press step 2 while step 1 remains held
ex.web_keys(1 << 0); render(40);                  // release step 2, keep step 1 held
ex.web_keys(0); render(40);                       // release step 1
const tieSource = ex.web_test_fm6_note(0, 0);
const tieTarget = ex.web_test_fm6_note(1, 0);
if ((ex.web_test_fm6_meta(1) & 0x80) === 0 || tieSource === 0xff || tieTarget !== tieSource)
  throw new Error("FM6 hold-to-next-step gesture did not copy the chord as TIE");
tapkey(2);                                         // tap tied step 2 to clear the TIE tail
if ((ex.web_test_fm6_meta(1) & 0x80) !== 0 || ex.web_test_fm6_note(1, 0) !== 0xff)
  throw new Error("FM6 tapping a TIE did not clear only the tied tail");

tapButton(9);                                      // SEQUENCE -> CHORD
const beforeFm6 = ex.web_test_fm6_step();
ex.web_enc(3, 1); render(40);                      // K1: note
let stepFm6 = ex.web_test_fm6_step();
if ((stepFm6 & 0xff) === 0xff || (stepFm6 & 0xff) === (beforeFm6 & 0xff))
  throw new Error("FM6 CHORD page did not edit the cursor note");
ex.web_enc(4, 1); render(40);                      // K2: velocity
stepFm6 = ex.web_test_fm6_step();
if (((stepFm6 >> 8) & 0xff) === ((beforeFm6 >> 8) & 0xff))
  throw new Error("FM6 CHORD page did not edit velocity");
ex.web_enc(5, 1); render(40);                      // K3: gate
stepFm6 = ex.web_test_fm6_step();
if (((stepFm6 >> 16) & 0xff) === ((beforeFm6 >> 16) & 0xff))
  throw new Error("FM6 CHORD page did not edit gate");
// A short LFO press retains the established MIX shortcut (used by existing jams).
tapButton(3); render(40);
if (ex.web_test_fm6_mod_lfo_page())
  throw new Error("FM6 short LFO press unexpectedly left MIX for MOD LFO");
// A long LFO press opens the dedicated modulation page.
ex.web_buttons(1 << 3); render(600); ex.web_buttons(0); render(40);
if (!ex.web_test_fm6_mod_lfo_page())
  throw new Error("FM6 long LFO press did not open the MOD LFO page");
// A short press from MOD LFO returns to MIX without changing other instruments.
tapButton(3); render(40);
if (ex.web_test_fm6_mod_lfo_page())
  throw new Error("FM6 short LFO press did not return to MIX");

// FM6 REC writes a polyphonic chord into the selected step while stopped.
tapButton(4);                                      // return from MIX to FM6 PART
ex.web_enc(2, 2); render(40);                      // choose a fresh step
const recordStep = ex.web_test_fm6_selected_step();
for (let slot = 0; slot < 6; slot++) {
  if (ex.web_test_fm6_note(recordStep, slot) !== 0xff)
    throw new Error("FM6 recording fixture step is not empty");
}
tapButton(11);                                    // REC on
if (!ex.web_test_fm6_recording())
  throw new Error("FM6 REC did not turn on");
ex.web_keys((1 << 0) | (1 << 4)); render(60);      // two simultaneous keyboard notes
ex.web_keys(0); render(30);
if (ex.web_test_fm6_note(recordStep, 0) !== 41 || ex.web_test_fm6_note(recordStep, 1) !== 45)
  throw new Error("FM6 REC did not write a two-note chord into one step");
// Replaying an existing pitch must reuse its slot, not create a duplicate.
ex.web_keys(1 << 0); render(40); ex.web_keys(0); render(30);
ex.web_keys(1 << 7); render(40); ex.web_keys(0); render(30);
if (ex.web_test_fm6_note(recordStep, 0) !== 41 || ex.web_test_fm6_note(recordStep, 1) !== 45 ||
    ex.web_test_fm6_note(recordStep, 2) !== 48)
  throw new Error("FM6 duplicate-note handling damaged chord slots");
// Fill the remaining three slots without disturbing earlier notes.
for (const k of [8, 9, 10]) { ex.web_keys(1 << k); render(40); ex.web_keys(0); render(30); }
if ([0, 1, 2, 3, 4, 5].some((slot) => ex.web_test_fm6_note(recordStep, slot) === 0xff))
  throw new Error("FM6 REC did not fill all six chord slots");
const recordMeta = ex.web_test_fm6_meta(recordStep);
if ((recordMeta & 0xff) !== 100 || ((recordMeta >> 8) & 0xff) !== 192)
  throw new Error("FM6 REC changed default velocity or gate unexpectedly");
tapButton(11);                                    // REC off
if (ex.web_test_fm6_recording())
  throw new Error("FM6 REC did not turn off");

// Live FM6 REC must write to the running part playhead, not the independent edit cursor.
const editCursor = ex.web_test_cursor();
tapButton(10);                                    // PLAY
tapButton(11);                                    // REC while transport is running
let liveStep = -1, liveKey = -1;
for (let tries = 0; tries < 200 && liveKey < 0; tries++) {
  const s = ex.web_test_fm6_playhead();
  for (let k = 0; k < 16; k++) {
    const pitch = 41 + k;
    let found = false, empty = false;
    for (let slot = 0; slot < 6; slot++) {
      const v = ex.web_test_fm6_note(s, slot);
      found ||= v === pitch;
      empty ||= v === 0xff;
    }
    if (empty && !found) { liveStep = s; liveKey = k; break; }
  }
  if (liveKey < 0) render(10);
}
if (liveKey < 0)
  throw new Error("FM6 live REC fixture found no free chord slot on the running playhead");
if (liveStep === editCursor)
  throw new Error("FM6 live REC fixture did not separate playhead from edit cursor");
ex.web_keys(1 << liveKey); render(20);
ex.web_keys(0); render(10);
if (ex.web_test_fm6_playhead() !== liveStep)
  throw new Error("FM6 live REC test crossed a step boundary while recording");
let liveRecorded = false;
for (let slot = 0; slot < 6; slot++)
  liveRecorded ||= ex.web_test_fm6_note(liveStep, slot) === 41 + liveKey;
if (!liveRecorded)
  throw new Error("FM6 live REC wrote to the edit cursor instead of the running playhead");
if (ex.web_test_cursor() !== editCursor)
  throw new Error("FM6 live REC moved the independent edit cursor");
tapButton(11);                                    // REC off, transport continues
tapButton(10);                                    // STOP

const fb = new Uint16Array(mem.buffer, ex.web_fb(), 240 * 240);
const drawn = fb.some((p) => p !== 0), lit = ex.web_lit_keys() !== 0;
console.log(`emu: ${n} samples, peak ${peak.toFixed(3)}, max diff from the host ${diff.toExponential(2)}, screen ${drawn}, lights ${lit || chordKeyLit}`);
process.exit(n > 160000 && peak > 0.05 && diff < 1e-4 && drawn && (lit || chordKeyLit) ? 0 : 1);
