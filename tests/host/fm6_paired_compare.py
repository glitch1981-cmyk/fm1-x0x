#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Compare upstream Felucca and X0X FM6 raw mono traces after one fitted gain."""
import array
import math
import pathlib
import sys

if len(sys.argv) != 3:
    raise SystemExit("usage: fm6_paired_compare.py UPSTREAM.i32 X0X.f32")

def read_array(path, typecode):
    data = array.array(typecode)
    with open(path, "rb") as stream:
        data.frombytes(stream.read())
    if sys.byteorder != "little":
        data.byteswap()
    return [float(x) for x in data]

ref = read_array(sys.argv[1], "i")
dut = read_array(sys.argv[2], "f")
if len(ref) != len(dut) or not ref:
    raise SystemExit(f"trace length mismatch: upstream={len(ref)} X0X={len(dut)}")

dot_xx = math.fsum(x*x for x in dut)
if dot_xx == 0.0:
    raise SystemExit("X0X trace is silent")
gain = math.fsum(a*b for a, b in zip(ref, dut)) / dot_xx
err = [a - gain*b for a, b in zip(ref, dut)]
ref_rms = math.sqrt(math.fsum(x*x for x in ref) / len(ref))
err_rms = math.sqrt(math.fsum(x*x for x in err) / len(err))
corr_den = math.sqrt(math.fsum(x*x for x in ref) * dot_xx)
corr = math.fsum(a*b for a, b in zip(ref, dut)) / corr_den if corr_den else 0.0
peak_ref = max(abs(x) for x in ref)
peak_dut = max(abs(x) for x in dut)
first = next((i for i, (a, e) in enumerate(zip(ref, err))
              if abs(e) > max(1.0, peak_ref * 1e-5)), None)

def segment(a, b):
    rr = ref[a:b]
    ee = err[a:b]
    if not rr:
        return 0.0
    scale = math.sqrt(math.fsum(x*x for x in rr) / len(rr))
    rms = math.sqrt(math.fsum(x*x for x in ee) / len(ee))
    return rms / scale if scale else 0.0

n = len(ref)
print(f"samples={n} fitted_x0x_to_upstream_gain={gain:.9g}")
print(f"correlation={corr:.9f} nrmse={err_rms/ref_rms if ref_rms else 0.0:.9g}")
print(f"upstream_peak={peak_ref:.0f} x0x_peak={peak_dut:.9g} upstream_dc={math.fsum(ref)/n:.6g}")
print(f"first_divergence_sample={first}")
print(f"attack_nrmse={segment(0, 2048):.9g}")
print(f"held_nrmse={segment(2048, 22048):.9g}")
print(f"release_nrmse={segment(22048, n):.9g}")
