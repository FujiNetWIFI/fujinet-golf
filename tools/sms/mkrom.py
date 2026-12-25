#!/usr/bin/env python3
"""Make FujiNet Golf's Master System image: a Sega-mapper ROM for the FujiNet
SMS cartridge, from what z88dk linked (src/sms/map.asm has the memory).
FujiBarrage's tools/sms/mkrom.py.

usage: mkrom.py BUILD OUT.sms [BANK-FILE...]
       (BUILD/golf.sms as z88dk made it, golf.map, golf_ART.bin)

  banks 0-1   0000h-7FFFh, fixed: the program; the "FUJI" claim at 7FDCh
              (the cartridge keeps its mailbox on for a claimed image) and
              the SEGA header at 7FF0h, its checksum made again over it
  bank 2      slot 2's: the sprites' art
  banks 3-    the BANK-FILEs: the tune's (12K at most each: B000h-BFFFh is
              the mailbox)

The cartridge picks the mapper from the image's first 32K (its heuristic,
from fujinet-firmware pico/sms/firmware/src/smsmap.c): the image is refused
unless that says Sega. It also checks: the program under the claim, the
variables under the picture's lines, no constant store to slot 2's RAM.
"""
import os
import re
import sys

BANK = 0x4000
WIN = 0x3000
CLAIM = 0x7FDC
FENCE = (0x7FD8, 0x7FF0)
BSS_MAX = 0xD900                # view.asm's LINES, 1K; over them the stack, down from DFF0h
MIN_BANKS = 8                   # (128K at least: a power of two, a Sega-mapper image's size)


def symbols(name):
    out = {}
    for line in open(name):
        hit = re.match(r"(\S+)\s+=\s+\$([0-9A-Fa-f]+)", line)
        if hit:
            out[hit.group(1)] = int(hit.group(2), 16)
    return out


def mapper(img):
    """smsmap_heuristic: the mapper an unknown image gets."""
    num = dict.fromkeys(["0002", "8000", "a000", "ffff", "3ffe", "4000", "6000"], 0)
    keys = {0xFFFF: "ffff", 0x0002: "0002", 0x0003: "0002", 0x0004: "0002", 0x8000: "8000",
            0xA000: "a000", 0x3FFE: "3ffe", 0x4000: "4000", 0x6000: "6000"}
    pos = 0
    while pos < 0x8000:
        if img[pos] == 0x32:
            addr = img[pos + 1] | img[pos + 2] << 8
            if addr in keys:
                num[keys[addr]] += 1
                pos += 3
                continue
        pos += 1
    if len(img) > 0x10000 and (num["0002"] > num["ffff"] + 2 or (num["0002"] and not num["ffff"])):
        return "Zemina", num
    if num["8000"] > num["ffff"] + 2 or (num["8000"] and not num["ffff"]):
        return "Codemasters", num
    if num["a000"] > num["ffff"] + 2 or (num["a000"] and not num["ffff"]):
        return "Korean", num
    if num["3ffe"] > num["ffff"] + 2 or num["3ffe"]:
        return "4 PAK", num
    if num["4000"] and num["6000"] and num["8000"] and num["a000"]:
        return "Janggun", num
    return "Sega", num


def main():
    build, dest, files = sys.argv[1], sys.argv[2], sys.argv[3:]
    img = open(os.path.join(build, "golf.sms"), "rb").read()
    sym = symbols(os.path.join(build, "golf.map"))
    end = sym["__ROMABLE_END_tail"] + (sym["__DATA_END_tail"] - sym["__DATA_head"])
    bss = sym["__BSS_END_tail"]
    errors = []
    if end > FENCE[0]:
        errors.append("the program ends at %04Xh, past the claim's fence (%04Xh): %d bytes over"
                      % (end, FENCE[0], end - FENCE[0]))
    if bss > BSS_MAX:
        errors.append("the variables end at %04Xh: %d bytes into the picture's lines" % (bss, bss - BSS_MAX))
    if len(img) < 2 * BANK or img[0x7FF0:0x7FF8] != b"TMR SEGA":
        errors.append("z88dk's image has no SEGA header at 7FF0h")
    out = bytearray(img[:2 * BANK].ljust(2 * BANK, b"\xff"))
    out[CLAIM:CLAIM + 4] = b"\xff" * 4
    if any(val != 0xFF for val in out[FENCE[0]:FENCE[1]]):
        errors.append("7FD8h-7FEFh isn't free for the claim")
    sizes = []
    for name in [os.path.join(build, "golf_ART.bin")] + files:
        data = open(name, "rb").read()
        if len(data) > WIN:
            errors.append("%s is %d bytes: over the window's %d" % (name, len(data), WIN))
        out += data[:WIN].ljust(BANK, b"\xff")
        sizes.append("%s %d" % (os.path.basename(name), len(data)))
    while len(out) < MIN_BANKS * BANK:
        out += b"\xff" * BANK
    out[CLAIM:CLAIM + 4] = b"FUJI"
    total = sum(out[:0x7FF0]) & 0xFFFF
    out[0x7FFA] = total & 0xFF
    out[0x7FFB] = total >> 8
    kind, num = mapper(out)
    if kind != "Sega":
        errors.append("the cartridge would take it for a %s mapper (stores: %s)" %
                      (kind, ", ".join("%s %d" % pair for pair in num.items() if pair[1])))
    if num["8000"] or num["a000"]:
        errors.append("a constant store to 8000h or A000h (slot 2's RAM is written through pointers)")
    if errors:
        for err in errors:
            print("mkrom.py: " + err, file=sys.stderr)
        sys.exit(1)
    open(dest, "wb").write(out)
    print("sms: program 0000-%04X (%d free), variables C000-%04X (%d free); %s; %dK, Sega mapper" %
          (end - 1, FENCE[0] - end, bss - 1, BSS_MAX - bss, ", ".join(sizes), len(out) // 1024))


if __name__ == "__main__":
    main()
