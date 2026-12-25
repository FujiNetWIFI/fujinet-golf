#!/usr/bin/env python3
"""mktap.py -- FujiNet Golf's ZX Spectrum tape:

  1. a BASIC loader, 10 CLEAR VAL "start-1": LOAD ""CODE: RANDOMIZE USR VAL "start"
  2. the program: GOLF.bin, from its start

    mktap.py GOLF.bin GOLF.map OUT.tap [--start 0x6000] [--top 0xE800] [--name GOLF]

It says how much memory the program and its variables take, and fails if
they reach TOP, where the picture is kept (tools/zx/build.mk).
"""
import argparse
import re
import sys


def block(flag, data):
    body = bytes([flag]) + data
    check = 0
    for byte in body:
        check ^= byte
    return len(body + bytes([check])).to_bytes(2, "little") + body + bytes([check])


def header(kind, name, length, param1, param2):
    return bytes([kind]) + name.ljust(10)[:10].encode() + length.to_bytes(2, "little") \
        + param1.to_bytes(2, "little") + param2.to_bytes(2, "little")


def loader(start):
    """The BASIC line. VAL "..." needs no number's hidden five bytes."""
    clear, load, code, rand, usr, val = 0xFD, 0xEF, 0xAF, 0xF9, 0xC0, 0xB0
    line = bytes([clear, val]) + b'"%d"' % (start - 1) + b":" + bytes([load]) + b'""' + bytes([code]) \
        + b":" + bytes([rand, usr, val]) + b'"%d"' % start + b"\r"
    return (10).to_bytes(2, "big") + len(line).to_bytes(2, "little") + line


def main():
    args = argparse.ArgumentParser()
    args.add_argument("bin")
    args.add_argument("map")
    args.add_argument("out")
    args.add_argument("--start", type=lambda text: int(text, 0), default=0x6000)
    args.add_argument("--top", type=lambda text: int(text, 0), default=0xE800)
    args.add_argument("--name", default="GOLF")
    args = args.parse_args()
    with open(args.bin, "rb") as file:
        program = file.read()
    with open(args.map) as file:
        found = dict(re.findall(r"^(\S+)\s+= \$([0-9A-F]+) ;", file.read(), re.M))
    end = int(found["__BSS_END_tail"], 16)
    print("mktap: %d bytes on the tape, %04X-%04X; variables to %04X: %d of %d free"
          % (len(program), args.start, args.start + len(program), end, args.top - end, args.top - args.start))
    if end > args.top or args.start + len(program) > args.top:
        sys.exit("mktap.py: the program and its variables run into the picture (%04X)" % args.top)
    basic = loader(args.start)
    with open(args.out, "wb") as file:
        file.write(block(0, header(0, args.name, len(basic), 10, len(basic))) + block(0xFF, basic))
        file.write(block(0, header(3, args.name, len(program), args.start, 32768)) + block(0xFF, program))


main()
