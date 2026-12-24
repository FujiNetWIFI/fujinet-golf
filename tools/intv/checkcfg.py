#!/usr/bin/env python3
"""Fail if the Intellivision ROM would land where it mustn't, from as1600's .cfg memory map:
  $2000-$2FFF, $7000-$7FFF, $E000-$EFFF  the ECS's ROM (an ECS may be attached: its keyboard is
                                           read); the EXEC also runs whatever is at $7000 at power-up
  $8000-$9FFF                             the FujiNet cartridge's RAM and its mailbox
  $B800-$BFFF, $F800-$FFFF                GRAM shows through there on some consoles
FujiBarrage's (tools/intv/checkcfg.py; M.U.L.E.'s before it). Prints each segment's use.
usage: checkcfg.py [-test] golf.cfg
  -test: a TEST=1 build (jzIntv with no ECS, never a console): $7100-$7FFF allowed"""
import re
import sys

BAD = [(0x2000, 0x2FFF, "the ECS's ROM"), (0x7000, 0x7FFF, "the ECS's ROM"), (0xE000, 0xEFFF, "the ECS's ROM"),
       (0x8000, 0x9FFF, "the cartridge's RAM and mailbox"), (0xB800, 0xBFFF, "a GRAM mirror"),
       (0xF800, 0xFFFF, "a GRAM mirror")]
wrong = 0
words = 0
if sys.argv[1] == "-test":
    del sys.argv[1]
    BAD = [span for span in BAD if span[0] != 0x7000] + [(0x7000, 0x70FF, "the word the EXEC runs at $7000")]
for line in open(sys.argv[1]):
    hit = re.match(r"\s*\$([0-9A-Fa-f]+)\s*-\s*\$([0-9A-Fa-f]+)\s*=\s*\$([0-9A-Fa-f]+)", line)
    if not hit:
        continue
    low = int(hit.group(3), 16)
    high = low + int(hit.group(2), 16) - int(hit.group(1), 16)
    words += high - low + 1
    print("  ROM $%04X-$%04X  %5d words" % (low, high, high - low + 1))
    for first, last, what in BAD:
        if low <= last and high >= first:
            print("checkcfg.py: ROM at $%04X-$%04X overlaps $%04X-$%04X, %s" % (low, high, first, last, what))
            wrong += 1
print("  %d words of ROM" % words)
sys.exit(1 if wrong else 0)
