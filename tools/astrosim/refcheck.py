#!/usr/bin/env python3
"""refcheck.py [OUTDIR] -- hold the Astrocade client's picture to the
server's, offline: each of the fixture's scenes (build/astrocade-test/fixture.inc,
from `astrogen -fixture`) is fed through the client's decoder in MAME (the
test page's scenes 1 to 5), and then

  the screen's memory    against fixture.N.mem,
  the bands' table       against fixture.N.tab (the first band's nine
                         bytes, then the rest),
  MAME's frame           against fixture.N.ref (cmpframe.py),

must each be the same to the byte and the pixel (REFCHECK_BUILD and
REFCHECK_IMAGE: another build's objects and image, tools/astro/timing.sh); and again with the things
on the picture as the game places them (fixture.N.things.*) and with the
gauge up (fixture.N.gauge.*: the pixels the server marks as not held to
one colour while it is up are left out). Needs the TEST image built
(TEST=1 src/astrocade/build.sh: make astrocade TEST=1). Exits 1 if anything differs.
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..", "..")
BUILD = os.environ.get("REFCHECK_BUILD") or os.path.join(ROOT, "build", "astrocade-test")
IMAGE = os.environ.get("REFCHECK_IMAGE") or os.path.join(ROOT, "r2r", "astrocade-test", "golf.bin")
SCREEN, TABLE = 2800, 169


def peeks(text):
    out = []
    for line in text.splitlines():
        if line.startswith("PEEK "):
            out.append(bytes.fromhex(line.split(":", 1)[1].replace(" ", "")))
    return out


def differ(name, got, want):
    if got == want:
        return 0
    num = sum(1 for one, two in zip(got, want) if one != two) + abs(len(got) - len(want))
    first = next((at for at, (one, two) in enumerate(zip(got, want)) if one != two), min(len(got), len(want)))
    print("%s: %d bytes differ (the first at %d)" % (name, num, first))
    return num


CASES = (("", 0, "the picture"), (".things", 1, "the things on it"), (".gauge", 2, "the gauge up"),
         (".things", 3, "the gauge up, fuller, and down"), (".gauge", 4, "the gauge emptier"))


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "build", "astro-refcheck")
    bad, scene, runs = 0, 1, 0
    while os.path.exists(os.path.join(BUILD, "fixture.%d.mem" % scene)):
        for ext, arg, what in CASES:
            name = "scene %d, %s" % (scene, what)
            base = os.path.join(BUILD, "fixture.%d%s" % (scene, ext))
            if not os.path.exists(base + ".mem"):
                continue
            runs += 1
            work = os.path.join(outdir, "scene%d.%d" % (scene, arg))
            os.makedirs(work, exist_ok=True)
            steps = "test %d %d\nuntil TESTHK+3 99 2400\nwait 4\npeek SCR %d\npeek TOPBLK %d\nsnap picture\n" % (scene, arg, SCREEN, TABLE)
            run = subprocess.run([sys.executable, os.path.join(HERE, "astrosim.py"), "-", work, IMAGE],
                                 input=steps, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                                 env=dict(os.environ, ASTROSIM_LST=os.path.join(BUILD, "golf.lst")))
            got = peeks(run.stdout)
            if len(got) != 2 or "timeout" in run.stdout:
                print("%s: the client did not finish it" % name)
                print(run.stdout[-600:])
                bad += 1
                continue
            mem = open(base + ".mem", "rb").read()
            here = differ(name + ": the screen", got[0], mem)
            tabs = base + ".tab" if os.path.exists(base + ".tab") else os.path.join(BUILD, "fixture.%d.tab" % scene)
            if True:
                tab = open(tabs, "rb").read()
                here += differ(name + ": the bands' table", got[1][:len(tab)], tab)
            frame = subprocess.run([sys.executable, os.path.join(HERE, "cmpframe.py"), os.path.join(work, "picture.png"),
                                    base + ".ref", name + ": MAME's frame"], stdout=subprocess.PIPE, text=True)
            print(frame.stdout.strip())
            here += frame.returncode
            bad += here
        scene += 1
    if bad:
        print("refcheck: differences")
        sys.exit(1)
    print("refcheck: %d scenes, %d runs, nothing differs" % (scene - 1, runs))


if __name__ == "__main__":
    main()
