#!/usr/bin/env python3
"""mamecheck.py -- a second opinion: scenes of `make scenes-sms` decoded by
r2r/sms-test in MAME's Master System (~/Workspace/mame, its FujiNet cartridge), each
with its five sets of things and the words, every pixel against the server's
model as tools/smssim/scenecheck.py does in FujiNet Go SMS's core. MAME's
colours are its own: each of the model's must be one of them, everywhere.

    mamecheck.py [-j JOBS] [-n SCENES] [--machine smspal]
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
SCENES = os.path.join(ROOT, "build", "sms-scenes")
MAME = os.environ.get("MAME", os.path.expanduser("~/Workspace/mame/mame"))
LUA = r"""
local mem = manager.machine.devices[":maincpu"].spaces["program"]
local jobs, job, wait, turn = JOBS, 1, 900, -2
local function put(addr, text) for idx = 1, #text do mem:write_u8(addr + idx - 1, text:byte(idx)) end end
local function read(name) local file = io.open(name, "rb") local text = file:read("a") file:close() return text end
local said, step = "", 0
_G.keep = emu.add_machine_frame_notifier(function()
    if wait > 0 then wait = wait - 1 return end
    if mem:read_u8(GO) ~= 0 then return end
    if turn == -2 then mem:write_u8(GO, 3) turn = -1 wait = 12 return end
    if job > #jobs then manager.machine:exit() return end
    if turn == -1 then
        local text = read(jobs[job] .. ".scene")
        said = read(jobs[job] .. ".said")
        put(BUF, text) mem:write_u8(LEN, #text & 255) mem:write_u8(LEN + 1, #text >> 8)
        mem:write_u8(GO, 1) turn = 0 step = 0 wait = 2 return
    end
    if step == 0 then put(AT, said:sub(turn * 20 + 1, turn * 20 + 20)) mem:write_u8(GO, 2) step = 1 wait = 5 return end
    manager.machine.video:snapshot()
    step = 0 turn = turn + 1
    if turn == 5 then turn = -1 job = job + 1 end
end)
"""


def place(got, want):
    """where the 256x192 are in a picture with its border: where the first
    screen's colors change as the model's do"""
    best = (-1, 0, 0)
    dots = got.load()
    edges = [(idx % 256, idx // 256) for idx in range(49151) if idx % 256 < 255 and want[idx] != want[idx + 1]][::7]
    for top in range(got.size[1] - 191):
        for left in range(got.size[0] - 255):
            hits = sum(dots[left + col, top + row] != dots[left + col + 1, top + row] for col, row in edges)
            best = max(best, (hits, left, top))
    return best[1:]


def main():
    opts = argparse.ArgumentParser()
    opts.add_argument("-j", type=int, default=12)
    opts.add_argument("-n", type=int, default=120)
    opts.add_argument("--machine", default="sms")
    arg = opts.parse_args()
    syms = dict(re.findall(r"^(_test_\w+)\s+= \$([0-9A-F]{4})", open(os.path.join(ROOT, "build", "sms-test", "golf.map")).read(), re.M))
    syms["_test_buf"] = "8C00"             # (the cartridge's RAM, src/sms/map.asm)
    every = sorted(fname[:-6] for fname in glob.glob(SCENES + "/*.scene"))
    every = every[::max(1, len(every) // arg.n)][:arg.n]

    def one(job):
        mine = every[job::arg.j]
        here = os.path.join(ROOT, "build", "sms-mame", arg.machine, str(job))
        shutil.rmtree(here, ignore_errors=True)
        os.makedirs(here)
        lua = LUA.replace("JOBS", "{" + ",".join('"%s"' % stem for stem in mine) + "}")
        for name, key in (("GO", "_test_go"), ("BUF", "_test_buf"), ("LEN", "_test_len"), ("AT", "_test_at")):
            lua = re.sub(r"\b%s\b" % name, "0x" + syms[key], lua)
        with open(here + "/run.lua", "w") as out:
            out.write(lua)
        # (a network of its own: the cartridge finds no FujiNet, which the test build doesn't ask)
        res = subprocess.run(["unshare", "-rn", MAME, arg.machine, "-rompath", os.path.dirname(MAME) + "/roms", "-slot", "fujinet",
                              "-cart", os.path.join(ROOT, "r2r", "sms-test", "golf.sms"), "-nothrottle", "-video", "none", "-sound", "none",
                              "-joystickprovider", "none", "-skip_gameinfo", "-autoboot_delay", "0", "-autoboot_script", here + "/run.lua",
                              "-snapshot_directory", here, "-snapview", "native", "-cfg_directory", here, "-nvram_directory", here,
                              "-seconds_to_run", "600"],
                             cwd=here, capture_output=True, text=True, timeout=600)
        shots = sorted(glob.glob(here + "/**/*.png", recursive=True))
        if arg.machine == "sms1":               # (each with its 3-D glasses' two)
            shots = shots[::3]
        if len(shots) != 5 * len(mine):
            return len(shots), 0, 0, ["%d pictures of %d: %s" % (len(shots), 5 * len(mine), res.stderr[-600:])]
        wrong, pixels, said = 0, 0, []
        for num, shot in enumerate(shots):
            scene, turn = mine[num // 5], num % 5
            got = Image.open(shot).convert("RGB")
            if num == 0:
                left, top = place(got, open(scene + ".shown", "rb").read()[:49152])
            got = got.crop((left, top, left + 256, top + 192))
            want = open(scene + ".shown", "rb").read()[turn * 49152:][:49152]
            hues, bad = {}, []
            for idx, (rgb, ink) in enumerate(zip(got.get_flattened_data(), want)):
                hues.setdefault(ink, {}).setdefault(rgb, []).append(idx)
            for ink, seen in hues.items():
                most = max(seen, key=lambda rgb: len(seen[rgb]))
                bad += [idx for rgb, where in seen.items() if rgb != most for idx in where]
            most = {ink: max(seen, key=lambda rgb: len(seen[rgb])) for ink, seen in hues.items()}
            if len(set(most.values())) != len(most):    # (a screen all of one color is none)
                bad.append(0)
            if bad:
                wrong += 1
                pixels += len(bad)
                said.append("%s turn %d: %d pixels, lines %d-%d, columns %d-%d (%s)" % (
                    os.path.basename(scene), turn, len(bad), min(bad) // 256, max(bad) // 256,
                    min(spot % 256 for spot in bad), max(spot % 256 for spot in bad), shot))
        return len(shots), wrong, pixels, said

    with ThreadPoolExecutor(arg.j) as pool:
        runs = list(pool.map(one, range(arg.j)))
    for run in runs:
        for line in run[3][:2]:
            print(line)
    print("mamecheck %s: %d scenes, %d screens, %d wrong, %d pixels" % (
        arg.machine, len(every), sum(res_one[0] for res_one in runs), sum(res_one[1] for res_one in runs), sum(res_one[2] for res_one in runs)))
    sys.exit(any(res_one[3] for res_one in runs))


if __name__ == "__main__":
    main()
