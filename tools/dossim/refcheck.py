#!/usr/bin/env python3
"""refcheck.py -- the PC's picture against the server's, byte for byte.

    tools/dossim/refcheck.py [OUTDIR] [cga] [jr] [vga]

Wants the TEST=1 programs (`make fixture-msdos`, then `make msdos TEST=1`:
build/msdos-test). Boots each in MAME (tools/dossim/dossim.py, no FujiNet)
once for each of the fixture's scenes, dumps the screen's memory when the
scene is whole, and compares the picture's 168 lines with
src/msdos/test/fixture.h.N.cga, .jr or .vga: the screen bytes refview makes
of the same scene with the same fills (server/internal/ibmpc), first with
nothing that moves on the picture (ov_hide), then with the pin, the golfer
and the ball (.things), the golfer taken through his poses where he stands
(.pose at the top of the swing, .things again), with the swing gauge after it has been filled,
emptied and filled again (.bar), with the gauge off again (.things: what
was under it is back), and as our own shot, with the aim mark (.aim).
Prints the bytes that differ: 0 is the gate. Scene 1 is also run with the
drive's script (16 + 1): it must end, and leave the ball where the
reference player does (fixture.h.end).

  cga  GOLF.EXE on the IBM PC with CGA: B800, two banks of 8K
  jr   GOLFJR.EXE on the PCjr with 128K (MAME 0.263: ~/Workspace/mame/mamed,
       through a folder of links): its own page, 1800h there, four banks
  vga  GOLFVGA.EXE on the IBM PC with a VGA card: A000, a byte a pixel
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
B = os.path.join(ROOT, "build/msdos-test")
FIX = os.path.join(ROOT, "src/msdos/test/fixture.h")

TOP, ROWS = 8, 168
L_BALL = 5                      # src/msdos/view.c's layers
GAUGE = (30, 20)                # the gauge left on the picture: its rows, its mark (refview's pcTestGauge, pcTestMark)
VERS = {
    # the program, the screen's segment and bytes, a row's bytes, MAME's wants
    "cga": ("golf", "B800", 0x4000, 80, {}),
    "jr": ("golfjr", "1800", 0x8000, 160, {"DOSSIM_MACHINE": "ibmpcjr", "DOSSIM_RAMOPT": "-ramsize",
                                           "DOSSIM_RAM": "128K"}),
    "vga": ("golfvga", "A000", 0xFA00, 320, {"DOSSIM_MAMEARGS": "-isa1 vga"}),
}


def line(ver, y):
    """where screen line y begins in the dump"""
    if ver == "cga":
        return ((y & 1) << 13) + (y >> 1) * 80
    if ver == "jr":
        return ((y & 3) << 13) + (y >> 2) * 160
    return y * 320


def rows(ver, dump):
    n = VERS[ver][3]
    return b"".join(dump[line(ver, y):line(ver, y) + n] for y in range(TOP, TOP + ROWS))


def run(ver, scene, out, mode="pic"):
    """Boots the program once. mode "pic": scene's picture alone
    (screen.bin), then with what the game puts on it (things.bin), then the
    gauge filled, emptied and filled again to GAUGE with its mark
    (bar.bin), then the gauge off (things2.bin). "aim": the scene as our
    own shot, the aim mark on it (aim.bin). "drive": scene 1 and the
    drive's script."""
    prog, seg, size, _, env = VERS[ver]
    name = "%s-scene%d%s" % (ver, scene, {"pic": "", "aim": "a", "drive": "s"}[mode])
    d = os.path.join(out, name)
    os.makedirs(d, exist_ok=True)
    dump = "dump %%s %s %d" % (seg, size)
    steps = []
    if mode == "pic":
        steps += ["poke ov_hide 1", "test %d" % scene, "until test_done 0 1", "wait 20", dump % "screen.bin",
                  "poke ov_hide 0", "wait 10", dump % "things.bin",
                  "poke ov_pose 1", "wait 6", "poke ov_pose 2", "wait 6", dump % "pose.bin",
                  "poke ov_pose 3", "wait 6", "poke ov_pose 4", "wait 6", "poke ov_pose 0", "wait 6",
                  dump % "things1.bin",
                  "poke test_cur 246", "poke test_bar 61", "wait 10",        # 60 rows, the mark 10 under the line
                  "poke test_cur 128", "poke test_bar 96", "wait 10",        # into the overswing, no mark
                  "poke test_cur %d" % (GAUGE[1] & 255), "poke test_bar %d" % (GAUGE[0] + 1), "wait 10",
                  "snap " + name, dump % "bar.bin",
                  "poke test_bar 0", "wait 10", dump % "things2.bin"]
    elif mode == "aim":
        steps += ["test %d" % (scene + 32), "until test_done 0 1", "wait 20", "snap " + name, dump % "aim.bin"]
    else:
        steps += ["test %d" % (scene + 16), "until test_done 0 2", "wait 20", "snap " + name]
    steps += ["peek test_done 1", "peek view_whole 1",
              "peek ov_x %d" % (2 * L_BALL + 2), "peek ov_y %d" % (L_BALL + 1),
              "peek ov_h %d" % (L_BALL + 1), "peek ov_on %d" % (L_BALL + 1)]
    scen = os.path.join(d, "scenario.txt")
    open(scen, "w").write("\n".join(steps) + "\n")
    e = dict(os.environ, DOSSIM_NOFN="1", DOSSIM_PROG=prog.upper(), DOSSIM_SECONDS="400", **env)
    if ver == "jr":             # MAME 0.289's PCjr does not boot
        links = os.path.join(out, "mamed")
        os.makedirs(links, exist_ok=True)
        for n, to in (("mame", "mamed"), ("roms", "roms")):
            p = os.path.join(links, n)
            if not os.path.islink(p):
                os.symlink(os.path.expanduser("~/Workspace/mame/" + to), p)
        e["MAME"] = links
    r = subprocess.run([sys.executable, os.path.join(HERE, "dossim.py"), os.path.join(B, prog + ".exe"),
                        os.path.join(B, prog + ".map"), scen, d],
                       capture_output=True, text=True, timeout=1200, env=e)
    log = r.stdout + r.stderr
    open(os.path.join(d, "dossim.log"), "w").write(log)

    def peek(sym):
        for l in log.splitlines():
            if l.startswith("PEEK " + sym + " "):
                return [int(x, 16) for x in l.split("(")[0].split()[2:]]
        return None
    done, whole = peek("test_done"), peek("view_whole")
    if "TIMEOUT" in log or not done:
        print(log[-2000:])
        return name, d, None
    ball = None
    x, y, h, on = peek("ov_x"), peek("ov_y"), peek("ov_h"), peek("ov_on")
    if x and y and h and on:    # the ball: its left pixel, its foot's row, its rows
        ball = (x[2 * L_BALL] | x[2 * L_BALL + 1] << 8, y[L_BALL] + h[L_BALL] - 1, h[L_BALL] * on[L_BALL])
    return name, d, (done[0], whole[0] if whole else -1, ball)


def held(ver, d, dumped, ref, what):
    """a dump's picture rows against a reference file: the bytes that differ"""
    n = VERS[ver][3]
    want = open(ref, "rb").read()
    got = rows(ver, open(os.path.join(d, dumped), "rb").read())
    diff = [i for i in range(len(want)) if got[i] != want[i]]
    print("    %-28s %d of %d bytes differ" % (what + ":", len(diff), len(want)))
    for i in diff[:6]:
        print("        row %d byte %d: %02x, the reference's %02x" % (i // n, i % n, got[i], want[i]))
    return len(diff)


def main():
    args = sys.argv[1:]
    vers = [a for a in args if a in VERS] or list(VERS)
    rest = [a for a in args if a not in VERS]
    out = os.path.abspath(rest[0] if rest else os.path.join(ROOT, "build/refcheck-msdos"))
    os.makedirs(out, exist_ok=True)
    bad = 0
    for ver in vers:
        for scene in (1, 2, 3, 4, 5):
            ref = "%s.%d.%s" % (FIX, scene, ver)
            name, d, res = run(ver, scene, out)
            if res is None:
                print("%s: the scene never came whole" % name)
                bad += 1
                continue
            print("%s (test_done %d, whole %d)" % (name, res[0], res[1]))
            bad += res[0] != 1
            bad += held(ver, d, "screen.bin", ref, "the picture")
            bad += held(ver, d, "things.bin", ref + ".things", "with the things on it")
            bad += held(ver, d, "pose.bin", ref + ".pose", "the golfer at the top")
            bad += held(ver, d, "things1.bin", ref + ".things", "...through every pose and back")
            bad += held(ver, d, "bar.bin", ref + ".bar", "with the gauge")
            bad += held(ver, d, "things2.bin", ref + ".things", "the gauge off again")
            name, d, res = run(ver, scene, out, "aim")
            if res is None:
                print("%s: the scene never came whole" % name)
                bad += 1
                continue
            bad += held(ver, d, "aim.bin", ref + ".aim", "our shot: the aim mark")
        name, d, res = run(ver, 1, out, "drive")
        x, y, size, frames = (int(v) for v in open(FIX + ".end").read().split())
        if not (res and res[0] == 2):
            print("%s: the drive did NOT end: %r" % (name, res))
            bad += 1
        elif res[2] != (x, y, size):
            print("%s: the ball ends at %r (x, y, rows), the reference's at %r" % (name, res[2], (x, y, size)))
            bad += 1
        else:
            print("%s: the drive ended, the ball at %d, %d as the reference's (%d frames)" % (name, x, y, frames))
    print("refcheck: %s" % ("ok" if not bad else "%d wrong" % bad))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
