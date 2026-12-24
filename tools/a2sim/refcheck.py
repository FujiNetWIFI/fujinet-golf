#!/usr/bin/env python3
"""refcheck.py -- the Apple II's picture against the server's, byte for byte.

    tools/a2sim/refcheck.py [OUTDIR] [hgr] [mono] [dhgr]

Builds the TEST=1 disk if it is not there (`make fixture-apple2`, then
`make apple2 TEST=1`), boots it in MAME (tools/a2sim/a2sim.py) once for each
of the fixture's scenes and each program (hi-res; hi-res with a one-colour
screen's fills; double hi-res), dumps the hi-res page when the scene is
whole (the auxiliary memory's half too, in double hi-res), and compares its
160 lines with src/apple2/test/<hgr or dhgr>/fixture.h.N.page (.mono.page):
the page bytes refview makes from the same scene with the same fills. Nothing that moves
is on the picture (ov_hide). Prints the bytes that differ: 0 is the gate.
Scene 1 is also run with the drive's script (16 + 1): it must end, and
leave the ball where the reference player does (fixture.h.end).
MACHINE= as a2sim's.
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
import a2sim  # noqa: E402

ROWS = 160
L_BALL = 5                              # src/apple2/view.c's layers
MODES = {
    # mode: the program's key at the loader, its map, the fixture's folder
    "hgr": ("H", "hgr", "hgr"),
    "mono": ("H", "hgr", "hgr"),
    "dhgr": ("D", "dhgr", "dhgr"),
}


def line(y):
    """where screen line y's forty bytes begin in a dump of $2000-$3FFF"""
    return ((y & 7) << 10) + ((y >> 3 & 7) << 7) + (y >> 6) * 40


def rows(dump):
    return b"".join(dump[line(y):line(y) + 40] for y in range(ROWS))


def run(mode, scene, out, script_too=False):
    key, prog, fix = MODES[mode]
    name = "%s-scene%d%s" % (mode, scene, "s" if script_too else "")
    mapfile = os.path.join(ROOT, "build/apple2-test/golf-%s.map" % prog)
    syms = a2sim.symbols(mapfile)
    d = os.path.join(out, name)
    os.makedirs(d, exist_ok=True)
    steps = ["wait 5"]
    if mode == "mono":                  # the other fills (as the title's C picks them)
        a = syms["_fill_mono"]
        steps += ["poke vw_fills %d" % (a & 255), "poke $%X %d" % (syms["_vw_fills"] + 1, a >> 8)]
    if not script_too:
        steps.append("poke ov_hide 1")
    steps += ["scene %d" % (scene + (16 if script_too else 0)),
              "until test_done %d 3000" % (2 if script_too else 1),
              "wait 20", "snap " + name, "peek test_done", "peek view_whole",
              "peek $%X 2" % (syms["_ov_x"] + 2 * L_BALL), "peek $%X 1" % (syms["_ov_y"] + L_BALL),
              "peek $%X 1" % (syms["_ov_h"] + L_BALL), "peek $%X 1" % (syms["_ov_on"] + L_BALL),
              "dump main.bin $2000 8192"]
    if mode == "dhgr":
        steps.append("auxdump aux.bin $2000 8192")
    scen = os.path.join(d, "scenario.txt")
    open(scen, "w").write("\n".join(steps) + "\n")
    env = dict(os.environ, KEYS=key)
    r = subprocess.run([sys.executable, os.path.join(HERE, "a2sim.py"),
                        os.path.join(ROOT, "r2r/apple2-test/golf.po"), mapfile, scen, d],
                       capture_output=True, text=True, timeout=900, env=env)
    log = r.stdout + r.stderr
    done = [l.split()[2] for l in log.splitlines() if l.startswith("PEEK test_done")]
    whole = [l.split()[2] for l in log.splitlines() if l.startswith("PEEK view_whole")]
    if "UNTIL timed out" in log or not done:
        print(log)
        return name, d, None
    v = [l.split()[2:-6] for l in log.splitlines() if l.startswith("PEEK $")]
    ball = None
    if len(v) == 4:                     # the ball: its left pixel, its foot's row, its rows
        ball = (int(v[0][1] + v[0][0], 16), int(v[1][0], 16) + int(v[2][0], 16) - 1, int(v[2][0], 16) * int(v[3][0], 16))
    return name, d, (done[0], whole[0] if whole else "?", ball)


def main():
    args = sys.argv[1:]
    modes = [a for a in args if a in MODES] or list(MODES)
    rest = [a for a in args if a not in MODES]
    out = os.path.abspath(rest[0] if rest else os.path.join(ROOT, "build/refcheck-apple2"))
    os.makedirs(out, exist_ok=True)
    if not os.path.exists(os.path.join(ROOT, "r2r/apple2-test/golf.po")):
        subprocess.check_call(["make", "-C", ROOT, "apple2", "TEST=1"])
    bad = 0
    for mode in modes:
        fix = os.path.join(ROOT, "src/apple2/test", MODES[mode][2], "fixture.h")
        for scene in (1, 2, 3, 4, 5):
            name, d, res = run(mode, scene, out)
            if res is None:
                print("%s: the scene never came whole" % name)
                bad += 1
                continue
            want = open("%s.%d.%spage" % (fix, scene, "mono." if mode == "mono" else ""), "rb").read()
            got = rows(open(os.path.join(d, "main.bin"), "rb").read())
            if mode == "dhgr":
                got = rows(open(os.path.join(d, "aux.bin"), "rb").read()) + got
            diff = [i for i in range(len(want)) if got[i] != want[i]]
            print("%s: %d of %d bytes differ (test_done %s, whole %s)" % (name, len(diff), len(want), res[0], res[1]))
            for i in diff[:6]:
                print("    row %d byte %d%s: %02x, the reference's %02x" % (
                    i // 40 % ROWS, i % 40, " (aux)" if mode == "dhgr" and i < ROWS * 40 else "", got[i], want[i]))
            bad += len(diff) + (res[0] != "01")
        name, d, res = run(mode, 1, out, script_too=True)
        x, y, size, n = (int(v) for v in open(fix + ".end").read().split())
        if not (res and res[0] == "02"):
            print("%s: the drive did NOT end: %r" % (name, res))
            bad += 1
        elif res[2] != (x, y, size):
            print("%s: the ball ends at %r (x, y, rows), the reference's at %r" % (name, res[2], (x, y, size)))
            bad += 1
        else:
            print("%s: the drive ended, the ball at %d, %d as the reference's (%d frames)" % (name, x, y, n))
    print("refcheck: %s" % ("ok" if not bad else "%d wrong" % bad))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
