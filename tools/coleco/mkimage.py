#!/usr/bin/env python3
"""mkimage.py PREFIX OUT -- the ColecoVision cartridge image from z80asm's
-split-bin output (PREFIX_code_user.bin for 8000h-DFFFh, PREFIX_rodata_user.bin
for E000h-F7FFh) and PREFIX.map.

The image is the 32K window, flat. F800h and up is the FujiNet cartridge's
mailbox: it must be clear but for the "FUJI" claim this stamps at image
offset 7CFCh. Checks the 55 AA header, each section's room, and the RAM:
the variables must end below the stack's floor (STKLOW in equ.inc).
"""
import os
import re
import sys

CLAIM_OFF = 0x7CFC
CLAIM = b"FUJI"
SECT = [("code_user", 0x0000, 0x6000), ("rodata_user", 0x6000, 0x1800)]


def main():
    prefix, out = sys.argv[1:3]
    window = bytearray(0x8000)
    used = {}
    for name, off, size in SECT:
        path = "%s_%s.bin" % (prefix, name)
        data = open(path, "rb").read() if os.path.exists(path) else b""
        if len(data) > size:
            sys.exit("mkimage: %s is %d bytes, over its %d" % (name, len(data), size))
        window[off:off + len(data)] = data
        used[name] = len(data)
    if window[0:2] != b"\x55\xAA":
        sys.exit("mkimage: no 55 AA header")
    sym = {}
    for line in open(prefix + ".map"):
        m = re.match(r"(\S+)\s+=\s+\$([0-9A-Fa-f]+)", line)
        if m:
            sym[m.group(1)] = int(m.group(2), 16)
    ram = sym["ramend"]
    here = os.path.dirname(os.path.abspath(__file__))
    equ = open(os.path.join(here, "../../src/coleco/equ.inc")).read()
    low = int(re.search(r"defc\s+STKLOW\s*=\s*\$([0-9A-Fa-f]+)", equ).group(1), 16)
    if ram > low:
        sys.exit("mkimage: the variables end at %04Xh, over the stack's floor (%04Xh) by %d" % (ram, low, ram - low))
    window[CLAIM_OFF:CLAIM_OFF + 4] = CLAIM
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    open(out, "wb").write(bytes(window))
    print("coleco: %s; code %d/24576, words and tables %d/6144, RAM %d/%d (%d free)" %
          (out, used["code_user"], used["rodata_user"], ram - 0x7000, low - 0x7000, low - ram))


if __name__ == "__main__":
    main()
