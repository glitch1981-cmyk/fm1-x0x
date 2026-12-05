#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Check that the Dub Techno loop fits the stock FM-1 Break upload path.

This mirrors upload_breaks.py -> sampleio.user_slot without opening a MIDI port
or writing anything to the device.
"""
import math
import struct
import sys
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import sampleio as sio  # noqa: E402

WAV = Path(__file__).resolve().parents[1] / "assets/dub_techno/DUBDMIN.wav"
RATE = 22050
FRAMES = 44100
ROOT = 36  # upload_breaks.py ROOT_BASE; loop pitch is handled by Break


def decode_ima(data, count):
    """Decode low-nibble-first IMA ADPCM, predictor/index initially zero."""
    pred, idx = 0, 0
    out = []
    for byte in data:
        for code in (byte & 15, byte >> 4):
            step = sio.IMA_STEP[idx]
            diff = step >> 3
            if code & 4:
                diff += step
            if code & 2:
                diff += step >> 1
            if code & 1:
                diff += step >> 2
            pred += -diff if code & 8 else diff
            pred = max(-32768, min(32767, pred))
            idx = max(0, min(88, idx + sio.IMA_IDX[code & 7]))
            out.append(pred)
            if len(out) == count:
                return out
    raise AssertionError("ADPCM stream ended before the declared sample count")


def main():
    sr, audio = sio.read_any_wav(WAV)
    assert sr == RATE, f"expected {RATE} Hz, got {sr}"
    assert len(audio) == FRAMES, f"expected {FRAMES} samples, got {len(audio)}"

    # Same path as upload_breaks.py: resample, peak-normalize to int16,
    # then construct a one-zone user slot using the stock IMA encoder.
    audio = sio.resample(audio, sr, sio.SLOT_RATE)
    samples = sio.to_int16(audio)
    header, data = sio.user_slot("BR1", [(samples, ROOT, None, None)])

    assert len(data) == (FRAMES + 1) // 2
    assert len(data) <= sio.SLOT_MAX_DATA, (
        f"{len(data)} B exceeds {sio.SLOT_MAX_DATA} B slot capacity"
    )
    assert len(header) == sio.SLOT_HDR_LEN
    assert struct.unpack_from("<I", header, 0)[0] == 0x504D5346
    assert header[6] == 1, "expected exactly one sample zone"
    declared, crc = struct.unpack_from("<II", header, 16)
    assert declared == len(data)
    assert crc == zlib.crc32(data)
    zone_n = struct.unpack_from("<I", header, 36)[0]
    rate = struct.unpack_from("<I", header, 48)[0]
    assert zone_n == FRAMES
    assert rate == round(sio.SLOT_RATE / 44100 * 65536)

    decoded = decode_ima(data, len(samples))
    err = sum((a - b) ** 2 for a, b in zip(samples, decoded))
    sig = sum(a * a for a in samples)
    snr = 10 * math.log10(sig / max(1, err))
    usage = 100.0 * len(data) / sio.SLOT_MAX_DATA

    print("PASS: WAV accepted by stock sampleio -> user_slot path")
    print(f"source: {len(samples)} samples at {sio.SLOT_RATE} Hz")
    print(f"IMA ADPCM: {len(data)} B / {sio.SLOT_MAX_DATA} B slot capacity ({usage:.2f}%)")
    print(f"header: {len(header)} B, one zone, CRC-32 valid")
    print(f"IMA encode/decode SNR: {snr:.2f} dB")
    print("dry check only: no USB-MIDI connection and no device flash writes")


if __name__ == "__main__":
    main()
