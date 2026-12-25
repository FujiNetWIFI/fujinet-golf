#!/usr/bin/env python3
"""tiawav.py IN.snd OUT.wav -- the TIA's sound from its registers, a line a
frame as tools/a26sim/vprobe keeps them (AUDC0 AUDF0 AUDV0 AUDC1 AUDF1
AUDV1, hex): what a television's speaker would get, for the ear. PAL=1 in
the environment: a PAL console's clock and frame.

The chip's two voices are each a divider (AUDF + 1, three times that for
AUDC 12 to 15) clocking what AUDC picks: a square, the 4-, 5- or 9-bit
polynomial counters, the divide by 31 with its 13:18 duty, or one through
another. This is Ron Fries's description of them (TIASound), the one
every emulator began with. The registers are taken as written once a
frame, which is how the client writes them."""
import os
import struct
import sys
import wave

BIT4 = [1, 1, 0, 1, 1, 1, 0, 0, 0, 0, 1, 0, 1, 0, 0]
BIT5 = [0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 1, 1, 1, 0, 0, 0, 1, 1, 0, 1, 1, 1, 0, 1, 0, 1, 0, 0, 0, 0, 1]
DIV31 = [0] * 31
DIV31[18] = DIV31[30] = 1


def poly9():
    reg, out = 0x1FF, []
    for _ in range(511):
        out.append(reg & 1)
        reg = (reg >> 1) | (((reg ^ (reg >> 4)) & 1) << 8)
    return out


BIT9 = poly9()


class Voice:
    def __init__(self):
        self.audc = self.audf = self.audv = 0
        self.count = self.top = 0
        self.at4 = self.at5 = self.at9 = 0
        self.out = 0

    def write(self, audc, audf, audv):
        self.audc, self.audf, self.audv = audc & 15, audf & 31, audv & 15
        if self.audc == 0:
            top = 0
            self.out = self.audv
        else:
            top = self.audf + 1
            if self.audc & 12 == 12:
                top *= 3
        if top != self.top:
            self.top = top
            if self.count == 0 or top == 0:
                self.count = top
        if self.out:
            self.out = self.audv

    def tick(self):
        if self.count > 1:
            self.count -= 1
        elif self.count == 1:
            self.count = self.top
            self.at5 = (self.at5 + 1) % 31
            audc = self.audc
            if audc & 2 == 0 or (audc & 1 == 0 and DIV31[self.at5]) or (audc & 1 and BIT5[self.at5]):
                if audc & 4:
                    self.out = 0 if self.out else self.audv
                elif audc & 8:
                    if audc == 8:
                        self.at9 = (self.at9 + 1) % 511
                        self.out = self.audv if BIT9[self.at9] else 0
                    else:
                        self.out = self.audv if BIT5[self.at5] else 0
                else:
                    self.at4 = (self.at4 + 1) % 15
                    self.out = self.audv if BIT4[self.at4] else 0
        return self.out


def main():
    pal = bool(os.environ.get("PAL"))
    lines, clock = (312, 31200.0) if pal else (262, 31440.0)
    rate = 44100
    voices = [Voice(), Voice()]
    samples, owed, step, level = [], 0.0, rate / clock, 0.0
    for line in open(sys.argv[1]):
        vals = [int(part, 16) for part in line.split()]
        if len(vals) != 6:
            continue
        voices[0].write(*vals[0:3])
        voices[1].write(*vals[3:6])
        for _ in range(lines * 2):          # two of the chip's clocks a scanline
            mix = voices[0].tick() + voices[1].tick()
            owed += step
            while owed >= 1.0:
                # a little of the speaker's own smoothing
                level += (mix - level) * 0.6
                samples.append(int(level * 900))
                owed -= 1.0
    with wave.open(sys.argv[2], "wb") as out:
        out.setnchannels(1)
        out.setsampwidth(2)
        out.setframerate(rate)
        out.writeframes(struct.pack("<%dh" % len(samples), *samples))
    print("%s: %.1f seconds" % (sys.argv[2], len(samples) / rate))


if __name__ == "__main__":
    main()
