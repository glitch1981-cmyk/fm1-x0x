#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Guard the first FM6 integration seams across engine, profiler and build files."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
engine = (ROOT / "firmware/src/app/engine.c").read_text()
header = (ROOT / "firmware/src/app/engine.h").read_text()
project_header = (ROOT / "firmware/src/app/x0x.h").read_text()
project = (ROOT / "firmware/src/app/project.c").read_text()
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
    "MIX_PARTS (NPARTS + 1)",
    "uint8_t fm6_patch[155];",
):
    assert token in header, f"engine API/profiler declaration missing: {token}"

assert "case T_MIX: return MIX_PARTS;" in engine, "engine mixer must expose the FM6 strip"
assert "static float mix_level[MIX_PARTS]" in engine, "FM6 mixer glides must be allocated"
assert "PROJ_SND_REV 8u" in project_header, "project sound format must version the FM6 patch"
assert "sound_obj_fits" in project, "project sound object must fit the persistent object limit"
assert "project_fm6_factory" in project and "project_fm6_patch_set" in project
assert '"FM6"' in ui, "PERF page must label the FM6 render stage"
assert "PART_N[MIX_PARTS]" in ui and "bl < MIX_PARTS" in ui, "MIX page must expose the FM6 strip"
assert '"dsp/fm6.c"' in build, "target build must compile FM6 as an optimized DSP unit"
assert '"gen_fm6_tables.py"' in build and '"gen_fm6_patches.py"' in build
print("FM6 X0X engine wiring and target build registration: ok")
