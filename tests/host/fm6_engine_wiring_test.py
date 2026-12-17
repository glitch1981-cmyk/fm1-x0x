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
    "void engine_fm6_edit_set(int index, int value);",
):
    assert token in header, f"engine API/profiler declaration missing: {token}"

assert "case T_MIX: return MIX_PARTS;" in engine, "engine mixer must expose all retained parts"
assert "static float mix_level[MIX_PARTS]" in engine, "FM6 mixer glides must be allocated"
assert "PROJ_SND_REV 9u" in project_header, "clean project sound format must version the FM6 patch"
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
for token in ('R_FM6_EDIT', '"EDIT"', '"EDIT 2"', 'engine_fm6_edit_set(r.c, raw)'):
    assert token in ui, f"FM6 EDIT UI integration missing: {token}"
assert '"FM6"' in ui, "PERF page must label the FM6 render stage"
assert "PART_N[MIX_PARTS]" in ui and "bl < MIX_PARTS" in ui, "MIX page must expose the FM6 strip"
for token in ("draw_fm6", "R_FM6_NOTE", "R_FM6_FACTORY", "fm6_step_key", "fm6_kbd"):
    assert token in ui, f"FM6 user interface missing: {token}"
assert '"dsp/fm6.c"' in build, "target build must compile FM6 as an optimized DSP unit"
assert '"gen_fm6_tables.py"' in build and '"gen_fm6_patches.py"' in build
print("FM6 X0X engine wiring and target build registration: ok")
