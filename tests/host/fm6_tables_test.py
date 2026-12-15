#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Shape and fixed-rate checks for the standalone FM6 lookup-table generator."""
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
GEN = ROOT / "tools" / "gen_fm6_tables.py"

with tempfile.TemporaryDirectory() as tmp:
    out = Path(tmp) / "fm6_tables.h"
    subprocess.run([sys.executable, str(GEN), str(out)], check=True)
    source = out.read_text()

expected = {
    "SINE": 1025,
    "FM6_EXP2": 1025,
    "FM6_LFO_DELTA": 100,
    "FM6_DETUNE": 128,
    "FM6_FINE": 100,
}
for name, count in expected.items():
    match = re.search(rf"{name}\[{count}\]\s*=\s*\{{(.*?)\}};", source, re.S)
    assert match, f"{name}: missing array or wrong declared size"
    values = [v.strip() for v in match.group(1).replace("\n", " ").split(",") if v.strip()]
    assert len(values) == count, f"{name}: expected {count} entries, got {len(values)}"

for name in ("FM6_LFO_UNIT", "FM6_PENV_UNIT", "FM6_FREQ_R", "FM6_AMS_C0", "FM6_AMS_K"):
    assert re.search(rf"#define {name}\s+\d+", source), f"{name}: missing scalar"

assert "#define FM6_FS 44100" in source
assert "#define FM6_CTL 32" in source
print("FM6 standalone table generator: ok")
