#!/usr/bin/env python3
"""cmpframe.py SNAPSHOT.png REF [NAME] -- hold MAME's picture of the
Astrocade to the server's (astrogen's .ref: a colour byte a pixel, 160 a
line of the screen).

MAME's frame is 352 by 240: the screen's memory begins 16 pixels in and 22
lines down, a pixel of it two wide and a line two scanlines. Both scanlines
of every line and both halves of every pixel are compared, by the colour
MAME's palette gives the byte (the same sum as the server's:
internal/astro/palette.go). The margins are left out: they show a
register's colour for as long as the interrupt that changes it is early or
late, which no row of the picture does. A reference byte of FFH is a
pixel not held to one colour (with the gauge up, the left's pixels in the
rows before a band that writes the right's register of their value).

Says how many pixels differ, and where the first few are; exits 1 if any.
"""
import math
import sys
import zlib
import struct

WIDE, LEFT, TOP = 160, 16, 22


def palette(value):
    hue, luma = value >> 3, 2 * (value & 7)
    angle = hue / 32 * 2 * math.pi
    redd = bluu = 0.0
    if hue:
        redd = struct.unpack("f", struct.pack("f", 0.75 * math.sin(angle)))[0]
        bluu = struct.unpack("f", struct.pack("f", 1.15 * math.cos(angle)))[0]
    f32 = lambda v: struct.unpack("f", struct.pack("f", v))[0]
    level = f32(luma / 15)
    clamp = lambda v: max(0, min(255, int(f32(v) * 255)))
    red = clamp(f32(redd + level))
    green = clamp(f32(f32(level - f32(0.299) * f32(redd + level) - f32(0.114) * f32(bluu + level)) / f32(0.587)))
    blue = clamp(f32(bluu + level))
    return red, green, blue


def png(path):
    """A PNG's size and rows of (r, g, b): 8-bit RGB or RGBA or palette, not interlaced."""
    data = open(path, "rb").read()
    assert data[:8] == b"\x89PNG\r\n\x1a\n", path
    at, chunks, pal = 8, b"", None
    while at < len(data):
        size, kind = struct.unpack(">I4s", data[at:at + 8])
        body = data[at + 8:at + 8 + size]
        if kind == b"IHDR":
            wide, high, depth, colour, _, _, lace = struct.unpack(">IIBBBBB", body)
            assert depth == 8 and lace == 0, "an 8-bit PNG, not interlaced"
        elif kind == b"PLTE":
            pal = [tuple(body[i:i + 3]) for i in range(0, len(body), 3)]
        elif kind == b"IDAT":
            chunks += body
        at += 12 + size
    step = {2: 3, 6: 4, 3: 1, 0: 1}[colour]
    raw = zlib.decompress(chunks)
    rows, prev = [], bytearray(wide * step)
    for line in range(high):
        base = line * (wide * step + 1)
        kind = raw[base]
        cur = bytearray(raw[base + 1:base + 1 + wide * step])
        for i in range(len(cur)):
            left = cur[i - step] if i >= step else 0
            up = prev[i]
            upleft = prev[i - step] if i >= step else 0
            if kind == 1:
                cur[i] = (cur[i] + left) & 255
            elif kind == 2:
                cur[i] = (cur[i] + up) & 255
            elif kind == 3:
                cur[i] = (cur[i] + (left + up) // 2) & 255
            elif kind == 4:
                pred = left + up - upleft
                pa, pb, pc = abs(pred - left), abs(pred - up), abs(pred - upleft)
                best = left if pa <= pb and pa <= pc else (up if pb <= pc else upleft)
                cur[i] = (cur[i] + best) & 255
        if colour == 3:
            rows.append([pal[v] for v in cur])
        elif colour == 0:
            rows.append([(v, v, v) for v in cur])
        else:
            rows.append([tuple(cur[i:i + 3]) for i in range(0, len(cur), step)])
        prev = cur
    return wide, high, rows


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    name = sys.argv[3] if len(sys.argv) > 3 else sys.argv[1]
    wide, high, rows = png(sys.argv[1])
    ref = open(sys.argv[2], "rb").read()
    lines = len(ref) // WIDE
    colours = [palette(v) for v in range(256)]
    bad, where, free = 0, [], 0
    for line in range(lines):
        for col in range(WIDE):
            if ref[line * WIDE + col] == 0xFF:  # (one of two colours, as an interrupt comes)
                free += 1
                continue
            want = colours[ref[line * WIDE + col]]
            for scan in range(2):
                for half in range(2):
                    got = rows[TOP + 2 * line + scan][LEFT + 2 * col + half]
                    if got != want:
                        bad += 1
                        if len(where) < 4:
                            where.append("line %d col %d scan %d: %s, not %s" % (line, col, scan, got, want))
    total = (lines * WIDE - free) * 4
    note = " (%d more are not held to one colour)" % (free * 4) if free else ""
    if bad:
        print("%s: %d of %d pixels differ%s (%s)" % (name, bad, total, note, "; ".join(where)))
        sys.exit(1)
    print("%s: 0 of %d pixels differ%s" % (name, total, note))


if __name__ == "__main__":
    main()
