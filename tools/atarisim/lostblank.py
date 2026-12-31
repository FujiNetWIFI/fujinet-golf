#!/usr/bin/env python3
"""lostblank.py -- a vertical blank that never reaches the program.

The picture's display interrupts are a chain of stubs that only the vertical
blank rewinds (src/atari/dsp.s). This boots the test disk (`make fixture;
make atari TEST=1`), shows a scene, and for one frame puts six bytes of its
own in the blank's vector (the OS's way out), so the interrupts go round
again with the chain where the last frame left it. The program must still be
running two seconds later. MACHINES as in dlicheck.py: "800 pal xl"."""
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
ROMS = os.environ.get("ROMS", os.path.join(ROOT, "_cache/roms"))
ARGS = {"800": ["-os", "osb.rom"], "pal": ["-pal", "-os", "osb.rom"], "xl": ["-xl", "-os", "xl.rom"]}


def symbols():
    text = open(os.path.join(ROOT, "build/atari-test/golf.map")).read()
    return {name: int(addr, 16) for name, addr in re.findall(r"(_\w+)\s+([0-9A-F]{6})", text)}


def run(machine, scene, lines):
    args = [os.path.join(ROMS, a) if a.endswith(".rom") else a for a in ARGS[machine]]
    syms = symbols()
    with tempfile.TemporaryDirectory() as out:
        path = os.path.join(out, "script.txt")
        head = ["wait 400", "poke %x %x" % (syms["_test_scene"], scene),
                "until %x 1 2000" % syms["_test_done"], "wait 60"]
        open(path, "w").write("\n".join(head + lines) + "\n")
        done = subprocess.run([os.path.join(HERE, "asim")] + args +
                              [os.path.join(ROOT, "r2r/atari-test/golf.atr"), path, out],
                              capture_output=True, text=True, timeout=60)
    return re.findall(r"^[0-9a-f]{4}: (.*)$", done.stdout, re.M)


def main():
    syms, bad = symbols(), 0
    for machine in os.environ.get("MACHINES", "800 pal xl").split():
        for scene in (1, 2, 3, 4):
            low, high = run(machine, scene, ["peek 0222 2"])[0].split()
            lines = ["poke %x %x" % (0x600 + n, code) for n, code in enumerate(bytes.fromhex("68a868aa6840"))]
            for _ in range(3):
                lines += ["poke 0222 0", "poke 0223 6", "wait 1",
                          "poke 0222 " + low, "poke 0223 " + high, "wait 20"]
            lines += ["wait 60", "peek %x 2" % syms["_frame_count"], "wait 60",
                      "peek %x 2" % syms["_frame_count"]]
            first, last = (int.from_bytes(bytes.fromhex(got), "little") for got in run(machine, scene, lines))
            alive = 50 <= last - first <= 90
            bad += not alive
            print("%-4s scene %d: %d ticks in 60 frames: %s" % (machine, scene, last - first,
                                                               "runs on" if alive else "STOPPED"))
    return bad != 0


sys.exit(main())
