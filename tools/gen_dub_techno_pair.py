#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Generate two dry, original one-bar Dub Techno loops for the stock FM-1 Break player."""
import math, random, struct, wave
from pathlib import Path

SR, TOTAL = 22050, 44100
OUT = Path(__file__).resolve().parents[1] / "assets" / "dub_techno" / "builtin_bank"

def hz(note):
    return 440.0 * 2.0 ** ((note - 69) / 12.0)

def build(kind):
    slices, raw_rms, raw_peaks = [], [], []
    for k in range(8):
        start, end = TOTAL*k//8, TOTAL*(k+1)//8
        count = end-start
        rng = random.Random((0xD0B if kind == "GR" else 0xF111) + k)
        vals = []
        for i in range(count):
            t = i/SR
            noise = rng.random()*2.0-1.0
            def env(decay, attack=0.004):
                return min(1.0, t/max(attack, 1e-5))*math.exp(-t/decay)
            y = 0.0
            if kind == "GR":
                if k in (0, 4, 6):
                    notes = {0:(50,57,60,64), 4:(53,57,60,64), 6:(50,53,57,60,64)}[k]
                    for n in notes:
                        f=hz(n)
                        y += (0.16 if k != 6 else 0.12)*(0.68*math.sin(2*math.pi*f*t)+0.32*math.sin(2*math.pi*f*2.01*t))*math.exp(-t*5.0)
                    y *= env(0.20, 0.008)
                elif k == 1:
                    y=(0.52*math.sin(2*math.pi*hz(38)*t)+0.22*math.sin(2*math.pi*hz(45)*t)+0.12*math.sin(2*math.pi*hz(50)*t))*env(0.22,0.012)
                elif k == 5:
                    y=(0.34*math.sin(2*math.pi*hz(41)*t)+0.27*math.sin(2*math.pi*hz(48)*t)+0.18*math.sin(2*math.pi*hz(53)*t))*env(0.17,0.006)
                elif k == 2:
                    for n in (62,65,69):
                        f=hz(n); y += 0.18*math.sin(2*math.pi*f*t)*math.exp(-t/0.09)+0.09*math.sin(2*math.pi*f*2.73*t)*math.exp(-t/0.045)
                elif k == 3:
                    y=(0.22*math.sin(2*math.pi*hz(69)*t+1.7*math.sin(2*math.pi*hz(50)*t))+0.15*math.sin(2*math.pi*hz(62)*t))*env(0.16,0.002)
                else:
                    y=(0.35*math.sin(2*math.pi*hz(38)*t)+0.24*math.sin(2*math.pi*hz(45)*t)+0.16*math.sin(2*math.pi*hz(53)*t))*env(0.23,0.01)
            else:
                if k in (0,3,6):
                    notes = {0:(50,53,57,60), 3:(53,57,62,65), 6:(50,57,60,64)}[k]
                    for j,n in enumerate(notes):
                        f=hz(n); y += 0.15*(math.sin(2*math.pi*f*t)+0.23*math.sin(2*math.pi*f*2.02*t+j*0.2))*math.exp(-t/(0.105 if k==3 else 0.16))
                    y *= env(0.17,0.002)
                elif k in (1,5):
                    f=hz(74 if k==1 else 77)
                    y=(0.35*math.sin(2*math.pi*f*t)+0.22*math.sin(2*math.pi*f*2.67*t))*env(0.07,0.0008)+0.11*noise*math.exp(-t/0.018)
                elif k == 2:
                    y=(0.48*math.sin(2*math.pi*hz(38)*t)+0.2*math.sin(2*math.pi*hz(45)*t))*env(0.12,0.002)+0.14*noise*math.exp(-t/0.012)
                elif k == 4:
                    for n in (62,65,69):
                        f=hz(n); y += 0.12*math.sin(2*math.pi*f*t)*math.exp(-t/0.08)+0.12*math.sin(2*math.pi*f*3.11*t)*math.exp(-t/0.04)
                else:
                    y=(0.24*math.sin(2*math.pi*hz(50)*t)+0.2*math.sin(2*math.pi*hz(57)*t)+0.15*noise*math.exp(-t/0.04))*env(0.18,0.001)
            fade_n=round(SR*0.004)
            if i >= count-fade_n:
                y *= max(0.0,(count-1-i)/fade_n)
            vals.append(y)
        rms=math.sqrt(sum(v*v for v in vals)/count)
        slices.append(vals); raw_rms.append(rms); raw_peaks.append(max(abs(v) for v in vals))
    # Keep every slice at the same RMS while respecting the per-slice peak ceiling.
    # A single loud transient can otherwise cap one slice's gain and leave it quieter.
    target=min(sorted(raw_rms)[4], min(rms*0.78/max(peak,1e-12) for rms,peak in zip(raw_rms,raw_peaks)))
    pcm=[]; final_rms=[]
    for vals,rms,peak in zip(slices,raw_rms,raw_peaks):
        gain=min(target/max(rms,1e-12),0.78/max(peak,1e-12))
        matched=[v*gain for v in vals]
        final_rms.append(math.sqrt(sum(v*v for v in matched)/len(matched)))
        pcm.extend(max(-32768,min(32767,int(v*32767+(0.5 if v>=0 else -0.5)))) for v in matched)
    if len(pcm)!=TOTAL or max(abs(v) for v in pcm)>=32767:
        raise SystemExit(f"{kind}: invalid frame count or clipping")
    path=OUT/f"DUB{kind}.wav"
    with wave.open(str(path),"wb") as wf:
        wf.setnchannels(1); wf.setsampwidth(2); wf.setframerate(SR)
        wf.writeframes(struct.pack("<"+"h"*len(pcm),*pcm))
    spread=20*math.log10(max(final_rms)/min(final_rms))
    print(f"DUB{kind}: {len(pcm)} frames, peak {max(abs(v) for v in pcm)/32768:.4f}, slice RMS spread {spread:.4f} dB")
    if spread > 0.05:
        raise SystemExit(f"{kind}: slice loudness mismatch")

if __name__=="__main__":
    OUT.mkdir(parents=True,exist_ok=True)
    build("GR"); build("FL")
