# SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm.
# Writes a synthetic "voice" for the vocoder tests: a 110 Hz glottal buzz through three formant resonators that
# walk through the vowels a-e-i-o-u (0.4 s each, short gaps), 16-bit mono WAV.
#   python3 test/audio/make_voice.py out.wav [rate=48000] [seconds=3]
import math, struct, sys, wave

out = sys.argv[1]
sr = int(sys.argv[2]) if len(sys.argv) > 2 else 48000
secs = float(sys.argv[3]) if len(sys.argv) > 3 else 3.0
VOWELS = [(730, 1090, 2440), (530, 1840, 2480), (270, 2290, 3010), (570, 840, 2410), (300, 870, 2240)]

def coefs(f, bw):
    r = math.exp(-math.pi * bw / sr)
    return 2 * r * math.cos(2 * math.pi * f / sr), -r * r, 1 - r

state = [[0.0, 0.0] for _ in range(3)]
n = int(sr * secs)
samples = []
phase = 0.0
for i in range(n):
    t = i / sr
    seg = int(t / 0.5)
    within = t - seg * 0.5
    fs = VOWELS[seg % len(VOWELS)]
    gate = 1.0 if within < 0.4 else 0.0
    phase += 110.0 * (1 + 0.03 * math.sin(2 * math.pi * 5 * t)) / sr
    if phase >= 1: phase -= 1
    src = (1.0 - 2 * phase) * gate                      # a saw as the buzz
    y = 0.0
    for k, f in enumerate(fs):
        a1, a2, g = coefs(f, 80 + 40 * k)
        s = state[k]
        v = g * src + a1 * s[0] + a2 * s[1]
        s[1] = s[0]; s[0] = v
        y += v / (k + 1)
    samples.append(max(-1.0, min(1.0, y * 0.9)))
peak = max(abs(x) for x in samples) or 1
with wave.open(out, 'wb') as w:
    w.setnchannels(1); w.setsampwidth(2); w.setframerate(sr)
    w.writeframes(b''.join(struct.pack('<h', int(x / peak * 0.7 * 32767)) for x in samples))
print(f"{out}: {n} frames at {sr} Hz")
