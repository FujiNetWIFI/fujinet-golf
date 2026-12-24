#!/usr/bin/env python3
"""Hold a TMS9918A client's picture to the server's.

    tmscheck.py VRAM SLOTS [map]

VRAM is tmsrun's `vram` dump (16K, then the 8 registers); SLOTS is refview's
FILE.N.slots for the scene shown (a class a pixel, 256 by 136). Each pixel's
colour on the screen (its cell row's pattern bit choosing the ink or the
paper of that row's colour byte) must be its class's colour
(src/tms9918/tview.asm tv_cols; `map`: the map's, leaves black). Prints how
many differ; exits 1 if any do.
"""
import sys

W, H = 256, 136
ROW0 = 1
COLS = [7, 12, 2, 3, 11, 4, 12, 1, 6, 1]


def picture(v):
    """the picture's pixels as colour numbers"""
    out = bytearray(W * H)
    for y in range(H):
        base = (ROW0 + y // 8) * 256 + y % 8
        for cx in range(32):
            p = v[base + cx * 8]
            c = v[0x2000 + base + cx * 8]
            for b in range(8):
                out[y * W + cx * 8 + b] = (c >> 4) if p >> (7 - b) & 1 else (c & 15)
    return out


def main():
    v = open(sys.argv[1], "rb").read()
    want = open(sys.argv[2], "rb").read()
    cols = list(COLS)
    if len(sys.argv) > 3 and sys.argv[3] == "map":
        cols[6] = 1
    assert len(want) == W * H, len(want)
    got = picture(v)
    bad = [i for i in range(W * H) if got[i] != cols[want[i]]]
    print("%d pixels differ" % len(bad))
    for i in bad[:8]:
        print("  x %d y %d: colour %d, want class %d (colour %d)" % (i % W, i // W, got[i], want[i], cols[want[i]]))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
