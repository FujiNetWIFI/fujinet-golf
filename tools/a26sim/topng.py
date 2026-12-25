#!/usr/bin/env python3
"""topng.py OUTDIR [NAME_a NAME_b MERGED]... -- make a PNG of every PPM the
probe wrote in OUTDIR (a colour clock five screen pixels by a scanline
three: their shape), and with three more names a merged picture of two
frames (the 36-column kernel draws half of every letter a frame: a pixel
that differs from the row's commonest colour in either frame is kept).
FROM=n in the environment: only the lines from n down are merged, the
rest is the first frame's (the rows of words under a picture in which
something moves)."""
import glob
import os
import sys

from PIL import Image


def load(path):
    return Image.open(path).convert("RGB")


def scale(img):
    return img.resize((img.size[0] * 5, img.size[1] * 3), Image.NEAREST)


def merge(one, two):
    out = one.copy()
    wide, high = one.size
    pix_one, pix_two, pix_out = one.load(), two.load(), out.load()
    for row in range(int(os.environ.get("FROM", "0")), min(high, two.size[1])):
        count = {}
        for col in range(wide):
            count[pix_one[col, row]] = count.get(pix_one[col, row], 0) + 1
        common = max(count, key=count.get)
        for col in range(wide):
            if pix_one[col, row] == common and pix_two[col, row] != common:
                pix_out[col, row] = pix_two[col, row]
    return out


def main():
    folder = sys.argv[1]
    for path in sorted(glob.glob(os.path.join(folder, "*.ppm"))):
        scale(load(path)).save(path[:-4] + ".png")
    rest = sys.argv[2:]
    while len(rest) >= 3:
        one, two, name = rest[:3]
        rest = rest[3:]
        merged = merge(load(os.path.join(folder, one + ".ppm")), load(os.path.join(folder, two + ".ppm")))
        scale(merged).save(os.path.join(folder, name + ".png"))


if __name__ == "__main__":
    main()
