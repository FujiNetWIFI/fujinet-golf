#!/usr/bin/env python3
"""h89sim.py -- drive the H89 build in fujinet-go-h89-desktop's headless H89
(FujiBarrage's tools/h89sim, from M.U.L.E.'s).

usage: h89sim.py DISK MAPFILE SCENARIO OUTDIR

Boots Heath CP/M 2.2.04 (64K) from H17 drive 1 with DISK (r2r/h89-cpm/
golf.h8d) in drive 2 and runs B:GOLF. H89SIM_OS=hdos: HDOS 2.0 from drive
1, DISK is r2r/h89-hdos/golf.h8d, MOUNT SY1: and RUN SY1:GOLF.ABS;
H89SIM_FN0=1 runs it from the FujiNet's drive FN0: with FN: loaded instead
(H89SIM_BOOT a boot disk with FN.DVD on it: fujinet-h89
tests/make-hdos-boot.sh; H89SIM_LP=1 loads LP: too).

The test build (make h89-cpm with TEST set to 1) waits for test_scene to be poked
(src/test.c). The scenario, one command a line (# comments); times are in
frames of the game's clock (frame_count):

    start                       wait for the game's clock to run
    wait N                      let N frames pass
    until SYMBOL VALUE [N]      wait (N frames at most, default 3600) for a byte
    idle                        wait until the screen is all sent
    snap NAME                   OUTDIR/NAME.png (the H19's picture, once the
                                screen is all sent) and NAME.txt (its text)
    snapnow NAME                the same at once, whatever is still on its way
                                (something that moves: the swing gauge)
    hold DIRS                   the stick through inp_hook: u d l r, or none
    press                       the button, through inp_hook
    key CHAR|NUM                a key through inp_hook (RETURN 13, ESC 27)
    type TEXT                   type on the H19's keyboard (\\r, \\x20)
    keyname NAME                press a key the rig names: esc, up, f1...
    peek SYMBOL [N]             print N bytes at a symbol (from the map)
    peekw SYMBOL                a 16-bit word
    poke SYMBOL VALUE
    tx NAME                     print how many bytes went to the terminal since
                                the last tx (TX NAME n)
    rate N                      over N frames: passes, those over a jiffy,
                                bytes to the terminal, a second each
    sleep MS                    let the machine run MS milliseconds
    pcprof N                    the functions the clock interrupt found the
                                CPU in over that many frames (the build with H89_PROF)
    raw STEP                    a step of the rig's own (debug terminal...)

The machine is h89_session_run (its in-process FujiNet) driven step by step
through --stdin. H89SIM_RIG is fujinet-go-h89-desktop
(~/Workspace/fujinet-go-h89-desktop-main), H89SIM_BOOT the boot disk (its
tools/disks/boot/cpm-2.2.04-64k.h8d). H89SIM_RUNNER: another h89_session_run
(tools/h89rig/pace/mkrunner.sh's). H89SIM_SET: more of the rig's --set
(switches.sw401=8d: the H19 at 19200 baud). Offline it runs with --warp
unless H89SIM_NOWARP=1. H89SIM_FUJINET=1 is a live game: no warp, and the
FujiNet's SD gets the appkeys first -- H89SIM_NAME (key 0) and H89SIM_ROOM
(key 14h, tcp://host:port/?table=id). Never run two at once: the rig's
ports are fixed.
"""
import os
import re
import subprocess
import sys
import time

RIG = os.environ.get("H89SIM_RIG", os.path.expanduser("~/Workspace/fujinet-go-h89-desktop-main"))
HDOS = os.environ.get("H89SIM_OS") == "hdos"
FN0 = HDOS and os.environ.get("H89SIM_FN0") == "1"
BOOT = os.environ.get("H89SIM_BOOT", os.path.join(RIG, "tools/disks/boot/hdos-2.0.h17disk" if HDOS
                                                  else "tools/disks/boot/cpm-2.2.04-64k.h8d"))
LIVE = os.environ.get("H89SIM_FUJINET") == "1"
# H89SIM_RUN: the command that starts the game (CP/M; B:GOLF), e.g.
# GOLF with H89SIM_BOOT=r2r/h89-cpm/golf-boot.h8d
DIRBITS = {"u": 1, "d": 2, "l": 4, "r": 8}      # src/platform-specific/input.h


def symbols(path):
    syms = {}
    for line in open(path):
        found = re.match(r"(\S+)\s+= \$([0-9A-F]+) ;", line)
        if found:
            syms.setdefault(found.group(1), int(found.group(2), 16))
    return syms


def runner():
    if os.environ.get("H89SIM_RUNNER"):         # (another build of it: tools/h89rig/pace)
        return os.environ["H89SIM_RUNNER"]
    for path in ("build/core/h89_session_run", "build-gnome/core/h89_session_run"):
        if os.path.exists(os.path.join(RIG, path)):
            return os.path.join(RIG, path)
    raise SystemExit("h89sim: no h89_session_run in " + RIG)


def fn0_steps(home, disk):
    """The steps that run GOLF.ABS from the FujiNet's drive FN0:, with FN: loaded."""
    import shutil
    import urllib.request
    shutil.copy(disk, os.path.join(home, "data/fujinet/SD/GOLF.H8D"))
    # (H89SIM_BOOTED=1: a boot disk that has been booted once, which has its date: no questions)
    for step in (("wait 3000", "type \\x20", "wait 500", "type \\x20", "prompt ACTION? <BOOT>",
                  "type \\r", "prompt >") if os.environ.get("H89SIM_BOOTED") == "1" else
                 ("wait 3000", "type \\x20", "wait 500", "type \\x20", "prompt ACTION? <BOOT>",
                  "type \\r", "prompt DATE (DD-MMM-YY)?", "type 13-NOV-80\\r", "prompt >")):
        yield step
    urllib.request.urlopen("http://127.0.0.1:11513/mount?hostslot=0&deviceslot=0&mode=1"
                           "&filename=/GOLF.H8D").read()
    yield "type LOAD FN:\\r"
    yield "wait 3000"
    yield "prompt >"
    if os.environ.get("H89SIM_LP") == "1":
        yield "type LOAD LP:\\r"
        yield "wait 3000"
        yield "prompt >"
    yield "type MOUNT FN0:\\r"
    yield "until MOUNTED ON FN0:"
    yield "prompt >"
    yield "type RUN FN0:GOLF.ABS\\r"


class H89:
    def __init__(self, home, disk, warp=True):
        cmd = [runner(), "--roms", os.path.join(RIG, "tools/roms"), "--home", home, "--timeout", "120"]
        if warp:
            cmd.append("--warp")         # (a machine option: before the steps)
        for pair in os.environ.get("H89SIM_SET", "").split():
            cmd += ["--set", pair]
        cmd += ["--disk", "h17:1=" + os.path.join(home, "boot.h8d"), "--disk", "h17:2=" + disk, "--stdin"]
        self.p = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                  stderr=subprocess.STDOUT, text=True, bufsize=1)
        self.log = open(os.path.join(home, "rig.log"), "w")

    def step(self, what):
        """Run one step; its output lines (FujiNet's log prefix taken off)."""
        self.p.stdin.write(what + "\n")
        self.p.stdin.flush()
        out = []
        while True:
            line = self.p.stdout.readline()
            if not line:
                raise SystemExit("h89sim: the rig went away during: " + what)
            self.log.write(line)
            line = line.rstrip("\n")
            if line.startswith("[fujinet] "):
                line = line[10:]
            # (FujiNet's log shares the output: a step's marker can come at
            # the end of one of its lines)
            if line.endswith("@@ok") or line.endswith("@@fail"):
                if line.endswith("@@fail"):
                    print("h89sim: step failed: " + what, file=sys.stderr)
                return out
            out.append(line)

    def mem(self, addr, count):
        data = []
        while count > 0:
            part = min(count, 128)
            got = []
            for line in self.step("debug mem 0x%X %d" % (addr, part)):
                found = re.match(r"^[0-9A-F]{4}\s+((?:[0-9A-F]{2} )+)", line + " ")
                if found:
                    got += [int(xpos, 16) for xpos in found.group(1).split()]
            data += got[:part]
            addr += part
            count -= part
        return data

    def poke(self, addr, *vals):
        self.step("debug poke 0x%X %s" % (addr, " ".join("%d" % val for val in vals)))

    def close(self):
        try:
            self.p.stdin.close()
            self.p.wait(timeout=20)
        except Exception:
            self.p.kill()


def main():
    disk, mapfile, scen, out = sys.argv[1:5]
    out = os.path.abspath(out)
    os.makedirs(out, exist_ok=True)
    home = os.path.join(out, "home")
    os.makedirs(os.path.join(home, "data/fujinet/SD/FujiNet"), exist_ok=True)
    with open(BOOT, "rb") as src, open(os.path.join(home, "boot.h8d"), "wb") as dst:
        dst.write(src.read())
    sdcard = os.path.join(home, "data/fujinet/SD/FujiNet")
    for key, var in (("00010100.key", "H89SIM_NAME"), ("00010114.key", "H89SIM_ROOM")):
        path = os.path.join(sdcard, key)
        if os.environ.get(var):
            open(path, "w").write(os.environ[var])
        elif os.path.exists(path):
            os.remove(path)
    syms = symbols(mapfile)

    def sym(name):
        """A symbol (C names without their _), +offset, or a number."""
        base, _plus, off = name.partition("+")
        if re.match(r"^0x[0-9A-Fa-f]+$", base) or base.isdigit():
            addr = int(base, 0)
        else:
            addr = syms["_" + base] if "_" + base in syms else syms[base]
        return addr + (int(off, 0) if off else 0)

    warp = not LIVE and not os.environ.get("H89SIM_NOWARP")
    machine = H89(home, os.path.abspath(disk), warp=warp)

    def word(name):
        pair = machine.mem(sym(name), 2)
        return pair[0] | pair[1] << 8

    def frames():
        return word("frame_count")

    def settle():
        """Wait until the screen is all sent: the game says so twice, three
        frames apart, with not a byte gone to the terminal between."""
        began = time.time()
        while time.time() - began < 30:
            sent = word("tx_count")
            if machine.mem(sym("h89_idle"), 1) == [1]:
                wait_frames(3)
                if machine.mem(sym("h89_idle"), 1) == [1] and word("tx_count") == sent:
                    return
            else:
                machine.step("wait 50")

    def wait_frames(count):
        until = (frames() + count) & 0xFFFF
        while ((frames() - until) & 0xFFFF) >= 0x8000:
            machine.step("wait 50")

    try:
        machine.step("until H:")
        machine.step("type B\\r")
        if HDOS:
            # (it asks the date on the disk's first boot: a fresh copy each time)
            for step in ("wait 3000", "type \\x20", "wait 500", "type \\x20", "prompt ACTION? <BOOT>",
                         "type \\r", "prompt DATE (DD-MMM-YY)?", "type 13-NOV-80\\r", "prompt >",
                         "type MOUNT SY1:\\r", "wait 2000", "prompt >", "type RUN SY1:GOLF.ABS\\r") \
                    if not FN0 else fn0_steps(home, disk):
                machine.step(step)
        else:
            machine.step("until A>")
            machine.step("wait 500")
            machine.step("prompt A>")
            machine.step("type %s\\r" % os.environ.get("H89SIM_RUN", "B:GOLF"))
        tx_mark = [0]
        lines = [text.split("#")[0].strip() for text in open(scen)]
        lines = [text for text in lines if text]
        for line in lines:
            words = line.split()
            cmd = words[0]
            if cmd == "start":
                began = time.time()
                while frames() < 30:
                    if time.time() - began > 240:
                        raise SystemExit("h89sim: the game never started")
                    machine.step("wait 200")
            elif cmd == "wait":
                wait_frames(int(words[1]))
            elif cmd == "until":
                until = (frames() + (int(words[3]) if len(words) > 3 else 3600)) & 0xFFFF
                while machine.mem(sym(words[1]), 1) != [int(words[2], 0)]:
                    if ((frames() - until) & 0xFFFF) < 0x8000:
                        print("UNTIL %s never became %s" % (words[1], words[2]), file=sys.stderr)
                        break
                    machine.step("wait 50")
            elif cmd == "idle":
                settle()
            elif cmd == "tx":
                now = word("tx_count")
                print("TX %s %d" % (words[1] if len(words) > 1 else "", (now - tx_mark[0]) & 0xFFFF), file=sys.stderr)
                tx_mark[0] = now
            elif cmd in ("snap", "snapnow"):
                if cmd == "snap":
                    settle()
                    # The rig's picture is the frame it last published, and
                    # warping it publishes one every 16 ms of our time, not
                    # the H89's: a screen all sent may be thousands of the
                    # H89's frames ahead of the picture. Two periods, then.
                    time.sleep(0.05)
                ppm = os.path.join(out, words[1] + ".ppm")
                machine.step("ppm " + ppm)
                txt = "\n".join(text for text in machine.step("screen") if not text.startswith("----")
                                and not re.match(r"\d\d:\d\d:\d\d\.\d+ > |CF: dev:", text)) + "\n"
                # (the rig writes the graphics characters' UTF-8 as \xHH)
                txt = re.sub(r"(?:\\x[0-9A-Fa-f]{2})+",
                             lambda hexes: bytes.fromhex(hexes.group(0).replace("\\x", "")).decode("utf-8",
                                                                                                   "replace"), txt)
                open(os.path.join(out, words[1] + ".txt"), "w").write(txt)
                try:
                    from PIL import Image
                    Image.open(ppm).save(os.path.join(out, words[1] + ".png"))
                    os.remove(ppm)
                except Exception as err:
                    print("h89sim: no PNG: %s" % err, file=sys.stderr)
                print("SNAP %s frame %d" % (words[1], frames()), file=sys.stderr)
            elif cmd == "hold":
                bits = 0 if words[1] == "none" else sum(DIRBITS[char] for char in words[1])
                machine.poke(sym("inp_hook"), 1)
                machine.poke(sym("inp_hook_dir"), bits)
            elif cmd == "press":
                machine.poke(sym("inp_hook"), 1)
                machine.poke(sym("inp_hook_btn"), 1)
                wait_frames(3)
                machine.poke(sym("inp_hook_btn"), 0)
            elif cmd == "key":
                code = int(words[1]) if words[1].isdigit() and len(words[1]) > 1 else ord(words[1][0])
                machine.poke(sym("inp_hook"), 1)
                machine.poke(sym("inp_hook_key"), code)
                wait_frames(2)
            elif cmd == "peek":
                count = int(words[2]) if len(words) > 2 else 1
                print("PEEK %s %s" % (words[1], " ".join("%02X" % byte for byte in machine.mem(sym(words[1]), count))),
                      file=sys.stderr)
            elif cmd == "peekw":
                print("PEEKW %s %d" % (words[1], word(words[1])), file=sys.stderr)
            elif cmd == "poke":
                machine.poke(sym(words[1]), int(words[2], 0))
            elif cmd == "rate":
                count = int(words[1])
                names = ("h89_skip", "h89_passes", "tx_count", "tx_waits", "h89_idle_ticks", "nst_bytes")
                before = [word(label) for label in names]
                frame0 = frames()
                wait_frames(count)
                frame1 = frames()
                after = [word(label) for label in names]
                secs = ((frame1 - frame0) & 0xFFFF) / 60.0
                rates = [((later - was) & 0xFFFF) / secs for was, later in zip(before, after)]
                print("RATE over %.1f s: passes %.1f/s, over a jiffy %.1f/s, line %.0f B/s, "
                      "ring full %.0f/s, idle %.0f%%, net %.0f B/s; stall %d"
                      % (secs, rates[1], rates[0], rates[2], rates[3], rates[4] / 5.0, rates[5],
                         machine.mem(sym("h89_stall"), 1)[0]),
                      file=sys.stderr)
                machine.poke(sym("h89_stall"), 0)
            elif cmd == "pcprof":
                import bisect
                import collections
                funcs = sorted((val, key) for key, val in syms.items() if key.startswith("_") or key.startswith("l_"))
                addrs = [first for first, num in funcs]
                hist = collections.Counter()
                raw = collections.Counter()
                ring, at_sym = sym("h89_prof"), sym("h89_prof_at")
                prev = machine.mem(at_sym, 1)[0]
                until = (frames() + int(words[1])) & 0xFFFF
                while ((frames() - until) & 0xFFFF) >= 0x8000:
                    machine.step("wait 150")
                    head = machine.mem(at_sym, 1)[0]
                    after = machine.mem(ring, 512)
                    idx = prev
                    while idx != head:
                        addr = after[2 * idx] | after[2 * idx + 1] << 8
                        code = bisect.bisect_right(addrs, addr) - 1
                        name = (re.sub(r"^l_(.*)_\d+$", r"_\1", funcs[code][1]) if code >= 0 and addr < 0xD000
                                else "(os %04X)" % (addr & 0xFF00))
                        hist[name] += 1
                        raw[addr] += 1
                        idx = (idx + 1) & 255
                    prev = head
                count = sum(hist.values()) or 1
                print("PCPROF %d samples" % count, file=sys.stderr)
                for name, hits in hist.most_common(30):
                    print("  %5.1f%% %s" % (100.0 * hits / count, name), file=sys.stderr)
                print("  PCs: " + " ".join("%04X:%d" % (first, val) for first, val in raw.most_common(int(os.environ.get("H89SIM_PCS", "16")))), file=sys.stderr)
            elif cmd == "raw":
                for text in machine.step(line.split(None, 1)[1]):
                    if not re.match(r"\d\d:\d\d:\d\d\.\d+ > ", text):
                        print("RAW " + text, file=sys.stderr)
            elif cmd == "sleep":
                machine.step("wait " + words[1])
            elif cmd == "keyname":
                machine.step("key " + words[1])
            elif cmd == "type":
                machine.step("type " + line.split(None, 1)[1])
            else:
                raise SystemExit("h89sim: unknown command: " + line)
    finally:
        machine.close()


if __name__ == "__main__":
    main()
