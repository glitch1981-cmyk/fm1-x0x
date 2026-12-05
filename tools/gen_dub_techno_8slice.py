#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Generate the original 8-slice Dub Techno chord loop (D-minor family, 120 BPM).
Output: assets/dub_techno/dub_techno_Dm_120bpm_8slice.wav
Mono PCM16, 22050 Hz, exactly one 4/4 bar; each eighth-note is one slicer slice.
No third-party sample content is used.
"""
import math, random, struct, wave
from pathlib import Path

SR, BPM = 22050, 120
N = round(SR * 60 / BPM / 2)
CHORDS = [
    (50,53,57,60,64), (57,60,64,65,69),
    (46,50,53,57,60), (53,57,60,62,65),
    (41,45,48,52,55), (48,52,55,57,60),
    (48,52,55,62,67), (55,59,62,64,67),
]
def hz(note): return 440.0 * 2.0 ** ((note-69)/12.0)
def render(notes, idx, rng):
    phases=[rng.random()*math.tau for _ in notes]
    detunes=[1+(j-2)*.0009 for j in range(len(notes))]
    alpha=1-math.exp(-math.tau*2400/SR)
    na=1-math.exp(-math.tau*4800/SR)
    lp=noise_lp=0.0
    out=[]
    for i in range(N):
        t=i/SR
        mix=0.0
        for j,note in enumerate(notes):
            f=hz(note)*detunes[j]
            phase=math.tau*f*t+phases[j]
            saw=2*((f*t+phases[j]/math.tau)%1)-1
            tri=2/math.pi*math.asin(math.sin(phase))
            mix += .68*saw+.32*tri
        mix/=len(notes)
        lp += alpha*(mix-lp)
        env=min(1,t/(.004+(idx%3)*.001))*math.exp(-t/(.15+(idx%2)*.018))
        noise_lp += na*((rng.random()*2-1)-noise_lp)
        v=math.tanh(lp*2.1)*env + noise_lp*math.exp(-t/.014)*(.006+(idx%3)*.002)
        echo=int(.085*SR)
        if i>=echo: v += out[i-echo]*.105
        out.append(v)
    rms=math.sqrt(sum(v*v for v in out)/len(out))
    peak=max(abs(v) for v in out)
    gain=min(.66/max(peak,1e-9),.092/max(rms,1e-9))
    fade_n=round(SR*.003)
    return [v*gain*min(1,max(0,(N-1-i)/fade_n)) for i,v in enumerate(out)]

def main():
    rng=random.Random(0x303B)
    samples=[]
    for idx,chord in enumerate(CHORDS): samples.extend(render(chord,idx,rng))
    out=Path(__file__).resolve().parents[1]/"assets/dub_techno/dub_techno_Dm_120bpm_8slice.wav"
    out.parent.mkdir(parents=True,exist_ok=True)
    pcm=[max(-32768,min(32767,round(v*32767))) for v in samples]
    with wave.open(str(out),"wb") as wf:
        wf.setnchannels(1); wf.setsampwidth(2); wf.setframerate(SR); wf.writeframes(struct.pack("<"+"h"*len(pcm),*pcm))
    print(f"{out}: {len(pcm)} samples, {len(pcm)/SR:.3f}s, 8 slices")
if __name__=="__main__": main()
