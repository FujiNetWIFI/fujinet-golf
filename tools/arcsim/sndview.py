#!/usr/bin/env python3
"""sndview.py -- a recording of the Arcadia's sound (ARCSIM_WAV) as notes:
each run of 50 ms windows of one pitch, its start, its length, its pitch.

    sndview.py FILE.wav
"""
import math
import struct
import sys
import wave

NOTES = "C C# D D# E F F# G G# A A# B".split()
snd = wave.open(sys.argv[1])
count, rate, chans = snd.getnframes(), snd.getframerate(), snd.getnchannels()
mono = struct.unpack("<%dh" % (count * chans), snd.readframes(count))[::chans]
win = rate // 20
runs = []
for base in range(0, len(mono) - win, win):
    seg = mono[base:base + win]
    mean = sum(seg) / win
    if max(seg) - min(seg) < 1000:
        what = "."
    else:
        ups = [pos for pos in range(1, win) if seg[pos - 1] < mean <= seg[pos]]
        gaps = [late - early for early, late in zip(ups, ups[1:])]
        if len(gaps) < 2 or max(gaps) > 1.3 * min(gaps):
            what = "noise" if len(gaps) >= 2 else "low"
        else:
            freq = rate * len(gaps) / (ups[-1] - ups[0])
            semi = round(12 * math.log2(freq / 440)) + 69
            what = "%s%d" % (NOTES[semi % 12], semi // 12 - 1)
    if runs and runs[-1][0] == what:
        runs[-1][2] += 1
    else:
        runs.append([what, base // win, 1])
print("%.1f s at %d Hz" % (len(mono) / rate, rate))
print("  ".join("%.2f:%s*%d" % (start / 20, what, num) for what, start, num in runs if what != "."))
