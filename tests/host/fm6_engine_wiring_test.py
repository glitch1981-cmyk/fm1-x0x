#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Guard the first FM6 integration seams across engine, profiler and build files."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
engine = (ROOT / "firmware/src/app/engine.c").read_text()
header = (ROOT / "firmware/src/app/engine.h").read_text()
project_header = (ROOT / "firmware/src/app/x0x.h").read_text()
project = (ROOT / "firmware/src/app/project.c").read_text()
seq_header = (ROOT / "firmware/src/seq/sequencer.h").read_text()
seq_source = (ROOT / "firmware/src/seq/sequencer.c").read_text()
ui = (ROOT / "firmware/src/app/ui.c").read_text()
build = (ROOT / "tools/build.py").read_text()

for token in (
    '#include "../dsp/fm6.h"',
    "static fm6_t fm6 POOL;",
    "fm6_init(&fm6);",
    "fm6_render(&fm6, fm6_buf, n);",
    "PROF_ADD(PR_FM6, pfm);",
    "mix_targets(MIX_FM6, mix_level[MIX_FM6]);",
    "meter(MIX_FM6, fm6_buf, mix_level[MIX_FM6], n);",
    "fm6_note_on(&fm6, d1, d2);",
    "fm6_note_off(&fm6, d1);",
    "fm6_all_notes_off(&fm6);",
    "fm6_default_patch_copy(s->fm6_patch);",
    "fm6_patch_set(&fm6, s->fm6_patch);",
    "engine_fm6_edit_set(i, s->fm6_edit[i]);",
    "engine_fm6_lfo_set(s->fm6_lfo_rate, s->fm6_lfo_depth, s->fm6_lfo_wave, s->fm6_lfo_dest);",
    "type == C_FLFO",
    "fm6_mod_lfo_set(&fm6",
    "type == C_FEDIT && a < 7u",
    "fm6_edit_set(&fm6, a, (int32_t)v - 128);",
):
    assert token in engine, f"engine integration missing: {token}"

for token in (
    "engine_fm6_note_on",
    "engine_fm6_note_off",
    "engine_fm6_all_notes_off",
    "engine_fm6_midi_channel",
    "engine_fm6_factory",
    "engine_fm6_patch_set",
    "PR_FM6",
    "#define MIX_PARTS NPARTS",
    "uint8_t fm6_patch[155];",
    "int8_t fm6_edit[7];",
    "uint8_t fm6_own_patch[155];",
    "uint8_t fm6_slot;",
    "uint8_t fm6_lfo_rate;",
    "uint8_t fm6_lfo_depth;",
    "uint8_t fm6_lfo_wave;",
    "uint8_t fm6_lfo_dest;",
    "uint8_t b303_lfo_rate, b303_lfo_depth, b303_lfo_wave, b303_lfo_dest;",
    "uint8_t d909_lfo_rate, d909_lfo_depth, d909_lfo_wave, d909_lfo_dest;",
    "void engine_fm6_edit_set(int index, int value);",
    "void engine_lfo_set(int part, int voice, uint8_t rate, uint8_t depth,");
    "void engine_fm6_lfo_set(uint8_t rate, uint8_t depth, uint8_t waveform, uint8_t destination);",
):
    assert token in header, f"engine API/profiler declaration missing: {token}"

assert "case T_MIX: return MIX_PARTS;" in engine, "engine mixer must expose all retained parts"
assert "static float mix_level[MIX_PARTS]" in engine, "FM6 mixer glides must be allocated"
assert "PROJ_SND_REV 10u" in project_header, "clean project sound format must version the FM6 patch"
assert "PROJ_FORMAT 3u" in project_header and "#define PROJ_STREAM 4u" in project
assert "uint8_t midi_ch[3]" in project_header, "project settings must persist the three retained MIDI channels"
for token in ("TRK_FM6", "MUTE_FM6", "fm6_on", "fm6_off", "fm6_notes[FM6_CHORD_NOTES]"):
    assert token in seq_header, f"sequencer FM6 interface missing: {token}"
for token in ("fire_fm6", "fm6_release", "gate falls"):
    assert token in seq_source, f"sequencer FM6 behavior missing: {token}"
assert "sound_obj_fits" in project, "project sound object must fit the persistent object limit"
assert "project_fm6_factory" in project and "project_fm6_patch_set" in project
for token in ("dst->fm6_own_patch[i] = dst->fm6_patch[i]", "dst->fm6_slot = 8u", "proj.sound.fm6_slot == 8u", "index == 8", "index < 8"):
    assert token in project, f"SLOT/OWN project behavior missing: {token}"
assert '{"SLOT", 8, 8, FM6_SLOT_N}' in ui and '"F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "OWN"' in ui, "FM6 selector must expose F1..F8 and OWN only"
assert "case R_FM6_FACTORY: return proj.sound.fm6_slot;" in ui
assert "static int load_sound(sound_t *dst)" in project, "sound load must accept prior FM6 payloads"
assert "__builtin_offsetof(sound_t, fm6_edit)" in project, "sound migration boundary must precede appended EDIT state"
assert "__builtin_offsetof(sound_t, fm6_lfo_rate)" in project, "sound migration boundary must precede appended LFO state"
for token in ("dst->fm6_lfo_rate = 64u", "dst->fm6_lfo_depth = 0u", "dst->fm6_lfo_wave = 0u", "dst->fm6_lfo_dest = 0u", "dst->b303_lfo_rate = 64u", "dst->d909_lfo_rate = 64u", "fm6_lfo_dest > 2u", "stored_known[OBJ_SOUND] = 0"):
    assert token in project, f"legacy project LFO migration missing: {token}"
for token in ("R_LFO", "PART_LFO_P", 'add_page("LFO", PR(R_LFO, PART_FM6', "engine_lfo_set(PART_FM6, 0, proj.sound.fm6_lfo_rate"):
    assert token in ui, f"FM6 modulation LFO UI missing: {token}"
assert "if (is_fm6() || is_303() || is_drum())" in ui and "set_view(V_MIX);" in ui and "lfo_page = k;" in ui, \
    "FM-1 LFO key must open the selected part's single LFO page and retain a path to MIX"
assert '"MOD LFO"' not in ui and '"LFO SPEED"' not in ui, "legacy FM6 LFO UI must be removed"
assert '"PITCH", "TIMBRE", "AMP"' in ui and '"PITCH", "FILTER", "AMP"' in ui and '"TUNE", "DRIVE", "AMP"' in ui, "each part must expose its audited shared LFO destinations"
assert "case R_LFO:" in ui and "r.a == PART_303 ? &B303_LFO_DEST_P" in ui
for token in ('R_FM6_EDIT', '"EDIT"', '"EDIT 2"', 'engine_fm6_edit_set(r.c, raw)'):
    assert token in ui, f"FM6 EDIT UI integration missing: {token}"
assert '"FM6"' in ui, "PERF page must label the FM6 render stage"
assert "PART_N[MIX_PARTS]" in ui and "bl < MIX_PARTS" in ui, "MIX page must expose the FM6 strip"
for token in ("draw_fm6", "R_FM6_NOTE", "R_FM6_FACTORY", "fm6_step_key", "fm6_kbd"):
    assert token in ui, f"FM6 user interface missing: {token}"
assert '"dsp/fm6.c"' in build, "target build must compile FM6 as an optimized DSP unit"
assert '"gen_fm6_tables.py"' in build and '"gen_fm6_patches.py"' in build
# The packed LFO command must preserve all four UI values across the ISR boundary.
assert "cq_put(C_FLFO, rate, depth, c);" in engine and "((uint32_t)part << 4)" in engine and "((uint32_t)voice << 6)" in engine
assert "drum909_mod_lfo_set(&d909, voice" in engine and "bass303_mod_lfo_set(&b303[0]" in engine and "fm6_mod_lfo_set(&fm6" in engine
# UI edits must read/write the project mirror and publish the complete configuration.
assert "if (r.a == PART_FM6)" in ui and "proj.sound.fm6_lfo_rate" in ui
assert "engine_lfo_set(PART_FM6, 0, proj.sound.fm6_lfo_rate" in ui
assert "case R_LFO:" in ui and "proj.sound.fm6_lfo_dest = (uint8_t)v;" in ui

print("FM6 X0X engine wiring and target build registration: ok")
