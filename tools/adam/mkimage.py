#!/usr/bin/env python3
"""The Adam's boot media from the program z88dk linked: r2r/adam/golf.ddp
(a data pack, 256K) and golf.dsk (a disk, 160K).

usage: mkimage.py BUILD R2R   (BUILD/golf.ddp and BUILD/golf.map)

z88dk's .ddp has its bootstrap in block 0 and the program in blocks 1..N
(the bootstrap reads them to 0000h). Checks the memory: the program must
end below C800h (the bootstrap, where it is loaded from) and its variables
below the stack's floor (the stack is under EOS, at D390h).
"""
import os
import re
import sys

BLOCK = 1024
DDP_BLOCKS = 256
DSK_BLOCKS = 160
BOOTSTRAP = 0xC800
STACK_TOP = 0xD390
STACK_ROOM = 512


def symbols(path):
    out = {}
    for line in open(path):
        m = re.match(r"(\S+)\s+=\s+\$([0-9A-Fa-f]+)", line)
        if m:
            out[m.group(1)] = int(m.group(2), 16)
    return out


def main():
    d, r = sys.argv[1], sys.argv[2]
    ddp = open(os.path.join(d, "golf.ddp"), "rb").read()
    sym = symbols(os.path.join(d, "golf.map"))
    end, bss = sym["__DATA_END_tail"], sym["__BSS_END_tail"]
    errors = []
    if end > BOOTSTRAP:
        errors.append("the program ends at %04Xh, over the bootstrap (C800h)" % end)
    if bss > STACK_TOP - STACK_ROOM:
        errors.append("its variables end at %04Xh: %d bytes of stack, %d wanted" % (bss, STACK_TOP - bss, STACK_ROOM))
    blocks = 1 + end // BLOCK + 1
    if blocks > DSK_BLOCKS:
        errors.append("%d blocks: over a disk's %d" % (blocks, DSK_BLOCKS))
    if errors:
        for e in errors:
            print("mkimage.py: " + e, file=sys.stderr)
        sys.exit(1)
    img = bytearray(DDP_BLOCKS * BLOCK)
    img[0:min(len(ddp), blocks * BLOCK)] = ddp[:blocks * BLOCK]
    os.makedirs(r, exist_ok=True)
    open(os.path.join(r, "golf.ddp"), "wb").write(img)
    open(os.path.join(r, "golf.dsk"), "wb").write(img[:DSK_BLOCKS * BLOCK])
    print("adam: the program 0000-%04X, variables to %04X (%d bytes under the stack's top), %d blocks"
          % (end - 1, bss - 1, STACK_TOP - bss, blocks))


if __name__ == "__main__":
    main()
