#!/usr/bin/env python3
"""refcheck.py -- the Challenger 1P client's screen against the server's
model of it (server/internal/osi, what refview draws), on the FujiNet Go OSI
desktop's core (tools/osirig/rig.sh's runner).

usage: tools/osirig/refcheck.py OUTDIR

Builds the TEST=1 disk and boots it four times at once (each layout, with
the 630's colour and without). Each run goes through the fixture's four
scenes (two views, a putt, the map) and dumps what the client keeps of the
picture, then the screen's own characters and colours with what stands on
it: the golfer in his five poses, the aim mark, the swing gauge, and the
picture again once the gauge is gone. Every cell of the picture is held to
refview's. Exits non-zero if any differs.
"""
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.abspath(os.path.join(HERE, "..", ".."))
SHAPES = {24: (24, 19, 0x85, 32), 48: (48, 9, 0x8B, 64)}    # columns, the picture's rows, first cell, stride
VIEWS = (1, 2)
GAUGE, MARK = 61, -7            # refview's osiTestGauge, osiTestMark


def steps_for(outdir):
    """the scenario: every dump's name is SCENE.WHAT"""
    out = []
    names = []

    def dump(name):
        names.append(name)
        out.append("save D000 800 %s/%s.scr" % (outdir, name))

    out.append("waitmem @_test_ready@ FF 01 120")
    for scene in (1, 2, 3, 4):
        out += ["poke @_test_scene@ %02X" % scene, "waitmem @_test_done@ FF 01 60", "sleep 0.3"]
        out.append("save @_pic_g@ 1C8 %s/%d.picg" % (outdir, scene))
        out.append("save @_pic_h@ 1C8 %s/%d.pich" % (outdir, scene))
        dump("%d.pose0" % scene)
        if scene in VIEWS:
            for pose in (1, 2, 3, 4, 0):
                out += ["poke @_test_pose@ %02X" % (pose + 1), "sleep 0.2"]
                if pose:
                    dump("%d.pose%d" % (scene, pose))
        out += ["poke @_test_cur@ %02X" % (MARK & 0xFF), "poke @_test_bar@ %02X" % (GAUGE + 1), "sleep 0.2"]
        dump("%d.bar" % scene)
        out += ["poke @_test_bar@ 00", "sleep 0.2"]
        dump("%d.pose0.after" % scene)
        out += ["poke @_test_scene@ 00", "waitmem @_test_done@ FF 00 20"]
        if scene != 4:
            out += ["poke @_test_scene@ %02X" % (scene | 32), "waitmem @_test_done@ FF 01 60", "sleep 0.3"]
            dump("%d.aim" % scene)
            out += ["shot @/%d.ppm" % scene, "poke @_test_scene@ 00", "waitmem @_test_done@ FF 00 20"]
    out.append("pass")
    return "\n".join(out) + "\n", names


def one(outdir, layout, color):
    kind = "color" if color else "mono"
    run = os.path.join(outdir, "%d-%s" % (layout, kind))
    os.makedirs(run, exist_ok=True)
    keep = os.path.join(outdir, "dumps-%d-%s" % (layout, kind))
    os.makedirs(keep, exist_ok=True)
    steps, names = steps_for(keep)
    path = os.path.join(outdir, "steps-%d-%s" % (layout, kind))
    open(path, "w").write(steps)
    env = dict(os.environ, TEST="1", DEVSET="none", DISK=os.path.join(TOP, "r2r/osic1p-test/golf-test.65d"),
               PREFS=str((layout == 48) + 2 * color), TMO="200")
    res = subprocess.run([os.path.join(HERE, "rig.sh"), path, run], env=env, capture_output=True, text=True)
    if "PASS" not in res.stdout:
        return ["%d %s: the run failed:\n%s%s" % (layout, kind, res.stdout[-1500:], res.stderr[-500:])], 0
    cols, rows, first, stride = SHAPES[layout]
    size = cols * rows
    fix = os.path.join(TOP, "build/osic1p-test/%d/fix/fixture.h" % layout)
    bad, held = [], 0

    def hold(name, got, ref):
        nonlocal held
        want = open("%s.%s.%s.%s" % (fix, name[0], kind, ref), "rb").read()
        off = [idx for idx in range(size) if got[0][idx] != want[idx] or got[1][idx] & 15 != want[size + idx]]
        held += size
        if off:
            idx = off[0]
            bad.append("%d %s %s: %d cells differ, first row %d col %d: %02X/%X, not %02X/%X" % (
                layout, kind, name, len(off), idx // cols, idx % cols, got[0][idx], got[1][idx] & 15, want[idx], want[size + idx]))

    for scene in "1234":
        hold(scene + ".pic", (open("%s/%s.picg" % (keep, scene), "rb").read(),
                              open("%s/%s.pich" % (keep, scene), "rb").read()), "pic")
    for name in names:
        raw = open("%s/%s.scr" % (keep, name), "rb").read()
        chars, hues = [], []
        for row in range(rows):
            base = first + (row + 1) * stride
            chars += raw[base:base + cols]
            hues += raw[0x400 + base:0x400 + base + cols]
        hold(name, (chars, hues), name.split(".")[1])
    return bad, held


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    outdir = os.path.abspath(sys.argv[1])
    os.makedirs(outdir, exist_ok=True)
    subprocess.run([os.path.join(TOP, "tools/osi/build.sh"), "golf-test"], env=dict(os.environ, TEST="1"), check=True,
                   stdout=subprocess.DEVNULL)
    jobs = [(layout, color) for layout in (24, 48) for color in (1, 0)]
    with ThreadPoolExecutor(4) as pool:
        results = list(pool.map(lambda job: one(outdir, *job), jobs))
    bad = [line for lines, _held in results for line in lines]
    print("\n".join(bad))
    held = sum(count for _lines, count in results)
    print("%d cells held to the model in %d runs, %d dumps with a difference" % (held, len(jobs), len(bad)))
    sys.exit(1 if bad or not held else 0)


if __name__ == "__main__":
    main()
