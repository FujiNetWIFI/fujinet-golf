#!/usr/bin/env python3
"""mamecheck.py -- a second opinion: scenes of `make scenes-nes` decoded by
r2r/nes-test in MAME's NES (~/Workspace/mame, its FujiNet cartridge), each
with its five sets of things and the words, every pixel against the server's
model as tools/nessim/scenecheck.py does in FujiNet Go NES's core. MAME's
colours are its own: each of the model's must be one of them, everywhere.

    mamecheck.py [-j JOBS] [-n SCENES] [--machine nespal]
"""
import argparse
import glob
import os
import re
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

from PIL import Image

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
SCENES = os.path.join(ROOT, "build", "nes-scenes")
MAME = os.environ.get("MAME", os.path.expanduser("~/Workspace/mame/mame"))
LUA = r"""
local mem = manager.machine.devices[":maincpu"].spaces["program"]
local jobs, at, wait, turn = JOBS, 1, 90, -2
local function put(addr, text) for i = 1, #text do mem:write_u8(addr + i - 1, text:byte(i)) end end
local function read(name) local f = io.open(name, "rb") local s = f:read("a") f:close() return s end
local said, step = "", 0
_G.keep = emu.add_machine_frame_notifier(function()
    if wait > 0 then wait = wait - 1 return end
    if mem:read_u8(GO) ~= 0 then return end
    if turn == -2 then mem:write_u8(GO, 3) turn = -1 wait = 12 return end
    if at > #jobs then manager.machine:exit() return end
    if turn == -1 then
        local s = read(jobs[at] .. ".scene")
        said = read(jobs[at] .. ".said")
        put(BUF, s) mem:write_u8(LEN, #s & 255) mem:write_u8(LEN + 1, #s >> 8)
        mem:write_u8(GO, 1) turn = 0 step = 0 wait = 2 return
    end
    if step == 0 then put(AT, said:sub(turn * 20 + 1, turn * 20 + 20)) mem:write_u8(GO, 2) step = 1 wait = 5 return end
    manager.machine.video:snapshot()
    step = 0 turn = turn + 1
    if turn == 5 then turn = -1 at = at + 1 end
end)
"""


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("-j", type=int, default=12)
    ap.add_argument("-n", type=int, default=120)
    ap.add_argument("--machine", default="nes")
    arg = ap.parse_args()
    syms = dict(re.findall(r"(_test_\w+)\s+([0-9A-F]{6})", open(os.path.join(ROOT, "build", "nes-test", "golf.map")).read()))
    every = sorted(f[:-6] for f in glob.glob(SCENES + "/*.scene"))
    every = every[::max(1, len(every) // arg.n)][:arg.n]

    def one(job):
        mine = every[job::arg.j]
        here = os.path.join(ROOT, "build", "nes-mame", arg.machine, str(job))
        shutil.rmtree(here, ignore_errors=True)
        os.makedirs(here)
        lua = LUA.replace("JOBS", "{" + ",".join('"%s"' % m for m in mine) + "}")
        for name, key in (("GO", "_test_go"), ("BUF", "_test_buf"), ("LEN", "_test_len"), ("AT", "_test_at")):
            lua = re.sub(r"\b%s\b" % name, "0x" + syms[key], lua)
        with open(here + "/run.lua", "w") as out:
            out.write(lua)
        # (a network of its own: the cartridge finds no FujiNet, which the test build doesn't ask)
        res = subprocess.run(["unshare", "-rn", MAME, arg.machine, "-rompath", os.path.dirname(MAME) + "/roms", "-nes_slot", "fujinet",
                              "-cart", os.path.join(ROOT, "r2r", "nes-test", "golf.nes"), "-nothrottle", "-video", "none", "-sound", "none",
                              "-joystickprovider", "none", "-skip_gameinfo", "-autoboot_delay", "0", "-autoboot_script", here + "/run.lua",
                              "-snapshot_directory", here, "-snapview", "native", "-cfg_directory", here, "-nvram_directory", here,
                              "-seconds_to_run", "600"],
                             cwd=here, capture_output=True, text=True, timeout=600)
        shots = sorted(glob.glob(here + "/**/*.png", recursive=True))
        if len(shots) != 5 * len(mine):
            return len(shots), 0, 0, ["%d pictures of %d: %s" % (len(shots), 5 * len(mine), res.stderr[-600:])]
        wrong, pixels, said = 0, 0, []
        for num, shot in enumerate(shots):
            scene, turn = mine[num // 5], num % 5
            got = Image.open(shot).convert("RGB")
            if got.size != (256, 240):
                return num, 1, 0, ["a picture of %dx%d" % got.size]
            want = open(scene + ".shown", "rb").read()[turn * 61440:][:61440]
            hues, bad = {}, []
            for idx, (rgb, ink) in enumerate(zip(got.getdata(), want)):
                hues.setdefault(ink, {}).setdefault(rgb, []).append(idx)
            for ink, seen in hues.items():
                most = max(seen, key=lambda rgb: len(seen[rgb]))
                bad += [idx for rgb, where in seen.items() if rgb != most for idx in where]
            if bad:
                wrong += 1
                pixels += len(bad)
                said.append("%s turn %d: %d pixels, lines %d-%d, columns %d-%d (%s)" % (
                    os.path.basename(scene), turn, len(bad), min(bad) // 256, max(bad) // 256,
                    min(b % 256 for b in bad), max(b % 256 for b in bad), shot))
        return len(shots), wrong, pixels, said

    with ThreadPoolExecutor(arg.j) as pool:
        runs = list(pool.map(one, range(arg.j)))
    for run in runs:
        for line in run[3][:2]:
            print(line)
    print("mamecheck %s: %d scenes, %d screens, %d wrong, %d pixels" % (
        arg.machine, len(every), sum(r[0] for r in runs), sum(r[1] for r in runs), sum(r[2] for r in runs)))
    sys.exit(any(r[3] for r in runs))


if __name__ == "__main__":
    main()
