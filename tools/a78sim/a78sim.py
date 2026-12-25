#!/usr/bin/env python3
"""a78sim.py -- the 7800 client in MAME (~/Workspace/mame-a7800, its FujiNet
cartridge), driven by a scenario: a command a line.

    a78sim.py CART.a78 GAME.map SCENARIO OUTDIR

    wait N                      N frames of the console
    until SYMBOL VALUE [N]      till the byte at SYMBOL is VALUE (N frames at most: 3600)
    over SYMBOL VALUE [N]       ...is VALUE or more
    pad KEYS                    held from now on: u d l r, 1 2 (the buttons), P (PAUSE),
                                R (RESET), - (none)
    tap KEYS                    ...for six frames
    poke SYMBOL VALUE
    peek SYMBOL [N]
    snap NAME                   OUTDIR/NAME.png
    film N | film end           a picture every N frames into OUTDIR/film, with the
                                client's own account of it (server/cmd/a78check)
    guard                       how often the lists on show were written to
    fill FROM TO VALUE          (hex, hex, a number)
    dump FROM TO FILE           memory, the addresses in hex

FUJINET_TCP=host:port is a FujiNet's BoIP; A78SIM_THROTTLE=1 real time (a
live server's clock); A78SIM_SYSTEM=a7800p a PAL console; A78WAV=FILE the
sound. A78SIM_GO=1: FujiNet Go Atari 7800's own core (gorun.c) in place of
MAME (no guard, no sound). CART - boots the cartridge's CONFIG. No window. Exits 2 when an `until` ran out or the guard was hit.
"""
import glob
import os
import re
import shutil
import subprocess
import sys

MAME = os.environ.get("MAME", os.path.expanduser("~/Workspace/mame-a7800"))
ROMS = os.environ.get("ROMS", os.path.expanduser("~/Workspace/mame/roms"))
SECS = int(os.environ.get("A78SIM_SECONDS", "900"))

LUA = r"""
local out, steps = "OUTDIR", {
STEPS}
local SEEN = { SEENLIST }
local mem = manager.machine.devices[":maincpu"].spaces["program"]
local shot = manager.machine.video
local num, left, tries, frames, shots = 1, 0, 0, 0, 0
local every, book, past = 0, nil, {}
local bad, bad_at = 0, ""
local names = { u = "P1 Up", d = "P1 Down", l = "P1 Left", r = "P1 Right", ["1"] = "P1 Button 1", ["2"] = "P1 Button 2",
    P = "Pause", R = "Reset" }
local held = {}
local function pad(keys)
    for _, field in ipairs(held) do field:clear_value() end
    held = {}
    for key in keys:gmatch("[^-]") do
        for _, port in pairs(manager.machine.ioport.ports) do
            for name, field in pairs(port.fields) do
                if name == names[key] then field:set_value(1) held[#held + 1] = field end
            end
        end
    end
end
local function take(name)
    shot:snapshot()
    local file = io.open(out .. "/shots.txt", "a") file:write(name .. "\n") file:close()
end
-- the lists: thirty-six of 51 bytes, five a page; the first eighteen are set 0
_G.guard = mem:install_write_tap(0x1800, 0x1FFF, "guard", function(addr)
    local spot = (addr - 0x1800) // 256 * 5 + (addr & 255) // 51
    if (addr & 255) < 255 and spot < 36 and mem:read_u8(MCUR) == 2 and spot // 18 == mem:read_u8(PICBUF) then
        bad = bad + 1
        if bad == 1 then bad_at = string.format("first %04X, frame %d", addr, frames) end
    end
end)
local function note()
    local now = {}
    for idx, addr in ipairs(SEEN) do now[idx] = string.char(mem:read_u8(addr)) end
    table.insert(past, 1, table.concat(now))
    past[33] = nil
end
-- (what the lists were made of, too: a pass may be between two frames)
_G.made = mem:install_write_tap(FLIPREQ, FLIPREQ, "made", function(addr, data) if data ~= 0 then note() end end)
_G.keep = emu.add_machine_frame_notifier(function()
    frames = frames + 1
    note()
    if every > 0 and frames % every == 0 and #past == 32 then
        take(string.format("film/%05d", shots))
        shots = shots + 1
        book:write(table.concat(past))
    end
    while true do
        local step = steps[num]
        if left > 0 then left = left - 1 return end
        if step == nil then
            if book then book:close() end
            manager.machine:exit() return
        end
        local what = step[1]
        if what == "wait" then left = step[2]
        elseif what == "until" or what == "over" then
            local val = mem:read_u8(step[2])
            if val == step[3] or what == "over" and val > step[3] then tries = 0
            elseif tries == step[4] then print("SAID ran out: " .. step[5] .. " is " .. val) tries = 0
            else tries = tries + 1 return end
        elseif what == "pad" then pad(step[2])
        elseif what == "poke" then mem:write_u8(step[2], step[3])
        elseif what == "peek" then
            local text = {}
            for idx = 0, step[3] - 1 do text[#text + 1] = string.format("%02X", mem:read_u8(step[2] + idx)) end
            print("SAID " .. step[4] .. " " .. table.concat(text, " "))
        elseif what == "snap" then take(step[2]) num = num + 1 return
        elseif what == "film" then every = step[2] book = book or io.open(out .. "/film.bin", "wb")
        elseif what == "guard" then print("SAID guard: " .. bad .. " stores into lists on show " .. bad_at)
        elseif what == "fill" then for addr = step[2], step[3] do mem:write_u8(addr, step[4]) end
        elseif what == "dump" then
            local file = io.open(out .. "/" .. step[4], "wb")
            for addr = step[2], step[3] do file:write(string.char(mem:read_u8(addr))) end
            file:close()
        end
        num = num + 1
    end
end)
"""
# what a78check needs of the client: (server/cmd/a78check's order)
SEEN = ["m_cur", "col_kind", "shirt", "vw_row", "view_dark", "bar_at", "sp_ball", "sp_ball_x", "sp_ball_y", "sp_shad_y", "sp_aim_x",
        "sp_aim_y", "sp_pin_h", "sp_pin_x", "sp_pin_y", "sp_pose", "sp_man_x", "sp_man_y", "sp_bar", "sp_mark_y"]


GODESK = os.environ.get("GODESK", os.path.expanduser("~/Workspace/fujinet-go-atari7800-desktop"))


def desktop(cart, out, steps, seen):
    """the steps on the desktop's core"""
    from PIL import Image
    here = os.path.dirname(os.path.abspath(__file__))
    lib = GODESK + "/build-gnome/mame/fngo"
    if not os.path.exists(here + "/gorun") or os.path.getmtime(here + "/gorun") < os.path.getmtime(here + "/gorun.c"):
        subprocess.run(["cc", "-O2", "-Wall", "-o", here + "/gorun", here + "/gorun.c", "-I", GODESK + "/third_party/mame/src/fngo",
                        "-L", lib, "-lmame_fngo", "-Wl,-rpath," + lib], check=True)
    lines = ["seen %d 0 0" % addr for addr in seen]
    for step in steps:
        word = re.findall(r'"([^"]*)"|(-?\d+)', step)
        nums = [num for _, num in word if num]
        text = [txt for txt, num in word if not num]
        if text[0] not in ("guard", "dump", "fill"):
            lines.append("%s %s %s" % (text[0], " ".join((nums + ["0"] * 3)[:3]), " ".join(text[1:])))
    with open(out + "/steps.txt", "w") as file:
        file.write("\n".join(lines) + "\n")
    shutil.rmtree(out + "/raw", ignore_errors=True)
    os.makedirs(out + "/raw")
    os.makedirs(out + "/data", exist_ok=True)
    port = os.environ.get("FUJINET_TCP", "127.0.0.1:1").split(":")[1]
    res = subprocess.run([here + "/gorun", os.environ.get("A78SIM_SYSTEM", "a7800"), cart if cart == "-" else os.path.abspath(cart), port,
                          out + "/data", out + "/steps.txt", out], capture_output=True, text=True, timeout=SECS + 60)
    said = [line[5:] for line in res.stdout.splitlines() if line.startswith("SAID ")]
    print("\n".join(said))
    shots = sorted(glob.glob(out + "/raw/*.xrgb"))
    for name, shot in zip(open(out + "/shots.txt").read().split(), shots):
        data = open(shot, "rb").read()
        size = int.from_bytes(data[:4], "little"), int.from_bytes(data[4:8], "little")
        Image.frombytes("RGB", size, data[8:], "raw", "BGRX").save("%s/%s.png" % (out, name), compress_level=1)
    shutil.rmtree(out + "/raw", ignore_errors=True)
    if res.returncode:
        print("gorun: %d\n%s" % (res.returncode, res.stderr[-600:]))
        sys.exit(1)
    if any("ran out" in line for line in said):
        sys.exit(2)


def main():
    cart, mapfile, scenario, out = sys.argv[1:5]
    out = os.path.abspath(out)
    os.makedirs(out + "/film", exist_ok=True)
    for old in glob.glob(out + "/film/*.png") + [out + "/shots.txt"]:
        if os.path.exists(old):
            os.remove(old)
    text = open(mapfile).read().split("Exports list by name:")[1].split("Exports list by value:")[0]
    syms = {name: int(addr, 16) for name, addr in re.findall(r"(\S+)\s+([0-9A-F]{6})\s+\S+", text)}

    def sym(name):
        name, _, more = name.partition("+")
        return syms["_" + name if "_" + name in syms else name] + int(more or "0", 0)

    steps = []
    for line in open(scenario):
        word = line.split("#")[0].split()
        if not word:
            continue
        what = word[0]
        if what == "wait":
            steps.append('{"wait", %d}' % int(word[1]))
        elif what in ("until", "over"):
            steps.append('{"%s", %d, %d, %d, "%s"}' % (what, sym(word[1]), int(word[2], 0), int((word + ["3600"])[3]), " ".join(word)))
        elif what == "pad":
            steps.append('{"pad", "%s"}' % word[1])
        elif what == "tap":
            steps += ['{"pad", "%s"}' % word[1], '{"wait", 6}', '{"pad", "-"}', '{"wait", 2}']
        elif what == "poke":
            steps.append('{"poke", %d, %d}' % (sym(word[1]), int(word[2], 0)))
        elif what == "peek":
            steps.append('{"peek", %d, %d, "%s"}' % (sym(word[1]), int((word + ["1"])[2]), word[1]))
        elif what == "snap":
            steps.append('{"snap", "%s"}' % word[1])
        elif what == "film":
            steps.append('{"film", %d}' % (0 if word[1] == "end" else int(word[1])))
        elif what == "guard":
            steps.append('{"guard"}')
        elif what == "fill":
            steps.append('{"fill", %d, %d, %d}' % (int(word[1], 16), int(word[2], 16), int(word[3], 0)))
        elif what == "dump":
            steps.append('{"dump", %d, %d, "%s"}' % (int(word[1], 16), int(word[2], 16), word[3]))
        else:
            sys.exit("what is " + line)
    if os.environ.get("A78SIM_GO"):
        return desktop(cart, out, steps, [sym(name) for name in SEEN])
    lua = LUA.replace("OUTDIR", out).replace("STEPS", ",\n".join(steps)).replace("SEENLIST", ", ".join(str(sym(name)) for name in SEEN))
    lua = lua.replace("MCUR", str(sym("m_cur"))).replace("PICBUF", str(sym("pic_buf"))).replace("FLIPREQ", str(sym("flip_req")))
    with open(out + "/run.lua", "w") as file:
        file.write(lua)
    raw = out + "/raw"
    shutil.rmtree(raw, ignore_errors=True)
    system = os.environ.get("A78SIM_SYSTEM", "a7800")
    cmd = ["./a7800", system, "-rompath", ROMS, "-cartslot", "fujinet", "-video", "none",
           "-joystickprovider", "none", "-snapshot_directory", raw, "-snapview", "native", "-cfg_directory", out + "/cfg",
           "-nvram_directory", out + "/cfg", "-autoboot_delay", "0", "-autoboot_script", out + "/run.lua", "-skip_gameinfo",
           "-seconds_to_run", str(SECS), "-sound", "none"]
    if cart != "-":
        cmd += ["-cart", os.path.abspath(cart)]
    if not os.environ.get("A78SIM_THROTTLE"):
        cmd.append("-nothrottle")
    if os.environ.get("A78WAV"):
        cmd += ["-wavwrite", os.path.abspath(os.environ["A78WAV"])]
    env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
    env.setdefault("FUJINET_TCP", "127.0.0.1:1")
    res = subprocess.run(cmd, cwd=MAME, capture_output=True, text=True, timeout=SECS * 2 + 60, env=env)
    said = [line[5:] for line in res.stdout.splitlines() if line.startswith("SAID ")]
    errors = [line for line in (res.stdout + res.stderr).splitlines() if "LUA ERROR" in line]
    print("\n".join(said + errors[:3]))
    names = open(out + "/shots.txt").read().split() if os.path.exists(out + "/shots.txt") else []
    shots = sorted(glob.glob(raw + "/**/*.png", recursive=True))
    for name, shot in zip(names, shots):
        os.replace(shot, "%s/%s.png" % (out, name))
    shutil.rmtree(raw, ignore_errors=True)
    if res.returncode or errors or len(names) != len(shots):
        print("a78sim: MAME %d, %d pictures of %d\n%s" % (res.returncode, len(shots), len(names), res.stderr[-600:]))
        sys.exit(1)
    if any("ran out" in line or line.startswith("guard:") and not line.startswith("guard: 0 ") for line in said):
        sys.exit(2)


if __name__ == "__main__":
    main()
