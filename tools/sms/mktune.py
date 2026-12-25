#!/usr/bin/env python3
"""mktune.py OUT.bin -- the title's tune (music/title.txt, through
tools/intv/mus.py as every port has it) arranged for the Master System's two
chips, as streams src/sms/mus.asm plays a jiffy at a time from a ROM bank.
FujiBarrage's tools/sms/mkmus_sms.py, for one tune.

  the PSG (every console): the melody on tone 1, a third under it on tone 2,
  the bass on tone 3 (up an octave under the chip's 109 Hz), the drums on
  the noise (the kick a thump on tone 3 as well)
  the YM2413 (a Japanese console, a Mark III's FM unit): rhythm mode's
  drums, the melody a trumpet, violins a third under it, a synth bass, and
  the bass note's third and fifth as a soft pad

The bank (at 8000h): the PSG stream's address, the FM stream's, then them:

  80h + n - 1     wait n jiffies (1-64)
  FEh lo hi       go to (the loop)
  1-1Fh           the PSG's: that many bytes for the chip follow
  a register      the FM's (under 40h): its value follows
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, os.path.join(HERE, "..", "intv"))
import mus            # noqa: E402

CLOCK = 3579545.0
MAJOR = [0, 2, 4, 5, 7, 9, 11]          # the tune is in C
VIOLIN, TRUMPET, SYNBASS = 1, 7, 13


def under(note):
    """a third under a note of the scale"""
    spot = MAJOR.index(note % 12)
    return note - (note % 12 - MAJOR[(spot - 2) % 7]) % 12


def triad(root):
    """the third and the fifth over a bass note, in the scale"""
    return root + (4 if (root + 4) % 12 in MAJOR else 3), root + 7


def period(freq):
    return max(1, min(1023, round(CLOCK / (32 * freq))))


def psg(low, high):
    """per jiffy the bytes that make the chip sound as it should then"""
    out, have = [], {}
    for one, two in zip(low, high):
        tones = [(None, 15)] * 3
        noise, hush = None, 15
        if two:
            _, note, age = two
            tones[0] = (period(mus.freq(note)), 3 if age < 2 else 6)
            tones[1] = (period(mus.freq(under(note))), 8 if age < 2 else 10)
        if one:
            kind, note, age = one
            if kind == "bass":
                freq = mus.freq(note)
                while freq < 110:
                    freq *= 2
                tones[2] = (period(freq), 2 if age < 2 else 6)
            elif kind == "K":
                tones[2] = (period((300.0, 140.0)[age]), (1, 3)[age])
                noise, hush = 6, (6, 10)[age]
            elif kind == "S":
                noise, hush = 5, (6, 9, 12)[age]
            else:
                noise, hush = 4, 11
        raw = bytearray()
        for chan, (per, att) in enumerate(tones):
            if per is not None and have.get(chan) != per:
                raw += bytes([0x80 | chan << 5 | per & 15, per >> 4])
                have[chan] = per
            if have.get(4 + chan) != att:
                raw.append(0x90 | chan << 5 | att)
                have[4 + chan] = att
        if noise is not None and have.get(3) != noise:
            raw.append(0xE0 | noise)
        have[3] = noise                         # (struck again: the control again)
        if have.get(7) != hush:
            raw.append(0xF0 | hush)
            have[7] = hush
        out.append(bytes([len(raw)]) + raw if raw else b"")
    return b"", out


def fnum(freq):
    for block in range(8):
        num = round(freq * (1 << (19 - block)) / (CLOCK / 72))
        if num <= 511:
            return num, block
    raise SystemExit("too high for the YM2413")


def yamaha(low, high):
    """per jiffy the registers written: channel 0 the melody, 1 under it, 2
    the bass, 3 and 4 the pad, 6 to 8 the drums"""
    out, held = [], {}
    for one, two in zip(low, high):
        regs = []

        def note_off(chan):
            if chan in held:
                num, block = held.pop(chan)
                regs.extend([(0x20 + chan, block << 1 | num >> 8)])

        def note_on(chan, note, inst, soft):
            note_off(chan)
            num, block = fnum(mus.freq(note))
            regs.extend([(0x30 + chan, inst << 4 | soft), (0x10 + chan, num & 255),
                         (0x20 + chan, 0x10 | block << 1 | num >> 8)])
            held[chan] = (num, block)

        if not two:
            note_off(0)
            note_off(1)
        elif two[2] == 0:
            note_on(0, two[1], TRUMPET, 2)
            note_on(1, under(two[1]), VIOLIN, 6)
        if not one:
            for chan in (2, 3, 4):
                note_off(chan)
        elif one[0] == "bass" and one[2] == 0:
            root = one[1]
            while mus.freq(root) < 60:
                root += 12
            note_on(2, root, SYNBASS, 3)
            for chan, note in zip((3, 4), triad(root % 12 + 60)):
                note_on(chan, note, VIOLIN, 10)
        elif one[0] in ("K", "S", "H") and one[2] == 0:
            regs += [(0x0E, 0x20), (0x0E, 0x20 | {"K": 0x10, "S": 0x08, "H": 0x01}[one[0]])]
        out.append(b"".join(bytes(pair) for pair in regs))
    # rhythm mode: its pitches (the YM2413's recommended) and how loud
    begin = b"".join(bytes(pair) for pair in (
        (0x0E, 0x20), (0x16, 0x20), (0x17, 0x50), (0x18, 0xC0), (0x26, 0x05), (0x27, 0x05), (0x28, 0x01),
        (0x36, 0x04), (0x37, 0x64), (0x38, 0x64)))
    return begin, out


def stream(begin, events, base):
    """the whole tune goes round: what it begins with, once, is before that"""
    out, wait = bytearray(begin), 0
    again = base + len(out)

    def flush():
        nonlocal wait
        while wait:
            some = min(64, wait)
            out.append(0x80 + some - 1)
            wait -= some

    for event in events:
        if event:
            flush()
            out.extend(event)
        wait += 1
    flush()
    return bytes(out) + bytes([0xFE, again & 255, again >> 8])


def main():
    song = mus.parse(os.path.join(TOP, "music", "title.txt"))
    assert song.loop == 0
    low, high = [], []
    for name in song.order:
        low += mus.frames(song, name, 1)
        high += mus.frames(song, name, 2)
    first = stream(*psg(low, high), 0x8004)
    second = stream(*yamaha(low, high), 0x8004 + len(first))
    data = struct.pack("<2H", 0x8004, 0x8004 + len(first)) + first + second
    open(sys.argv[1], "wb").write(data)
    print("mktune: %d jiffies, PSG %d bytes, FM %d bytes" % (len(low), len(first), len(second)))


if __name__ == "__main__":
    main()
