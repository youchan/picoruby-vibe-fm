# SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm.
# RMS of an output WAV inside and between the synthetic voice's vowels (test/audio/make_voice.py: 0.4 s vowel,
# 0.1 s gap, every 0.5 s). python3 scripts/gap_rms.py build/test-vocoder/audio.wav
import math, struct, sys, wave
w = wave.open(sys.argv[1]); n = w.getnframes(); ch = w.getnchannels(); sw = w.getsampwidth(); sr = w.getframerate()
d = w.readframes(n)
x = struct.unpack('<%dh' % (n * ch), d) if sw == 2 else struct.unpack('<%df' % (n * ch), d)
x = [v / 32768 if sw == 2 else v for v in x[::ch]]
def rms(a, b):
    s = x[int(a * sr):int(b * sr)]
    return math.sqrt(sum(v * v for v in s) / max(1, len(s)))
vow = [rms(k * 0.5 + 0.1, k * 0.5 + 0.35) for k in range(5)]
gap = [rms(k * 0.5 + 0.43, k * 0.5 + 0.5) for k in range(5)]
print('vowels %s  gaps %s  mean vowel %.4f gap %.4f' % (' '.join('%.3f' % v for v in vow), ' '.join('%.4f' % g for g in gap),
      sum(vow) / 5, sum(gap) / 5))
