#!/usr/bin/env python3
"""The stock ColecoVision's 1K, after a run: how much the variables take
and how deep the stack went.

    tools/coleco/checkram.py build/coleco/golf.map RAM.bin

RAM.bin is 7000h-73FFh as a rig left it (tmsrun: dump ram.bin 0x7000 0x400).
At start-up the cartridge fills everything from the end of its variables
(ramend) to the stack's top (7400h) with A5h; the lowest byte that is no
longer A5h is as deep as the stack went. Exits 1 if it came within 16
bytes of the variables.
"""
import re
import sys


def main():
    sym = {}
    for line in open(sys.argv[1]):
        m = re.match(r"(\S+)\s+=\s+\$([0-9A-Fa-f]+)", line)
        if m:
            sym[m.group(1)] = int(m.group(2), 16)
    ram = open(sys.argv[2], "rb").read()
    assert len(ram) == 0x400, len(ram)
    end = sym["ramend"] - 0x7000
    low = end
    while low < 0x400 and ram[low] == 0xA5:
        low += 1
    print("variables 7000h-%04Xh (%d bytes); stack 7400h down to %04Xh (%d bytes); %d bytes never touched" %
          (0x7000 + end - 1, end, 0x7000 + low, 0x400 - low, low - end))
    if low - end < 16:
        sys.exit(1)


if __name__ == "__main__":
    main()
