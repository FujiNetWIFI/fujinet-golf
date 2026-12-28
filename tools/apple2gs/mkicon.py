#!/usr/bin/env python3
"""mkicon.py ART OUT -- the Finder's icon file (type ICN, $CA; Apple's File
Type Note $CA) for the Apple II's disk, from the pictures in ART
(gfx/finder-icon.txt): the large icon, then the small one, each a line
"big" or "small" and its rows. A digit is a colour, a dot is outside the
mask. The file has one icon, for GOLF.SYSTEM of type SYS."""
import struct
import sys

NAME = b"GOLF.SYSTEM"
SYS = 0xFF


def pictures(text):
    pics, rows = {}, None
    for line in text.splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        if line in ("big", "small"):
            rows = pics[line] = []
        else:
            rows.append(line)
    return pics


def image(rows):
    width = len(rows[0])
    if width % 2 or any(len(r) != width for r in rows):
        sys.exit("mkicon: rows of one even width, please")
    colour = bytes.fromhex("".join(rows).replace(".", "0"))
    mask = bytes.fromhex("".join("0" if c == "." else "f" for r in rows for c in r))
    return struct.pack("<4H", 0x8000, len(colour), len(rows), width) + colour + mask


def pstring(s, size):
    return (bytes([len(s)]) + s).ljust(size, b"\0")


def main():
    pics = pictures(open(sys.argv[1]).read())
    entry = (pstring(b"", 64)               # no application behind it: it is one
             + pstring(NAME, 16)
             + struct.pack("<2H", SYS, 0)   # the type, and any aux type
             + image(pics["big"]) + image(pics["small"]))
    head = struct.pack("<LHL", 0, 1, 0) + bytes(16)
    with open(sys.argv[2], "wb") as f:
        f.write(head + struct.pack("<H", len(entry) + 2) + entry + bytes(2))


main()
