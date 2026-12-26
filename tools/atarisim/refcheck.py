#!/usr/bin/env python3
"""refcheck.py -- the Atari's picture against the server's, pixel for pixel.

    tools/atarisim/refcheck.py [OUTDIR]

Builds the TEST=1 disk if it is not there (`make fixture` first, then `make
atari TEST=1`), boots it in asim once for each of the fixture's scenes,
snapshots the Atari's memory when the scene is whole, and compares the
picture's two bits a pixel with src/test/fixture.h.N.slots (what refview
says a client's ink slots are). Prints the pixels that differ: 0 is the
gate. Scene 1 is also run with the drive's script (16 + 1): it must end.
PAL=1 runs it all on a PAL machine. A52=1: the 5200's TEST cartridge (`make
atari5200 TEST=1`) on asim's 5200, with the BIOS in ROMS (_cache/roms: `make
-C tools/atarisim roms`).
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
A52 = bool(os.environ.get("A52"))
PICT, W, H = (0x1010 if A52 else 0xA010), 160, 136
IMAGE = "r2r/atari5200-test/golf.a52" if A52 else "r2r/atari-test/golf.atr"
MAP = "build/a52-test/golf.map" if A52 else "build/atari-test/golf.map"
ROMS = os.environ.get("ROMS", os.path.join(ROOT, "_cache/roms"))


def symbols(mapfile):
    text = open(mapfile).read()
    part = text.split("Exports list by name:")[1].split("Exports list by value:")[0]
    return {n: int(a, 16) for n, a in re.findall(r"(\S+)\s+([0-9A-F]{6})\s+\S+", part)}


def run(scene, out, syms, script_too=False):
    name = "scene%d%s" % (scene, "s" if script_too else "")
    lines = ["wait 150",
             "poke %x %x" % (syms["_test_scene"], scene + (16 if script_too else 0)),
             "until %x %x 3000" % (syms["_test_done"], 2 if script_too else 1),
             "wait 30",
             "shot " + name,
             "peek %x 1" % syms["_test_done"],
             "peek %x 1" % syms["_view_whole"]]
    path = os.path.join(out, name + ".txt")
    open(path, "w").write("\n".join(lines) + "\n")
    pal = ["-5200", os.path.join(ROMS, "5200.rom")] if A52 else ["-pal"] if os.environ.get("PAL") else []
    r = subprocess.run([os.path.join(HERE, "asim")] + pal + [os.path.join(ROOT, IMAGE), path, out],
                       capture_output=True, text=True, timeout=300)
    log = r.stdout + r.stderr
    if "CRASH" in log:
        print(log)
        sys.exit("%s: the Atari crashed" % name)
    done = re.findall(r"^[0-9a-f]{4}: ([0-9a-f]{2})$", log, re.M)
    return name, done


def main():
    out = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "build/refcheck"))
    os.makedirs(out, exist_ok=True)
    if not os.path.exists(os.path.join(ROOT, IMAGE)):
        subprocess.check_call(["make", "-C", ROOT, "atari5200" if A52 else "atari", "TEST=1"])
    syms = symbols(os.path.join(ROOT, MAP))
    bad = 0
    for scene in (1, 2, 3, 4):
        name, done = run(scene, out, syms)
        mem = open(os.path.join(out, name + ".mem"), "rb").read()
        want = open(os.path.join(ROOT, "src/test/fixture.h.%d.slots" % scene), "rb").read()
        diff, first = 0, None
        for y in range(H):
            for x in range(W):
                got = (mem[PICT + y * 40 + x // 4] >> (6 - 2 * (x & 3))) & 3
                if got != want[y * W + x]:
                    diff += 1
                    first = first or (x, y, got, want[y * W + x])
        whole = done[-1] if done else "?"
        print("scene %d: %d pixels differ%s (whole: %s)" % (scene, diff, " (first at %d,%d: %d, should be %d)" % first if first else "", whole))
        bad += diff + (whole != "01")
    name, done = run(1, out, syms, True)
    ended = done and done[0] == "02"
    print("scene 1 with the drive: the script %s" % ("ended" if ended else "did NOT end"))
    sys.exit(1 if bad or not ended else 0)


if __name__ == "__main__":
    main()
