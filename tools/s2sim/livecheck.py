#!/usr/bin/env python3
"""livecheck.py -- a live run's pictures held to the reference: every pair of
NAME.scn (SCN, as it came over the link; NAME.len its length) and
NAME.ras (the background drawn) in FOLDER, saved by a scenario's

    save SCNLEN 2 NAME.len / save PLACED 1 NAME.sv / ssave SCN 3000 NAME.scn / rsave NAME.ras

is decoded by server/cmd/s2gen and compared dot for dot.

    tools/s2sim/livecheck.py FOLDER S2GEN
"""
import glob
import os
import subprocess
import sys


def main():
    folder, s2gen = sys.argv[1:3]
    bad = count = 0
    for name in sorted(glob.glob(os.path.join(folder, "*.scn"))):
        base = name[:-4]
        if open(base + ".sv", "rb").read() != open(name, "rb").read()[:1]:
            print("%s: the next scene was arriving: not compared" % os.path.basename(base))
            continue
        size = int.from_bytes(open(base + ".len", "rb").read(), "little")
        open(base + ".cut", "wb").write(open(name, "rb").read()[:size])
        subprocess.run([s2gen, "-ground", base + ".cut", "-o", base + ".want"], check=True)
        want, got = open(base + ".want", "rb").read(), open(base + ".ras", "rb").read()[:768]
        dots = sum(bin(one ^ two).count("1") for one, two in zip(want, got))
        count += 1
        bad += dots != 0
        print("%s: scene %d bytes, %d dots differ" % (os.path.basename(base), size, dots))
    print("%d pictures, %d wrong" % (count, bad))
    sys.exit(bool(bad) or not count)


if __name__ == "__main__":
    main()
