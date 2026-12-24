#!/usr/bin/env python3
"""Are two of tmsrun's `vram` dumps the same screen?

    vramsame.py A B

Compares what shows: the patterns and colours of all 24 rows of cells
(each pixel's colour, so two ways of saying one picture are the same) and
the sprite table up to its end. Prints what differs; exits 1 if anything.
"""
import sys


def screen(v):
    out = bytearray(256 * 192)
    for y in range(192):
        base = (y // 8) * 256 + y % 8
        for cx in range(32):
            p, c = v[base + cx * 8], v[0x2000 + base + cx * 8]
            for b in range(8):
                out[y * 256 + cx * 8 + b] = (c >> 4) if p >> (7 - b) & 1 else (c & 15)
    return out


def sprites(v):
    out = []
    for i in range(32):
        e = v[0x1B00 + i * 4:0x1B04 + i * 4]
        if e[0] == 0xD0:
            break
        if 0xC0 <= e[0] < 0xD0:
            continue
        out.append(bytes(e))
    return out


def main():
    a, b = (open(f, "rb").read() for f in sys.argv[1:3])
    sa, sb = screen(a), screen(b)
    bad = [i for i in range(len(sa)) if sa[i] != sb[i]]
    rows = sorted({i // 256 // 8 for i in bad})
    print("%d pixels differ%s" % (len(bad), (" (rows of cells %s)" % rows) if rows else ""))
    pa, pb = sprites(a), sprites(b)
    if pa != pb:
        print("the sprites differ: %s / %s" % ([p.hex() for p in pa], [p.hex() for p in pb]))
    sys.exit(1 if bad or pa != pb else 0)


if __name__ == "__main__":
    main()
