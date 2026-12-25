#!/usr/bin/env python3
"""scenecheck.py -- the client's screens held to the server's model of them:
every scene of `make scenes-a78` decoded by the real program
(r2r/atari7800-test) in MAME's 7800, and on each five sets of things (the
ball, the aim mark, the gauge, the golfer, the pin) and the words; every
pixel of the 320x204 must be the model's (server/internal/a78).

    scenecheck.py [-j JOBS] [-n SCENES] [--scenes A-B] [--machine a7800p]

An interrupt that changes a zone's colors may come a line late where the
zone above it is full, or two or three where its own is as well: such a line, in the
colors above, is counted (late), not wrong. An NTSC console's colors are MAME's table; a PAL one's must be one
of its own for each of the model's.
"""
import argparse
import glob
import os
import re
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

import numpy as np
from PIL import Image

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
SCENES = os.path.join(ROOT, "build", "a78-scenes")
MAME = os.environ.get("MAME", os.path.expanduser("~/Workspace/mame-a7800"))
ROMS = os.environ.get("ROMS", os.path.expanduser("~/Workspace/mame/roms"))
WIDE, HIGH = 320, 204
LUA = r"""
local mem = manager.machine.devices[":maincpu"].spaces["program"]
local jobs, job, wait, step, turn = JOBS, 1, 600, "words", 0
local function put(addr, text) for idx = 1, #text do mem:write_u8(addr + idx - 1, text:byte(idx)) end end
local function read(name) local file = io.open(name, "rb") local text = file:read("a") file:close() return text end
local said, left = "", ""
local function feed(code)
    local part = left:sub(1, 512)
    left = left:sub(513)
    put(BUF, part) mem:write_u8(LEN, #part & 255) mem:write_u8(LEN + 1, #part >> 8)
    mem:write_u8(GO, code) wait = 1
end
_G.keep = emu.add_machine_frame_notifier(function()
    if wait > 0 then wait = wait - 1 return end
    if mem:read_u8(GO) ~= 0 then return end
    if step == "words" then mem:write_u8(GO, 3) wait = 4 step = "scene" return end
    if step == "scene" then
        if job > #jobs then manager.machine:exit() return end
        left, said = read(jobs[job] .. ".scene"), read(jobs[job] .. ".said")
        feed(1) step = "more" return
    end
    if step == "more" and #left > 0 then feed(5) return end
    if step == "more" then print("TOOK " .. mem:read_u8(TOOK)) step = "things" turn = 0 end
    if step == "things" then
        put(AT, said:sub(turn * 20 + 1, turn * 20 + 20)) mem:write_u8(GO, 2) wait = 3 step = "shot" return
    end
    manager.machine.video:snapshot()
    turn = turn + 1
    step = "things"
    if turn == 5 then step = "scene" job = job + 1 end
end)
"""


def ntsc():
    text = open(os.path.join(ROOT, "server", "internal", "a78", "palette.go")).read()
    return np.array([int(val, 16) for val in re.findall(r"0x([0-9A-F]{6})", text)], np.uint32)


def main():
    opts = argparse.ArgumentParser()
    opts.add_argument("-j", type=int, default=16)
    opts.add_argument("-n", type=int, default=0)
    opts.add_argument("--scenes", default="")
    opts.add_argument("--machine", default="a7800")
    arg = opts.parse_args()
    pal = arg.machine == "a7800p"
    first = 27 if pal else 11           # the first of the 204 lines in MAME's picture
    syms = dict(re.findall(r"^(_test_\w+|_script)\s+00([0-9A-F]{4})", re.sub(r"  +(?=_)", "\n", open(
        os.path.join(ROOT, "build", "a78-test", "golf.map")).read()), re.M))
    every = sorted(fname[:-6] for fname in glob.glob(SCENES + "/*.scene"))
    if arg.n:
        every = every[::max(1, len(every) // arg.n)][:arg.n]
    if arg.scenes:
        start, last = (arg.scenes + "-" + arg.scenes).split("-")[:2]
        every = [stem for stem in every if int(start) <= int(stem[-3:]) <= int(last)]
    colors = ntsc()
    late = {tuple(map(int, line.split())) for line in open(os.path.join(SCENES, "late.txt"))}

    def one(job):
        mine = every[job::arg.j]
        here = os.path.join(ROOT, "build", "a78-check", arg.machine, str(job))
        shutil.rmtree(here, ignore_errors=True)
        os.makedirs(here)
        if not mine:
            return 0, 0, 0, 0, 0, [], []
        lua = LUA.replace("JOBS", "{" + ",".join('"%s"' % stem for stem in mine) + "}")
        for name, key in (("GO", "_test_go"), ("BUF", "_script"), ("LEN", "_test_len"), ("AT", "_test_at"), ("TOOK", "_test_took")):
            lua = re.sub(r"(?<!\")\b%s\b" % name, "0x" + syms[key], lua)
        with open(here + "/run.lua", "w") as out:
            out.write(lua)
        env = dict(os.environ, FUJINET_TCP="127.0.0.1:1", SDL_VIDEODRIVER="dummy")
        res = subprocess.run(["unshare", "-rn", "./a7800", arg.machine, "-rompath", ROMS, "-cartslot", "fujinet",
                              "-cart", os.path.join(ROOT, "r2r", "atari7800-test", "golf.a78"), "-nothrottle", "-video", "none",
                              "-sound", "none", "-joystickprovider", "none", "-skip_gameinfo", "-autoboot_delay", "0",
                              "-autoboot_script", here + "/run.lua", "-snapshot_directory", here, "-snapview", "native",
                              "-cfg_directory", here, "-nvram_directory", here, "-seconds_to_run", "900"],
                             cwd=MAME, capture_output=True, text=True, timeout=1500, env=env)
        took = [int(num) for num in re.findall(r"^TOOK (\d+)", res.stdout, re.M)]
        shots = sorted(glob.glob(here + "/**/*.png", recursive=True))
        if len(shots) != 5 * len(mine):
            return len(shots), 1, 0, 0, 0, took, ["%d pictures of %d: %s" % (len(shots), 5 * len(mine), (res.stdout + res.stderr)[-600:])]
        wrong = pixels = lates = own = 0
        said = []
        for num, shot in enumerate(shots):
            scene, turn = mine[num // 5], num % 5
            got = np.asarray(Image.open(shot).convert("RGB")).astype(np.uint32)
            got = (got[..., 0] << 16 | got[..., 1] << 8 | got[..., 2])[first:first + HIGH].ravel()
            want = np.fromfile(scene + ".shown", np.uint8, WIDE * HIGH, offset=turn * WIDE * HIGH)
            table = colors.copy()
            if pal:                             # (each of the model's colors: the one most of it has)
                for ink in np.unique(want):
                    hues, count = np.unique(got[want == ink], return_counts=True)
                    table[ink] = hues[count.argmax()]
            wrongs = np.flatnonzero(got != table[want])
            bad, slow = [], set()
            for idx in wrongs:
                row = int(idx) // WIDE - 8
                if row % 8 < 3 and any(zone == row // 8 and now == want[idx] and (pal or colors[was] == got[idx]) for zone, now, was in late):
                    slow.add(row)
                else:
                    bad.append(int(idx))
            lates += len(slow)
            own += len(slow) if turn == 0 else 0
            if bad:
                wrong += 1
                pixels += len(bad)
                said.append("%s turn %d: %d pixels, lines %d-%d, columns %d-%d (%s)" % (
                    os.path.basename(scene), turn, len(bad), min(bad) // WIDE, max(bad) // WIDE,
                    min(spot % WIDE for spot in bad), max(spot % WIDE for spot in bad), shot))
        return len(shots), wrong, pixels, lates, own, took, said

    with ThreadPoolExecutor(arg.j) as pool:
        runs = list(pool.map(one, range(arg.j)))
    for run in runs:
        for line in run[6][:2]:
            print(line)
    took = sum((run[5] for run in runs), [])
    print("scenecheck %s: %d scenes, %d screens, %d wrong, %d pixels, %d lines late (%d with a scene's own things); a scene took %d-%d frames" % (
        arg.machine, len(took), *(sum(run[num] for run in runs) for num in range(5)), min(took, default=0), max(took, default=0)))
    sys.exit(any(run[6] for run in runs) or len(took) != len(every))


if __name__ == "__main__":
    main()
