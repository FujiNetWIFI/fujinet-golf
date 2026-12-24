#!/usr/bin/env python3
"""refcheck.py -- hold the H89's screen and its terminal's line to the server's.

usage: refcheck.py [OUTDIR]                 the gate (a TEST=1 build)
       refcheck.py --read PICTURE.png       print the characters a picture of
                                            the H19's screen shows

The gate runs r2r/h89-cpm-test/golf.h8d (make fixture-h89 && make h89-cpm
TEST=1) in tools/h89sim and, for each of the fixture's scenes shown one
after another (h89_show, src/h89/view.c), compares

  - the H19's picture, dot for dot, with the screen the server made for
    that scene (src/h89/test/fixture.h.N.cells: 25 rows of 80 cells, drawn
    here with the terminal's own character ROM), and
  - the bytes the client sent the terminal for it with the server's count
    (fixture.h.cost: the first scene on a screen just wiped, each other over
    the one before).

Then the game's own path (test_scene: the scene, and what stands on it once
it is whole) against fixture.h.N.things; the same as our shot, the aim mark
on it (fixture.h.N.aim); the swing gauge at the levels and marks of
fixture.h.gauge, each against fixture.h.gauge.K.cells; and the fixture's
drive played over the first scene, which must end with the ball where the
reference's player leaves it (fixture.h.end). 0 dots and 0 bytes of
difference is the gate.

A cell is the code sent with the terminal in graphics mode, and 80h for
reverse video; the terminal keeps 5Eh as its ROM's character 127, 5Fh as
31, 60h-7Eh as 0-30 (server/internal/h19's Symbol). 7Fh is the text's ^.
The ROM is the H19's 444-29 ($H19_FONT, or where FujiNet Go H89 Desktop
keeps its ROMs).
"""
import os
import subprocess
import sys

HERE = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
ROM = os.environ.get("H19_FONT", os.path.expanduser("~/.local/share/fujinet-go-h89/roms/2716_444-29_h19font.u420"))
COLS, ROWS = 80, 25


def symbol(cell):
    code = cell & 0x7F
    if code == 0x5E:
        code = 127
    elif code == 0x5F:
        code = 31
    elif 0x60 <= code < 0x7F:
        code -= 0x60
    elif code == 0x7F:
        code = 0x5E
    return code | (cell & 0x80)


def glyph(rom, cell):
    """The ten rows of eight dots a cell shows."""
    sym = symbol(cell)
    rows = rom[(sym & 0x7F) * 16:(sym & 0x7F) * 16 + 10]
    return bytes(row ^ 0xFF for row in rows) if sym & 0x80 else bytes(rows)


def dots(png):
    """A picture of the screen (640 by 500: a dot is one pixel by two) as,
    for each cell, its ten rows of eight dots."""
    from PIL import Image
    img = Image.open(png).convert("L")
    if img.size != (COLS * 8, ROWS * 20):
        sys.exit("refcheck: %s is %dx%d, not the H19's 640x500" % (png, img.size[0], img.size[1]))
    pixels = img.load()
    out = []
    for row in range(ROWS):
        line = []
        for col in range(COLS):
            cell = bytearray(10)
            for ypos in range(10):
                bits = 0
                for xpos in range(8):
                    if pixels[col * 8 + xpos, (row * 10 + ypos) * 2] > 96:
                        bits |= 0x80 >> xpos
                cell[ypos] = bits
            line.append(bytes(cell))
        out.append(line)
    return out


def read(png):
    """The characters a picture shows: each cell matched to the ROM (an
    upper-case letter for itself, `#` for a block, `?` for what is none)."""
    rom = open(ROM, "rb").read()
    table = {}
    for cell in list(range(0x20, 0x80)) + [shown | 0x80 for shown in range(0x20, 0x80)]:
        table.setdefault(glyph(rom, cell), cell)
    for line in dots(png):
        text = ""
        for cell in line:
            code = table.get(cell)
            if code is None:
                text += "?"
            elif code == 0xA0:
                text += "#"
            elif code & 0x80:
                text += chr(code & 0x7F).lower() if chr(code & 0x7F).isupper() else "%"
            else:
                text += chr(code) if code < 0x5E else "~"
        print(text.rstrip())


WHOLE = (0, ROWS, 0, COLS)
PICTURE = (1, 22, 16, 64)               # the picture's cells: first row, rows, first column, columns
GAUGE = (1, 22, 13, 3)                  # the swing gauge's


def compare(png, cells, what, part=WHOLE):
    """Dots that differ between a picture and a reference screen, over a
    part of it."""
    rom = open(ROM, "rb").read()
    ref = open(cells, "rb").read()
    if len(ref) != COLS * ROWS:
        sys.exit("refcheck: %s is %d bytes" % (cells, len(ref)))
    got = dots(png)
    bad, shown = 0, 0
    for row in range(part[0], part[0] + part[1]):
        for col in range(part[2], part[2] + part[3]):
            want = glyph(rom, ref[row * COLS + col])
            if got[row][col] != want:
                wrong = sum(bin(first ^ second).count("1") for first, second in zip(got[row][col], want))
                bad += wrong
                if shown < 8:
                    shown += 1
                    print("  %s: row %d column %d is not cell %02X (%d dots)" % (what, row, col, ref[row * COLS + col], wrong))
    return bad


def play(out, name, steps):
    """Run a scenario; what it peeked (a name: its bytes) and the bytes it
    counted to the terminal (a mark: its count)."""
    disk = os.path.join(HERE, "r2r/h89-cpm-test/golf.h8d")
    mapf = os.path.join(HERE, "r2r/h89-cpm-test/golf.map")
    scen = os.path.join(out, name + ".txt")
    open(scen, "w").write("\n".join(steps) + "\n")
    run = subprocess.run([sys.executable, os.path.join(HERE, "tools/h89sim/h89sim.py"), disk, mapf, scen, out],
                         capture_output=True, text=True)
    open(os.path.join(out, name + ".log"), "w").write(run.stdout + run.stderr)
    peeks, sent = {}, {}
    for line in run.stderr.splitlines():
        words = line.split()
        if len(words) == 3 and words[0] == "TX":
            sent[words[1]] = int(words[2])
        elif len(words) >= 3 and words[0] == "PEEK":
            peeks[words[1]] = [int(octet, 16) for octet in words[2:]]
    return peeks, sent


def gate(out):
    fix = os.path.join(HERE, "src/h89/test/fixture.h")
    costs = [int(layer) for layer in open(fix + ".cost").read().split()]
    os.makedirs(out, exist_ok=True)
    steps = ["start", "wait 120", "tx boot"]
    for num in range(1, len(costs) + 1):
        steps += ["poke h89_show %d" % num, "until h89_shown %d 3000" % num, "idle", "snap s%d" % num, "tx s%d" % num]
    _, sent = play(out, "scenes", steps)
    fails = 0
    for num, cost in enumerate(costs, 1):
        png = os.path.join(out, "s%d.png" % num)
        if not os.path.exists(png):
            print("scene %d: no picture (see %s/scenes.log)" % (num, out))
            fails += 1
            continue
        bad = compare(png, "%s.%d.cells" % (fix, num), "scene %d" % num)
        got = sent.get("s%d" % num, -1)
        print("scene %d: %d dots differ; %d bytes to the terminal, the server counts %d" % (num, bad, got, cost))
        fails += (bad != 0) + (got != cost)
    # the game's own path: a scene, then what the game stands on it; and the
    # same as our shot (+32), the aim mark on it
    # (the words round the picture are the game's: only the picture's cells are held)
    for num in range(1, len(costs) + 1):
        for add, ext, what in ((0, "things", "with its things"), (32, "aim", "as our shot")):
            snap = "%s%d" % (ext[0], num)
            play(out, snap, ["start", "wait 120", "poke test_scene %d" % (num + add), "until test_done 1 3000",
                             "wait 30", "idle", "snap " + snap])
            png = os.path.join(out, snap + ".png")
            if not os.path.exists(png):
                print("scene %d %s: no picture" % (num, what))
                fails += 1
                continue
            bad = compare(png, "%s.%d.%s" % (fix, num, ext), "scene %d %s" % (num, what), PICTURE)
            print("scene %d %s: %d dots differ" % (num, what, bad))
            fails += bad != 0
    # the swing gauge, over the first scene: each level and mark of the fixture's
    cases = [line.split() for line in open(fix + ".gauge").read().splitlines()]
    steps = ["start", "wait 120", "poke test_scene 1", "until test_done 1 3000", "wait 30"]
    for num, (level, cursor) in enumerate(cases, 1):
        steps += ["poke test_cur %s" % cursor, "poke test_bar %s" % level, "wait 10", "idle", "snap g%d" % num]
    play(out, "gauge", steps)
    for num, (level, cursor) in enumerate(cases, 1):
        png = os.path.join(out, "g%d.png" % num)
        if not os.path.exists(png):
            print("gauge %d: no picture" % num)
            fails += 1
            continue
        bad = compare(png, "%s.gauge.%d.cells" % (fix, num), "gauge %d" % num, GAUGE)
        print("gauge %d (level %d, mark %s): %d dots differ" % (
            num, int(level) - 1, "none" if cursor == "128" else str((int(cursor) ^ 0x80) - 0x80), bad))
        fails += bad != 0
    # the drive: the script must end, the ball where the reference leaves it
    # (near, a disc; far, the quarter of its cell it is in)
    peeks, _ = play(out, "drive", ["start", "wait 120", "poke test_scene 17", "until test_done 2 6000", "wait 20",
                                   "idle", "snap drive", "peek test_done", "peek ball_row", "peek ball_col",
                                   "peek ball_chr"])
    xpos, ypos, size = [int(word) for word in open(fix + ".end").read().split()[:3]]
    want = [ypos >> 1, xpos >> 1, ord("^") if size >= 2 else ord("noml"[(ypos & 1) * 2 + (xpos & 1)])]
    got = [peeks.get(name, [-1])[0] for name in ("ball_row", "ball_col", "ball_chr")]
    ended = peeks.get("test_done", [0])[0] == 2
    print("the drive: the script %s; the ball at row %d column %d as %s (the reference: row %d column %d as %s)" % (
        "ended" if ended else "did NOT end", got[0], got[1], chr(got[2]) if 32 <= got[2] < 127 else "?",
        want[0], want[1], chr(want[2])))
    fails += (not ended) + (got != want)
    print("refcheck: %s" % ("PASS" if not fails else "%d FAILED" % fails))
    return 1 if fails else 0


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--read":
        read(sys.argv[2])
    else:
        sys.exit(gate(os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "build/h89-refcheck"))))
