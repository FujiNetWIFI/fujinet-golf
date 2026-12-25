#!/usr/bin/env python3
"""refcheck.py SNAPSHOT.ppm REFERENCE [OUT.png [SNAPSHOT2.ppm]] -- hold a frame the probe
saved to the server's picture of it (server/cmd/vcscheck's -all FILE: a
colour register value for each colour clock of each of the screen's
scanlines). Prints how many pixels differ; with OUT.png, a picture of
where (the frame, its differing pixels magenta). With a second snapshot
the two frames are merged first: the rows of words are drawn half a frame
each. PAL=1 in the environment: a PAL television's colours. Exit status 1
if any differ."""
import sys

from PIL import Image

NTSC = None


def palette():
    """The television's palette (PAL=1 in the environment: a PAL one's), out
    of the server's own table."""
    import os
    import re
    here = os.path.dirname(os.path.abspath(__file__))
    text = open(os.path.join(here, "..", "..", "server", "internal", "vcs", "palette.go")).read()
    name = "PalettePAL" if os.environ.get("PAL") else "PaletteNTSC"
    block = text.split(name + " = [128]uint32{")[1].split("}")[0]
    return [int(val, 16) for val in re.findall(r"0x([0-9A-F]{6})", block)]


def merged(one, two):
    """Two frames as one: on each line, a pixel that is not the line's
    commonest colour in either frame is kept."""
    out = one.copy()
    wide, high = one.size
    pix_one, pix_two, pix_out = one.load(), two.load(), out.load()
    for row in range(min(high, two.size[1])):
        count = {}
        for col in range(wide):
            count[pix_one[col, row]] = count.get(pix_one[col, row], 0) + 1
        common = max(count, key=count.get)
        for col in range(wide):
            if pix_one[col, row] == common and pix_two[col, row] != common:
                pix_out[col, row] = pix_two[col, row]
    return out


def main():
    shot = Image.open(sys.argv[1]).convert("RGB")
    if len(sys.argv) > 4:       # a second frame: the 36-column kernel's other half
        shot = merged(shot, Image.open(sys.argv[4]).convert("RGB"))
    ref = open(sys.argv[2], "rb").read()
    lines = len(ref) // 160
    table = palette()
    want = [[table[ref[row * 160 + col] >> 1] for col in range(160)] for row in range(lines)]
    wide, high = shot.size
    pix = shot.load()
    got = [[(pix[col, row][0] << 16) | (pix[col, row][1] << 8) | pix[col, row][2] for col in range(wide)]
           for row in range(high)]
    # the picture's first line in the frame: where the fewest pixels differ
    best = None
    for top in range(0, high - lines + 1):
        diff = sum(1 for row in range(lines) for col in range(160) if got[top + row][col] != want[row][col])
        if best is None or diff < best[0]:
            best = (diff, top)
    diff, top = best
    print("picture at line %d of the frame: %d of %d pixels differ" % (top, diff, lines * 160))
    by_row = {}
    for row in range(lines):
        count = sum(1 for col in range(160) if got[top + row][col] != want[row][col])
        if count:
            by_row[row] = count
    if by_row:
        print("lines that differ:", " ".join("%d:%d" % item for item in sorted(by_row.items())[:60]))
    if len(sys.argv) > 3:
        out = shot.copy()
        mark = out.load()
        for row in range(lines):
            for col in range(160):
                if got[top + row][col] != want[row][col]:
                    mark[col, top + row] = (255, 0, 255)
        out.resize((wide * 5, high * 3), Image.NEAREST).save(sys.argv[3])
    return 1 if diff else 0


if __name__ == "__main__":
    sys.exit(main())
