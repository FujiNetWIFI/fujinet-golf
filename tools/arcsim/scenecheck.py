#!/usr/bin/env python3
"""scenecheck.py -- the client's picture against the server's model of it:
every scene arcgen wrote (each built-in hole's views, a putt, the map) fed a
byte at a time to the client's own decoder in MAME, and the 384 cells it
draws compared with internal/arcadia's.

    scenecheck.py IMAGE SCENES OUTDIR [SNAPS]

IMAGE is a TEST build (src/arcadia/build.sh TEST=1: p_test.inc's scene 1),
SCENES arcgen -scenes's folder, SNAPS how many scenes to photograph too.
"""
import os
import subprocess
import sys

MAME = os.path.expanduser(os.environ.get("MAME", "~/Workspace/mame"))

LUA = r"""
local mem = manager.machine.devices[":maincpu"].spaces["program"]
local src = io.open("%(scenes)s/scenes.bin", "rb"):read("a")
local out = io.open("%(out)s/drawn.bin", "wb")
local HOOK, BUF, CHUNK = 0x1A00, 0x1980, 60
local stage, at, last, num, sent, frames, began, settle = 0, 1, 0, 0, 0, 0, 0, 0
_G.SCENECHECK = emu.add_machine_frame_notifier(function()
  frames = frames + 1
  if stage == 0 then                       -- the boot's hook
    if mem:read_u8(HOOK + 1) == 0xC3 then
      mem:write_u8(HOOK + 2, 1); mem:write_u8(HOOK, 0x5A); stage, settle = 1, 60
    elseif frames > 600 then print("SCENECHECK no hook"); manager.machine:exit() end
    return
  end
  if stage == 1 then                       -- the screen comes up
    settle = settle - 1
    if settle > 0 then return end
    stage = 2
  end
  if mem:read_u8(BUF) ~= 0 then
    if frames - began > 900 then print("SCENECHECK stuck in scene " .. num); manager.machine:exit() end
    return
  end
  if stage == 3 and sent == last then      -- drawn: its cells
    local cells = {}
    for spot = 0, 383 do
      cells[#cells + 1] = string.char(mem:read_u8(spot < 208 and 0x1800 + spot or 0x1A00 + spot - 208))
    end
    out:write(table.concat(cells))
    print(string.format("SCENE %%d %%d", num, frames - began))
    if num < %(snaps)d then manager.machine.video:snapshot() end
    num, stage = num + 1, 2
  end
  if stage == 2 then                       -- the next
    last = src:byte(at) + 256 * src:byte(at + 1)
    if last == 0 then out:close(); print("SCENECHECK done " .. num); manager.machine:exit(); return end
    at, sent, stage, began = at + 2, 0, 3, frames
    mem:write_u8(BUF + 1, num %% 256); mem:write_u8(BUF, 0xFF)
    return
  end
  local count = math.min(CHUNK, last - sent)
  for spot = 1, count do mem:write_u8(BUF + spot, src:byte(at)); at = at + 1 end
  sent = sent + count
  mem:write_u8(BUF, count)
end)
"""


def main():
    image, scenes, outdir = (os.path.abspath(arg) for arg in sys.argv[1:4])
    snaps = int(sys.argv[4]) if len(sys.argv) > 4 else 0
    os.makedirs(outdir, exist_ok=True)
    script = os.path.join(outdir, "scenecheck.lua")
    with open(script, "w") as dst:
        dst.write(LUA % {"scenes": scenes, "out": outdir, "snaps": snaps})
    env = dict(os.environ, FUJINET_TCP="127.0.0.1:9")
    run = subprocess.run(["timeout", "-s", "KILL", "300", os.path.join(MAME, "mame"), "arcadia",
                          "-cartslot", "fujinet", "-cart", image, "-autoboot_script", script,
                          "-nothrottle", "-video", "none", "-sound", "none", "-skip_gameinfo", "-nomouse", "-nojoystick",
                          "-snapshot_directory", outdir, "-snapname", "%i",
                          "-cfg_directory", os.path.join(outdir, "cfg"),
                          "-nvram_directory", os.path.join(outdir, "nvram")],
                         env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, check=False)
    lines = run.stdout.splitlines()
    if not any(line.startswith("SCENECHECK done") for line in lines):
        sys.exit("scenecheck: it did not finish:\n" + "\n".join(lines[-8:]))
    took = [int(line.split()[2]) for line in lines if line.startswith("SCENE ")]
    want = open(os.path.join(scenes, "cells.bin"), "rb").read()
    have = open(os.path.join(outdir, "drawn.bin"), "rb").read()
    names = open(os.path.join(scenes, "list")).read().splitlines()
    count, wrong, shown = len(want) // 384, 0, 0
    if len(have) != len(want):
        sys.exit("scenecheck: %d scenes drawn, %d wanted" % (len(have) // 384, count))
    for num in range(count):
        diff = [spot for spot in range(384) if want[num * 384 + spot] != have[num * 384 + spot]]
        wrong += len(diff)
        if diff and shown < 12:
            shown += 1
            spot = diff[0]
            print("scene %d (%s): %d cells differ, the first at row %d col %d: $%02X, not $%02X"
                  % (num, names[num], len(diff), spot // 16, spot % 16, have[num * 384 + spot], want[num * 384 + spot]))
    print("scenecheck: %d scenes, %d cells differ; frames a scene: median %d, most %d"
          % (count, wrong, sorted(took)[len(took) // 2], max(took)))
    sys.exit(1 if wrong else 0)


if __name__ == "__main__":
    main()
