#!/usr/bin/env python3
"""dlicheck.py -- where the Atari's display list interrupts land, cycle for cycle.

    tools/atarisim/dlicheck.py [OUTDIR]          the TEST images, every machine
    tools/atarisim/dlicheck.py -log FILE.dli     a game's log (a live rig's `dli`): late and inks
    tools/atarisim/dlicheck.py -still FILE.dli   a log of one screen standing still (another
                                                 emulator's: DEADLINE and INKS in its cycles)

Runs the TEST=1 images (`make atari TEST=1`, `make atari5200 TEST=1`) on asim
(a cycle-exact libatari800: tools/atarisim/Makefile) with Atari's own ROMs,
on each machine in MACHINES (800, pal, xl, 5200; all by default) and on each
screen in SCREENS: the text screen with a palette a row (test scene 96:
rows), the fixture's four pictures (1-4), and two of them again with POKEY's
timer interrupting 2000 times a second, as the serial port does in a game
(irq-rows, irq-4). For FRAMES frames (600) of each
it logs every store to WSYNC and to a colour register (asim's `dli`) and
films the screen. A TEST build idles in tmix.s: instructions of every
length, so the interrupts are met at every cycle of each.

The gates, a screen:
  late     no interrupt's stores come a line late (its WSYNC store past the
           line's deadline: the CPU is held to the end of the next line)
  inks     the playfield's colours are all stored by cycle INKS (25) of the
           line they are for. A store on the machine's cycle n shows from
           colour clock 2n - 1 and the picture's first is 48: cycle 24 is the
           last. This emulator counts a store's cycle one higher.
  edge     a picture: with the four inks written at each row's left edge and
           again near its right, the two show the same colours on every row
           (an ink stored late is the old colour at the left)
  film     every frame of the screen is the same picture

It prints the cycles the WSYNC stores land on and what is left before the
deadline (cycle 105 here, 103 on the machine: the margin is the machine's),
and how far apart an interrupt's stores fall from frame to frame: the CPU is
let go a cycle sooner or later after a WSYNC store, by whose cycle the next
one is, and a store that then meets the next line's first cycles, which are
ANTIC's, waits for them. All of it is in the blank.
ROMS: where osb.rom, xl.rom and 5200.rom are (_cache/roms:
`make -C tools/atarisim roms`).
"""
import collections
import hashlib
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
LINE = 114
DEADLINE = int(os.environ.get("DEADLINE", "105"))   # the last cycle a WSYNC store may land on (this emulator's)
INKS = int(os.environ.get("INKS", "25"))
FRAMES = int(os.environ.get("FRAMES", "600"))
ROMS = os.environ.get("ROMS", os.path.join(ROOT, "_cache/roms"))
INK_REGS = ("G16", "G17", "G18", "G1a")         # COLPF0-2, COLBK
SW, SH = 384, 240

MACHINES = {
    "800":  (["-os", "osb.rom"], "r2r/atari-test/golf.atr", "build/atari-test/golf.map"),
    "pal":  (["-pal", "-os", "osb.rom"], "r2r/atari-test/golf.atr", "build/atari-test/golf.map"),
    "xl":   (["-xl", "-os", "xl.rom"], "r2r/atari-test/golf.atr", "build/atari-test/golf.map"),
    "5200": (["-5200", "5200.rom"], "r2r/atari5200-test/golf.a52", "build/a52-test/golf.map"),
    # AltirraOS, which FujiNet Go Atari 800 runs when it has no ROM of Atari's
    "800alt": ([], "r2r/atari-test/golf.atr", "build/atari-test/golf.map"),
    "xlalt":  (["-xl"], "r2r/atari-test/golf.atr", "build/atari-test/golf.map"),
}


def symbols(mapfile):
    text = open(mapfile).read()
    part = text.split("Exports list by name:")[1].split("Exports list by value:")[0]
    return {n: int(a, 16) for n, a in re.findall(r"(\S+)\s+([0-9A-F]{6})\s+\S+", part)}


def events(path):
    """The log as frames of interrupts: each a WSYNC store and the colour
    stores after it. The vertical blank's own stores (line 248 on) are no
    interrupt's, and a WSYNC store with none after it is not ours: the OS
    stores to WSYNC in SETVBV, which SIO calls for its timeouts."""
    frames = collections.OrderedDict()
    for row in open(path):
        f, line, cyc, reg, _ = row.strip().split(",")
        if int(line) >= 248 and not reg.startswith("W"):
            continue
        frames.setdefault(int(f), []).append((int(line) * LINE + int(cyc), reg[:3]))
    out = []
    for f in list(frames)[1:-1]:                # (the first and the last are not whole)
        evs, cur = [], None
        for pos, reg in frames[f]:
            if reg.startswith("W"):
                cur = [pos, []]
                evs.append(cur)
            elif cur and pos - cur[0] < 3 * LINE:
                cur[1].append((reg, pos))
        out.append([e for e in evs if e[1]])
    return out


def film_check(path):
    """How many frames of the film differ from the commonest, and where."""
    size = SW * SH
    data = open(path, "rb").read()
    n = len(data) // size
    shots = [data[i * size:(i + 1) * size] for i in range(n)]
    count = collections.Counter(hashlib.sha1(s).digest() for s in shots)
    if not count:
        return 0, 0, []
    common = count.most_common(1)[0][0]
    base = next(s for s in shots if hashlib.sha1(s).digest() == common)
    rows = collections.Counter()
    for s in shots:
        if hashlib.sha1(s).digest() != common:
            for y in range(SH):
                if s[y * SW:(y + 1) * SW] != base[y * SW:(y + 1) * SW]:
                    rows[y + 8] += 1            # (the screen's first row is line 8)
    return n, n - count[common], sorted(rows)


def is_late(wpos, stores):
    """An interrupt whose WSYNC store missed its line: the store itself is on
    the next line already (no handler gets to it before cycle 30), or the
    CPU was let go a line after the one the store is on."""
    return wpos % LINE < 30 or stores[0][1] - (wpos // LINE * LINE + DEADLINE) >= LINE - 14


def check(name, log, film=None, live=False):
    """Print a screen's numbers; the gates it failed. live: a game's log,
    its screens changing (no frame is held to another)."""
    frames = events(log)
    if not frames or not any(frames):
        print("%s: no interrupts in the log" % name)
        return ["log"]
    failed = []
    late = late_frames = total = 0
    wcyc, land = collections.Counter(), {}
    for f in frames:
        bad = 0
        for wpos, stores in f:
            total += 1
            if is_late(wpos, stores):
                bad += 1
                continue
            wcyc[wpos % LINE] += 1
            line = (wpos // LINE + 1) * LINE    # the line the colours are for
            for reg, pos in stores:
                land[reg] = max(land.get(reg, -LINE), pos - line)
        late += bad
        late_frames += bad > 0
    print("%s: %d frames, %d interrupts" % (name, len(frames), total))
    if wcyc:
        print("  WSYNC stores on cycles %d-%d: %d to spare" % (min(wcyc), max(wcyc), DEADLINE - max(wcyc)))
    print("  late: %d interrupts (%.2f%%), in %d frames" % (late, 100.0 * late / total, late_frames))
    if late:
        failed.append("late")
    if not live:
        per = collections.Counter(len(f) for f in frames).most_common(1)[0][0]
        same = [f for f in frames if len(f) == per]
        if len(same) != len(frames):
            print("  %d frames with another number of interrupts (the screen changed?)" % (len(frames) - len(same)))
        spread = 0
        for k in range(per):
            good = [f[k][1] for f in same if not is_late(*f[k])]
            for i in range(min(len(g) for g in good) if good else 0):
                at = [g[i][1] for g in good]
                spread = max(spread, max(at) - min(at))
        print("  an interrupt's stores are %d cycle%s apart at most, frame to frame" % (spread, "" if spread == 1 else "s"))
    inks = [land[r] for r in INK_REGS if r in land]
    print("  stores by cycle: " + ", ".join("%s %d" % (r, land[r]) for r in sorted(land)))
    if inks and max(inks) > INKS:
        failed.append("inks")
    if film:
        n, diff, rows = film_check(film)
        print("  film: %d of %d frames differ from the rest%s" % (
            diff, n, " (lines %s%s)" % (", ".join(map(str, rows[:12])), "..." if len(rows) > 12 else "") if rows else ""))
        if diff:
            failed.append("film")
    print("  %s" % ("FAILED: " + ", ".join(failed) if failed else "ok"))
    return failed


def edge_check(scr):
    """The rows whose left four pixels (inks 0-3, written there by run) do
    not show what the same four show near the right edge."""
    data = open(scr, "rb").read()
    bad = []
    for row in range(136):
        y = (39 - 8 + row) * SW
        if any(data[y + 32 + 2 * i] != data[y + 32 + 2 * (152 + i)] for i in range(4)):
            bad.append(row)
    return bad


def run(machine, screen, out):
    args, image, mapfile = MACHINES[machine]
    syms = symbols(os.path.join(ROOT, mapfile))
    name = "%s-%s" % (machine, screen)
    irq = screen.startswith("irq-")             # with the timer's IRQs (test.c: + 128)
    screen = screen[4:] if irq else screen
    scene = (96 if screen == "rows" else int(screen)) + (128 if irq else 0)
    lines = ["wait 300",
             "poke %x %x" % (syms["_test_scene"], scene),
             "until %x 1 3000" % syms["_test_done"],
             "wait 60",
             "dli %s.dli" % name,
             "film %s.film" % name,
             "wait %d" % FRAMES,
             "dli off",
             "film off",
             "shot " + name]
    if screen != "rows":                        # the four inks at each row's two ends
        pict = 0x1010 if machine == "5200" else 0xA010
        for row in range(136):
            lines += ["poke %x 1b" % (pict + row * 40), "poke %x 1b" % (pict + row * 40 + 38)]
        lines += ["wait 3", "shot %s-edge" % name]
    lines += ["peek %x 1" % syms["_test_done"]]
    path = os.path.join(out, name + ".txt")
    open(path, "w").write("\n".join(lines) + "\n")
    args = [a if a.startswith("-") else os.path.join(ROMS, a) for a in args]
    r = subprocess.run([os.path.join(HERE, "asim")] + args + [os.path.join(ROOT, image), path, out],
                       capture_output=True, text=True, timeout=600)
    text = r.stdout + r.stderr
    # (an XL's own OS shows a bad display list once as it starts: not ours)
    crashed = [int(f) for f in re.findall(r"CRASH \d+ frame (\d+)", text) if int(f) > 300]
    if crashed or r.returncode or not re.search(r"^[0-9a-f]{4}: 01$", text, re.M):
        print(text)
        print("%s: the scene never came" % name)
        return ["run"]
    failed = check(name, os.path.join(out, name + ".dli"), os.path.join(out, name + ".film"))
    os.remove(os.path.join(out, name + ".film"))        # (55 MB a screen)
    if screen != "rows":
        rows = edge_check(os.path.join(out, name + "-edge.scr"))
        print("  edge: %d rows whose left edge is another colour%s" % (len(rows), " (%s)" % ", ".join(map(str, rows[:12])) if rows else ""))
        if rows:
            failed.append("edge")
            print("  FAILED: edge")
    return failed


def main():
    if len(sys.argv) > 2 and sys.argv[1] in ("-log", "-still"):
        sys.exit(1 if check(os.path.basename(sys.argv[2]), sys.argv[2], live=sys.argv[1] == "-log") else 0)
    out = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "build/dlicheck"))
    os.makedirs(out, exist_ok=True)
    machines = os.environ.get("MACHINES", "800,pal,xl,5200").split(",")
    screens = os.environ.get("SCREENS", "rows,1,2,3,4,irq-rows,irq-4").split(",")
    bad = []
    for m in machines:
        for s in screens:
            if run(m, s, out):
                bad.append("%s-%s" % (m, s))
    print("dlicheck: %s" % ("FAILED: " + " ".join(bad) if bad else "every screen ok"))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
