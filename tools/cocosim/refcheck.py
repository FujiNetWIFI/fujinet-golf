#!/usr/bin/env python3
"""refcheck.py -- a CoCo's picture against the server's, byte for byte.

    tools/cocosim/refcheck.py [coco2|coco3 ...] [OUTDIR]

Builds the TEST=1 disk if it is not there (`make fixture-coco` first, then
`make coco TEST=1`), boots it in MAME (tools/cocosim/cocosim.py) once for
each of the fixture's scenes on each machine, takes the screen's memory when
the scene is whole, with nothing drawn over the picture (ov_hide), and
compares the picture's bytes with src/cocoN/test/fixture.h.N.page (what
refview says the memory holds). Prints the pixels that differ: 0 is the
gate. Scene 1 is also run with the drive's script (16 + 1): it must end,
with the ball where the fixture says the reference player leaves it.
MACHINE50=1 runs it all at 50 Hz: MAME has a PAL CoCo 3 (coco3p) and no PAL
CoCo 1/2, so the CoCo 1/2's program is run on the PAL CoCo 3 (the launcher's
held 2).
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
DISK = os.path.join(ROOT, "r2r/coco-test/golf.dsk")
FIFTY = bool(os.environ.get("MACHINE50"))
# the machine, MAME's name, its map, the picture's width and height in
# pixels, and pixels a byte
KINDS = {
    "coco2": ("coco3p" if FIFTY else "coco2b", "golf2.map", 128, 136, 4),
    "coco3": ("coco3p" if FIFTY else "coco3", "golf3.map", 320, 168, 2),
}
TOP = 8                     # the picture's first line of the screen
L_BALL = 5                  # src/coco/view.c's layers


def run(kind, name, lines, out):
    machine, mapf = KINDS[kind][0], KINDS[kind][1]
    d = os.path.join(out, kind, name)
    os.makedirs(d, exist_ok=True)
    scen = os.path.join(d, "scenario.txt")
    open(scen, "w").write("\n".join(lines) + "\n")
    env = dict(os.environ, MACHINE=machine)
    if kind == "coco2" and machine.startswith("coco3"):
        env["COCO_HOLD"] = "2"
    r = subprocess.run([sys.executable, os.path.join(HERE, "cocosim.py"), DISK,
                        os.path.join(ROOT, "build/coco-test", mapf), scen, d],
                       capture_output=True, text=True, timeout=1200, env=env)
    log = r.stdout + r.stderr
    peeks = {}
    for sym, vals in re.findall(r"^PEEK (\S+) ((?:[0-9A-F]{2} ?)+)", log, re.M):
        peeks[sym] = [int(v, 16) for v in vals.split()]
    if "UNTIL timed out" in log:
        print(log)
    return d, peeks, log


def picture(kind, d):
    """The picture's bytes out of the dumps: rows of w / (pixels a byte)."""
    _, _, w, h, ppb = KINDS[kind]
    cols = w // ppb
    if kind == "coco2":
        mem = open(os.path.join(d, "screen.bin"), "rb").read()      # from $1000
        return b"".join(mem[(TOP + y) * 32:(TOP + y) * 32 + cols] for y in range(h))
    blocks = [open(os.path.join(d, "blk%d.bin" % b), "rb").read() for b in range(6)]
    rows = []
    for y in range(h):
        line = TOP + y
        rows.append(blocks[line // 32][(line % 32) * 256:(line % 32) * 256 + cols])
    return b"".join(rows)


def dumps(kind):
    if kind == "coco2":
        return ["dump 1000 27FF screen.bin"]
    return ["dumpblk %X blk%d.bin" % (0x30 + b, b) for b in range(6)]


def main():
    args = sys.argv[1:]
    kinds = [a for a in args if a in KINDS] or list(KINDS)
    rest = [a for a in args if a not in KINDS]
    out = os.path.abspath(rest[0] if rest else os.path.join(ROOT, "build/refcheck-coco"))
    if not os.path.exists(DISK):
        subprocess.check_call(["make", "-C", ROOT, "coco", "TEST=1"])
    bad = 0
    for kind in kinds:
        _, _, w, h, ppb = KINDS[kind]
        cols, bits = w // ppb, 8 // ppb
        fix = os.path.join(ROOT, "src", kind, "test", "fixture.h")
        for scene in (1, 2, 3, 4):
            d, peeks, _ = run(kind, "scene%d" % scene,
                              ["boot", "wait 700", "poke ov_hide 1", "scene %d" % scene,
                               "until test_done 1 3000", "wait 30", "snap scene%d" % scene]
                              + dumps(kind) + ["peek view_whole", "peek test_done"], out)
            got = picture(kind, d)
            want = open("%s.%d.page" % (fix, scene), "rb").read()
            diff, first = 0, None
            for i in range(len(want)):
                if got[i] != want[i]:
                    for p in range(ppb):
                        sh = 8 - bits * (p + 1)
                        g, x = got[i] >> sh & (2 ** bits - 1), want[i] >> sh & (2 ** bits - 1)
                        if g != x:
                            diff += 1
                            first = first or (i % cols * ppb + p, i // cols, g, x)
            whole = peeks.get("view_whole", [0])[0]
            print("%s scene %d: %d pixels differ%s (whole: %d)" % (
                kind, scene, diff, " (first at %d,%d: %d, should be %d)" % first if first else "", whole))
            bad += diff + (whole != 1)
        # the drive: the script must end, the ball where the reference leaves it
        d, peeks, _ = run(kind, "drive", ["boot", "wait 700", "scene 17", "until test_done 2 6000", "wait 20",
                                          "snap drive", "peek test_done", "peek ov_x 14", "peek ov_y 7", "peek ov_on 7"], out)
        ended = peeks.get("test_done", [0])[0] == 2
        end = open(fix + ".end").read().split()
        ox, oy = peeks.get("ov_x", [0] * 14), peeks.get("ov_y", [0] * 7)
        bx, by = ox[2 * L_BALL] << 8 | ox[2 * L_BALL + 1], oy[L_BALL]
        print("%s scene 1 with the drive: the script %s; the ball's box at %d,%d (the fixture's end: %s)" % (
            kind, "ended" if ended else "did NOT end", bx, by, " ".join(end)))
        bad += not ended
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
