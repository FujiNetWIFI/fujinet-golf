#!/usr/bin/env python3
# appmake gives a file of exactly 16 1K blocks a second, all-zero directory
# entry, which DIR lists as a nameless file. Mark such entries erased the way
# ERA does, E5 in the first byte only: Heath's CP/M 2.2.04 ends a directory
# search at an entry that is all E5 (never used), so a fully blanked one would
# hide every file after it. The directory is the first 8 logical sectors after
# the 3 boot tracks of the hz89 image (10 x 256-byte sectors a track, skewed).
import sys

SKEW = [0, 4, 8, 2, 6, 1, 5, 9, 3, 7]

with open(sys.argv[1], 'r+b') as image:
    for sector in range(8):
        off = (3 * 10 + SKEW[sector]) * 256
        image.seek(off)
        sec = bytearray(image.read(256))
        for entry in range(0, 256, 32):
            if not any(sec[entry:entry + 32]):
                sec[entry] = 0xe5
        image.seek(off)
        image.write(sec)
