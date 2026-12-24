#!/usr/bin/env python3
"""h89check.py -- the H89 build's image and memory budget (no overlays).

  h89check.py BASE --os cpm|hdos --top ADDR

BASE is the link's output without its suffix (r2r/h89-cpm/barrage):
BASE.map and BASE.com (CP/M) or BASE.abs (HDOS).

CP/M  The image is loaded at 0100H. z88dk writes the variables (BSS) into
      the .COM as zeros; the startup clears them anyway, so the file is cut
      where they begin (the H17 loads 20 s of 46K: every K counts). The
      variables and a stack must end under --top: the BDOS of a 62K CP/M,
      the one FNDISK needs.
HDOS  The .ABS (header FF 00, load, length, entry) must end where the
      variables begin (CRT_TRIM_BSS), and they must end under --top: what
      HDOS leaves with FN: loaded (src/h89/tpa.asm checks it on the
      machine, with whatever drivers are loaded).

On a failure BASE.com/.abs is removed, so the next make links again.
"""
import argparse
import os
import re
import sys

STACK = 384             # CP/M: the stack is under the BDOS (measure it: h89sim)


def fail(base, msg):
    for ext in (".com", ".abs"):
        try:
            os.remove(base + ext)
        except OSError:
            pass
    sys.exit("h89check: " + msg)


def read_map(path):
    glob = {}
    for line in open(path):
        found = re.match(r"^(\w+)\s*=\s*\$([0-9A-Fa-f]+)\s*;", line)
        if found:
            glob[found.group(1)] = int(found.group(2), 16)
    return glob


def main():
    parser = argparse.ArgumentParser(usage=__doc__)
    parser.add_argument("base")
    parser.add_argument("--os", choices=["cpm", "hdos"], required=True)
    parser.add_argument("--top", type=lambda text: int(text, 0), required=True)
    args = parser.parse_args()
    base = args.base
    glob = read_map(base + ".map")
    bss, end = glob["__BSS_head"], glob["__BSS_END_tail"]
    if args.os == "cpm":
        img = open(base + ".com", "rb").read()
        if len(img) == end - 0x100:
            img = img[:bss - 0x100]
            open(base + ".com", "wb").write(img)
        if len(img) != bss - 0x100:
            fail(base, "%s.com is %d bytes for an image of 0100H-%04XH" % (base, len(img), bss - 1))
        need = end + STACK
        print("h89check: image 0100H-%04XH (%d bytes), variables %04XH-%04XH, "
              "a stack to %04XH: %d bytes under %04XH" % (bss - 1, len(img), bss, end - 1, need,
                                                         args.top - need, args.top))
    else:
        img = open(base + ".abs", "rb").read()
        load, length = img[2] | img[3] << 8, img[4] | img[5] << 8
        if img[:2] != b"\xff\x00" or len(img) < 8 + length or load + length != bss:
            fail(base, "%s.abs is not a header and the image up to BSS (%04XH, %d bytes, BSS at %04XH)"
                 % (base, load, len(img), bss))
        need = end
        print("h89check: image %04XH-%04XH (%d bytes), variables %04XH-%04XH: %d bytes under %04XH"
              % (load, bss - 1, length, bss, end - 1, args.top - need, args.top))
    if need > args.top:
        fail(base, "the program ends at %04XH, past %04XH" % (need, args.top))


if __name__ == "__main__":
    main()
