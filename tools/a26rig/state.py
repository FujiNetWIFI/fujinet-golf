#!/usr/bin/env python3
"""state.py DUMP.mem... -- the client's cells in a dump of vprobe's (the
planes, then the zero page): what screen, the link, the decoder, the hole.
The names and their order are src/atari2600/gdefs.inc's VARs."""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def cells():
    out, addr = [], 0x80
    for line in open(os.path.join(HERE, "..", "..", "src", "atari2600", "gdefs.inc")):
        hit = re.match(r"\s+VAR\s+(\w+),(\d+)", line)
        if hit:
            out.append((hit.group(1), addr, int(hit.group(2))))
            addr += int(hit.group(2))
    return out, addr


def odd(path, names, want):
    """the cells named in `want` at each odd frame of a probe's log"""
    for line in open(path, errors="replace"):
        hit = re.search(r"(?:ODD|WAS) (\d+) lines, frame (\d+): (pc \S+ )?([0-9A-F]{256})", line)
        if not hit:
            continue
        ram = bytes.fromhex(hit.group(4))
        words = ["%s=%s" % (name, ram[addr - 0x80:addr - 0x80 + size].hex().upper())
                 for name, addr, size in names if name in want]
        print("%s lines, frame %s: %s%s" % (hit.group(1), hit.group(2), hit.group(3) or "", " ".join(words)))


def main():
    names, pool = cells()
    if sys.argv[1] == "-odd":
        want = sys.argv[3].split(",") if len(sys.argv) > 3 else \
            "MSCR,MRET,LREQ,RLEFT,DTYP,DHN,VFLAGS,HFLAGS,MODE,HUDD,LF2,LACT".split(",")
        odd(sys.argv[2], names, want)
        return
    for path in sys.argv[1:]:
        data = open(path, "rb").read()
        planes, ram = data[:768], data[768:]
        words = []
        for name, addr, size in names:
            val = ram[addr - 0x80:addr - 0x80 + size]
            words.append("%s=%s" % (name, val.hex().upper()))
        print("%s:" % os.path.basename(path))
        line = ""
        for word in words:
            if len(line) + len(word) > 110:
                print("  " + line)
                line = ""
            line += word + " "
        print("  " + line)
        print("  pool " + ram[pool - 0x80:0x78].hex() + "  stack " + ram[0x78:].hex())
        head = planes[512:512 + 43]
        print("  head " + head.hex())
        print("  vhdr " + planes[1:18].hex() + "  win " + planes[0x12:0x1A].hex() + "  bwin " + planes[0x1A:0x1D].hex())
        print("  sflags " + planes[0x1D:0x25].hex() + "  map %d,%d  rooms %d" % (planes[0x25], planes[0x26], planes[0x27])
              + "  name %r room %r" % (planes[0x28:0x30].rstrip(b"\0").decode("latin1"), planes[0x30:0x38].rstrip(b"\0").decode("latin1"))
              + "  lidx %04X want %d page %d err %d tot %04X" % (planes[0x38] | planes[0x39] << 8, planes[0x3A], planes[0x3B],
                                                                    planes[0x3C], planes[0x3D] | planes[0x3E] << 8))


if __name__ == "__main__":
    main()
