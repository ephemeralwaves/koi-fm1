#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""A made-up room as the sound card would send it (stereo, 16-bit, 44.1 kHz): mkwav.py OUT.wav KIND
room: 6 s of quiet, then steps and claps, a hummed A3, then quiet; howl: a rigid 700 Hz sine;
moon: 4 s of quiet, then the hum 3 s each soft, sung and too loud, then quiet; silence."""
import math, random, struct, sys, wave
SR = 44100
random.seed(7)
kind = sys.argv[2]
secs = {"room": 30, "howl": 12, "silence": 10, "moon": 22}[kind]
x = [0.0] * (SR * secs)
if kind != "silence":
    x = [random.gauss(0, 0.0006) for _ in x]            # a quiet room: about -64 dB
def burst(t, amp, ms):
    s = int(t * SR)
    for i in range(int(ms * SR / 250)):
        x[s + i] += amp * random.uniform(-1, 1) * math.exp(-i / (ms * SR / 1000))
if kind == "room":
    for t in (6, 7, 8.1, 9, 9.4, 10.5, 11.2): burst(t, 0.12, 12)
    for i in range(SR * 6):                              # the hum: A3 with a little vibrato, a few harmonics
        t = i / SR; e = min(1, t * 5, (6 - t) * 5); p = 2 * math.pi * (220 * t + 0.06 * math.sin(2 * math.pi * 5 * t))
        x[13 * SR + i] += 0.05 * e * (math.sin(p) + 0.5 * math.sin(2 * p) + 0.25 * math.sin(3 * p))
if kind == "moon":
    for n, amp in enumerate((0.015, 0.05, 0.3)):
        for i in range(SR * 3):
            t = i / SR; e = min(1, t * 8, (3 - t) * 8); p = 2 * math.pi * (220 * t + 0.06 * math.sin(2 * math.pi * 5 * t))
            x[(4 + 3 * n) * SR + i] += amp * e * (math.sin(p) + 0.5 * math.sin(2 * p) + 0.25 * math.sin(3 * p))
if kind == "howl":
    for i in range(SR * 3, SR * 12): x[i] += 0.2 * math.sin(2 * math.pi * 700 * i / SR)
with wave.open(sys.argv[1], "wb") as w:
    w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR)
    w.writeframes(b"".join(struct.pack("<hh", v, v) for v in (max(-32768, min(32767, int(s * 32767))) for s in x)))
