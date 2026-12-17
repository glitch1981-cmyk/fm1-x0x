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
// Felucca-style cursor: PRESETS moves the edit cursor, independently of the playhead.
tapButton(10);                                    // stop the audio fixture before UI-only checks
tapButton(9);                                     // SEQ
ex.web_enc(2, -64); render(40);                   // reset the edit cursor to step 1
ex.web_enc(2, 5); render(40);                     // EN_PRESET
if (ex.web_test_cursor() !== 5 || ex.web_test_spage() !== 0)
  throw new Error("SEQ cursor did not move to step 6");
tapButton(13); tapButton(13); tapButton(13);      // all four 16-step banks remain editable at LEN 16
if (ex.web_test_spage() !== 3 || ex.web_test_cursor() !== 53)
  throw new Error("SEQ did not reach the fourth 16-step bank");
ex.web_enc(2, 20); render(40);                    // the absolute cursor is bounded by 64 stored steps
if (ex.web_test_cursor() !== 63 || ex.web_test_spage() !== 3)
  throw new Error("SEQ cursor did not clamp to step 64");
tapButton(13);                                    // OCT+ cannot leave the fourth bank
if (ex.web_test_spage() !== 3 || ex.web_test_cursor() !== 63)
  throw new Error("SEQ page navigation escaped the 64-step pattern");
tapButton(12); tapButton(12); tapButton(12);      // return to the first bank
if (ex.web_test_spage() !== 0 || ex.web_test_cursor() !== 15)
  throw new Error("SEQ did not return to the first bank");
tapButton(10); render(600);                       // PLAY advances the playhead without moving the edit cursor
if (ex.web_test_cursor() !== 15 || ex.web_test_playhead() === 0)
  throw new Error("SEQ playhead moved the edit cursor or did not advance");
tapButton(10);                                    // stop after the cursor/playhead check
ex.web_enc(1, 1); render(40);                       // select the 303 part
ex.web_enc(2, -64); render(40);
ex.web_enc(2, 5); render(40);                       // select step 6 without holding its key
tapButton(9); tapButton(9);                         // SEQUENCE -> KEYS -> STEP
const before303 = ex.web_test_bass_step();
ex.web_enc(3, 1); render(40);                       // K1: note
let step303 = ex.web_test_bass_step();
if ((step303 & 0xff) === (before303 & 0xff))
  throw new Error("303 STEP page did not edit the cursor note");
ex.web_enc(4, 1); render(40);                       // K2: gate
step303 = ex.web_test_bass_step();
if (((step303 >> 8) & 3) === 0)
  throw new Error("303 STEP page did not create a note gate");
ex.web_enc(5, 1); render(40);                       // K3: accent
step303 = ex.web_test_bass_step();
if (!((step303 >> 8) & 4))
  throw new Error("303 STEP page did not set accent");
ex.web_enc(6, 1); render(40);                       // K4: slide
step303 = ex.web_test_bass_step();
if (!((step303 >> 8) & 8))
  throw new Error("303 STEP page did not set slide");
ex.web_enc(1, 1); render(40);                       // select FM6
ex.web_enc(2, -64); render(40);
ex.web_enc(2, 5); render(40);
ex.web_keys(1 << 9); render(40);                // white key 6: chord note at cursor step 6
const chordKeyLit = ex.web_lit_keys() !== 0;
ex.web_keys(0); render(40);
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
const fb = new Uint16Array(mem.buffer, ex.web_fb(), 240 * 240);
const drawn = fb.some((p) => p !== 0), lit = ex.web_lit_keys() !== 0;
console.log(`emu: ${n} samples, peak ${peak.toFixed(3)}, max diff from the host ${diff.toExponential(2)}, screen ${drawn}, lights ${lit || chordKeyLit}`);
process.exit(n > 160000 && peak > 0.05 && diff < 1e-4 && drawn && (lit || chordKeyLit) ? 0 : 1);
