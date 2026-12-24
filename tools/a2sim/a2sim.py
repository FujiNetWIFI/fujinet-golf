#!/usr/bin/env python3
"""a2sim.py -- run the Apple II build offline in MAME (from FujiBarrage's
tools/a2sim, FujiBlast's and M.U.L.E.'s before it). MAME has no FujiNet, so
this is for a TEST=1 build's scenes (src/test.c) and for whatever needs no
server; the live rig is tools/a2rig.

usage: a2sim.py DISK.po MAPFILE SCENARIO OUTDIR

Boots the disk in MAME (no window, as fast as it goes), then plays the
scenario, one command a line; times are in jiffies of the game's clock
(frame_count):

    scene N                 (first) once the game runs, poke test_scene: 1-4 a
                            fixture scene, +16 with the drive's script
    wait N                  let N jiffies pass
    until SYMBOL VALUE [N]  until the byte there is VALUE (at most N jiffies, 3600)
    snap NAME               save OUTDIR/NAME.png (MAME's own picture)
    hold DIRS               hold directions: any of u d l r, or none
    press                   tap fire
    key CHAR|NUM            a key (RETURN = 13, ESC = 27)
    peek SYMBOL [N]         print N bytes at a symbol (from the map) or $ADDR
    poke SYMBOL VALUE
    dump FILE ADDR LEN      main memory to OUTDIR/FILE: dump hgr.bin $2000 8192
    auxdump FILE ADDR LEN   the auxiliary memory's half of the hi-res page
                            (a double hi-res build: 80STORE is on, so PAGE2 shows it)
    trace FILE | trace off  every instruction to OUTDIR/FILE (slow)
    frames N                print frame_count, MAME's frame count and the PC for N frames
    boot                    (first) start at power-on, not once the game runs
    mame N                  until MAME's frame N

KEYS=H (or D) holds that key down while the disk boots: the loader's pick
of hi-res or double hi-res. MACHINE=apple2c, apple2e or apple2p picks
another machine (apple2ee by default); MOCK=1 puts a Mockingboard in slot
4 (apple2ee has one there anyway), NOMOCK=1 empties the slot; A2WAV=FILE
records the sound.

The input goes through the game's test hook (inp_hook in input.c). Lua sees
memory as the CPU does, so frames where the game has another bank switched
in (RAMRD, RAMWRT or PAGE2) are let go by.
"""
import os
import re
import subprocess
import sys

MAME = os.environ.get("MAME", os.path.expanduser("~/Workspace/mame"))
DIRBITS = {"u": 1, "d": 2, "l": 4, "r": 8}     # src/platform-specific/input.h


def symbols(mapfile):
    syms = {}
    text = open(mapfile).read()
    part = text.split("Exports list by name:")[1].split("Exports list by value:")[0]
    for name, addr in re.findall(r"(\S+)\s+([0-9A-F]{6})\s+\S+", part):
        syms[name] = int(addr, 16)
    return syms


def main():
    disk, mapfile, scen, out = sys.argv[1:5]
    out = os.path.abspath(out)
    os.makedirs(out, exist_ok=True)
    syms = symbols(mapfile)

    def sym(n):
        if n.startswith("$"):
            return int(n[1:], 16)           # a raw address
        return syms["_" + n] if "_" + n in syms else syms[n]

    steps = []
    for line in open(scen):
        line = line.split("#")[0].strip()
        if not line:
            continue
        w = line.split()
        c = w[0]
        if c == "scene":
            steps.append(("scene", sym("test_scene"), int(w[1], 0)))
        elif c == "wait":
            steps.append(("wait", int(w[1])))
        elif c == "until":
            steps.append(("until", sym(w[1]), int(w[2], 0), int(w[3]) if len(w) > 3 else 3600))
        elif c == "snap":
            steps.append(("snap", w[1]))
        elif c == "hold":
            bits = 0 if w[1] == "none" else sum(DIRBITS[ch] for ch in w[1])
            steps.append(("poke", sym("inp_hook"), 1))
            steps.append(("poke", sym("inp_hook_dir"), bits))
        elif c == "press":
            steps.append(("poke", sym("inp_hook"), 1))
            steps.append(("poke", sym("inp_hook_btn"), 1))
            steps.append(("wait", 3))
            steps.append(("poke", sym("inp_hook_btn"), 0))
        elif c == "key":
            k = int(w[1]) if w[1].isdigit() and len(w[1]) > 1 else ord(w[1][0])
            steps.append(("poke", sym("inp_hook"), 1))
            steps.append(("poke", sym("inp_hook_key"), k))
            steps.append(("wait", 2))
        elif c == "peek":
            steps.append(("peek", w[1], sym(w[1]), int(w[2]) if len(w) > 2 else 1))
        elif c == "poke":
            steps.append(("poke", sym(w[1]), int(w[2], 0)))
        elif c in ("dump", "auxdump"):
            steps.append((c, os.path.join(out, w[1]), sym(w[2]), int(w[3], 0)))
        elif c == "trace":
            steps.append(("trace", "off" if w[1] == "off" else os.path.join(out, w[1])))
        elif c == "frames":
            steps.append(("frames", int(w[1])))
        elif c == "boot":
            steps.append(("boot",))
        elif c == "mame":
            steps.append(("mame", int(w[1])))
        else:
            sys.exit("unknown command: " + line)

    lua = ["local steps = {"]
    for s in steps:
        if s[0] in ("poke", "scene"):
            lua.append('{"%s", %s},' % (s[0], ", ".join(str(x) for x in s[1:])))
        elif s[0] in ("wait", "frames"):
            lua.append('{"%s", %d},' % s)
        elif s[0] == "until":
            lua.append('{"until", %d, %d, %d},' % s[1:])
        elif s[0] == "boot":
            lua.append('{"boot"},')
        elif s[0] == "mame":
            lua.append('{"mame", %d},' % s[1])
        elif s[0] in ("snap", "trace"):
            lua.append('{"%s", "%s"},' % s)
        elif s[0] == "peek":
            lua.append('{"peek", "%s", %d, %d},' % s[1:])
        elif s[0] in ("dump", "auxdump"):
            lua.append('{"%s", "%s", %d, %d},' % s)
    lua.append("}")
    keys = os.environ.get("KEYS", "")
    lua.append("""
local fc = %d
local out = "%s"
local bootkey = %d
local mem = manager.machine.devices[":maincpu"].spaces["program"]
local started = false
local i = 1
local wait_until = nil
local frames = 0
local seen = 0
local lastfc = -1
local framedump = 0
local loaded = false
local iie = %s
_G.A2SIM = emu.add_machine_frame_notifier(function()
  frames = frames + 1
  if frames > 60 * 900 then manager.machine:exit() end
  -- a key held from power-on until the loader has read it (it then leaves
  -- 'G', 'F' at $0300)
  if bootkey ~= 0 and not loaded then
    if mem:read_u8(0x300) == 0x47 and mem:read_u8(0x301) == 0x46 then loaded = true
    elseif frames %% 20 == 0 and (mem:read_u8(0xC000) & 0x80) == 0 then
      manager.machine.natkeyboard:post(string.char(bootkey))
    end
  end
  -- "mame N": MAME's own frames, whatever the banks
  if started and steps[i] ~= nil and steps[i][1] == "mame" then
    if frames >= steps[i][2] then i = i + 1 end
    if steps[i] ~= nil and steps[i][1] == "trace" then
      manager.machine.debugger:command("trace " .. steps[i][2] .. ",0"); i = i + 1
    end
    return
  end
  -- (a II or II+ has no such switches: there $C01x is the keyboard's strobe)
  if iie and ((mem:read_u8(0xC013) & 0x80) ~= 0 or (mem:read_u8(0xC014) & 0x80) ~= 0) then return end
  if iie and (mem:read_u8(0xC018) & 0x80) ~= 0 and (mem:read_u8(0xC01C) & 0x80) ~= 0 then return end
  local now = mem:read_u16(fc)
  if framedump > 0 then
    print(string.format("FRAMES game %%d mame %%d pc %%04X", now, frames,
      manager.machine.devices[":maincpu"].state["PC"].value))
    framedump = framedump - 1
    if framedump == 0 then i = i + 1 end
    return
  end
  if not started then
    -- the game runs once its clock has ticked for a while (never poke
    -- before: the image is still loading)
    local s = steps[1]
    local ticking = now ~= lastfc and now > 0 and now < 6000
    lastfc = now
    if s ~= nil and s[1] == "boot" then started = true; i = 2
    elseif frames > 60 * 60 then started = true
    else
      if ticking then seen = seen + 1 else seen = 0 end
      if seen < 20 then return end
      started = true
      if s ~= nil and s[1] == "scene" then mem:write_u8(s[2], s[3]); i = 2 end
    end
  end
  while i <= #steps do
    local s = steps[i]
    if s[1] == "mame" then return               -- (its frames are counted above)
    elseif s[1] == "scene" then
      mem:write_u8(s[2], s[3]); i = i + 1
    elseif s[1] == "wait" then
      if wait_until == nil then wait_until = now + s[2] end
      if ((now - wait_until) & 0xFFFF) < 0x8000 then wait_until = nil; i = i + 1 else return end
    elseif s[1] == "until" then
      if wait_until == nil then wait_until = now + s[4] end
      if mem:read_u8(s[2]) == s[3] then wait_until = nil; i = i + 1
      elseif ((now - wait_until) & 0xFFFF) < 0x8000 then
        print("UNTIL timed out: " .. mem:read_u8(s[2]) .. " (game frame " .. now .. ")")
        wait_until = nil; i = i + 1
      else return end
    elseif s[1] == "poke" then
      mem:write_u8(s[2], s[3]); i = i + 1
    elseif s[1] == "snap" then
      manager.machine.video:snapshot()
      print("SNAP " .. s[2] .. " game frame " .. now .. " mame frame " .. frames)
      local f = io.open(out .. "/snaps.txt", "a"); f:write(s[2] .. "\\n"); f:close()
      i = i + 1
      return
    elseif s[1] == "trace" then
      if s[2] == "off" then manager.machine.debugger:command("trace off")
      else manager.machine.debugger:command("trace " .. s[2] .. ",0") end
      i = i + 1
    elseif s[1] == "dump" or s[1] == "auxdump" then
      local t = {}
      if s[1] == "auxdump" then mem:write_u8(0xC055, 0) end
      for k = 0, s[4] - 1 do t[#t + 1] = string.char(mem:read_u8(s[3] + k)) end
      if s[1] == "auxdump" then mem:write_u8(0xC054, 0) end
      local f = io.open(s[2], "wb"); f:write(table.concat(t)); f:close()
      print("DUMP " .. s[2] .. " (game frame " .. now .. ")")
      i = i + 1
    elseif s[1] == "frames" then
      framedump = s[2]; return
    elseif s[1] == "peek" then
      local t = {}
      for k = 0, s[4] - 1 do t[#t + 1] = string.format("%%02X", mem:read_u8(s[3] + k)) end
      print("PEEK " .. s[2] .. " " .. table.concat(t, " ") .. "  (game frame " .. now .. ", mame frame " .. frames .. ")")
      i = i + 1
    end
  end
  manager.machine:exit()
end)
""" % (sym("frame_count"), out, ord(keys[0]) if keys else 0,
       "false" if os.environ.get("MACHINE", "") in ("apple2", "apple2p") else "true"))
    luafile = os.path.join(out, "scenario.lua")
    open(luafile, "w").write("\n".join(lua))
    snapdir = os.path.join(out, "raw")
    subprocess.run(["rm", "-rf", snapdir, os.path.join(out, "snaps.txt")])
    machine = os.environ.get("MACHINE", "apple2ee")
    cmd = ["./mame", machine, "-rompath", "roms", "-flop1", os.path.abspath(disk),
           "-video", "none", "-sound", "none", "-nothrottle", "-snapshot_directory", snapdir,
           "-autoboot_script", luafile, "-skip_gameinfo"]
    if os.environ.get("MOCK"):
        cmd[2:2] = ["-sl4", "mockingboard"]
    if os.environ.get("NOMOCK"):                # (apple2ee has one in slot 4 by default)
        cmd[2:2] = ["-sl4", ""]
    if any(x[0] == "trace" for x in steps):
        cmd[2:2] = ["-debug", "-debugger", "none"]
    if os.environ.get("A2WAV"):
        k = cmd.index("-sound")
        cmd[k + 1] = "auto"
        cmd += ["-wavwrite", os.path.abspath(os.environ["A2WAV"])]
    r = subprocess.run(cmd, cwd=MAME, capture_output=True, text=True, timeout=900)
    for line in r.stdout.splitlines():
        if line.startswith(("PEEK", "SNAP", "FRAMES", "DUMP", "UNTIL")):
            print(line)
    if r.returncode:
        print(r.stdout[-2000:], r.stderr[-2000:])
    names = []
    if os.path.exists(os.path.join(out, "snaps.txt")):
        names = open(os.path.join(out, "snaps.txt")).read().split()
    d = os.path.join(snapdir, machine)
    shots = sorted(os.listdir(d)) if os.path.isdir(d) else []
    for n, f in zip(names, shots):
        os.replace(os.path.join(d, f), os.path.join(out, n + ".png"))
        print(os.path.join(out, n + ".png"))


if __name__ == "__main__":
    main()
