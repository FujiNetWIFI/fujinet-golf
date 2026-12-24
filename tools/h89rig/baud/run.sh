#!/usr/bin/env bash
# run.sh [OUTDIR] -- the terminal's speed change on a real H19's firmware:
# MAME's h89 (the Heath Terminal Logic Board runs its own ROM, and its 8250
# and the H89's talk in bits, so a speed the two do not share is noise), with
# tools/h89rig/baud/baud.asm put in memory once the monitor is up. Twice:
# the change as the client makes it, and with the terminal never told (the
# fall-back). Each prints its result and leaves a picture of the screen.
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../../.." && pwd)
OUT=$(realpath -m "${1:-$HERE/build/rig-h89-baud}")
MAME=${MAME:-$HOME/Workspace/mame}
mkdir -p "$OUT"
cd "$HERE"
for kind in switch noswitch; do
    def=; [ $kind = noswitch ] && def=-DNOSWITCH
    cp tools/h89rig/baud/baud.asm "$OUT/$kind.asm"
    tools/z80/z88dk z80asm -b $def -o"build/rig-h89-baud-$kind.bin" tools/h89rig/baud/baud.asm
    mv "build/rig-h89-baud-$kind.bin" "$OUT/$kind.bin"
    rm -f build/rig-h89-baud-$kind.o tools/h89rig/baud/baud.o
    python3 - "$OUT/$kind.bin" "$OUT/$kind.lua" "$kind" <<'PY'
import sys
data = open(sys.argv[1], "rb").read()
kind = sys.argv[3]
lua = """
local prog = {%s}
local frames = 0
local cpu = manager.machine.devices[":maincpu"]
local mem = cpu.spaces["program"]
_G.BAUD = emu.add_machine_frame_notifier(function()
  frames = frames + 1
  if frames == 240 then                 -- the monitor is up
    for i, v in ipairs(prog) do mem:write_u8(0x4000 + i - 1, v) end
    cpu.state["PC"].value = 0x4000
  end
  if frames > 240 and (mem:read_u8(0x7001) == 0xA5 or frames == 900) then
    local r = {}
    for i = 0, 3 do r[#r + 1] = string.format("%%02X", mem:read_u8(0x7002 + i)) end
    print(string.format("BAUD %s: result %%d, reply %%s, done %%02X, frame %%d",
        mem:read_u8(0x7000), table.concat(r, " "), mem:read_u8(0x7001), frames))
    manager.machine.video:snapshot()
    manager.machine:exit()
  end
end)
""" % (",".join(str(b) for b in data), kind)
open(sys.argv[2], "w").write(lua)
PY
    ( cd "$MAME" && ./mame h89 -rompath roms -video none -sound none -nothrottle -skip_gameinfo \
        -snapshot_directory "$OUT/snap-$kind" -autoboot_script "$OUT/$kind.lua" -seconds_to_run 60 2>&1 ) \
        | grep -E "BAUD|rror" || true
    find "$OUT/snap-$kind" -name '*.png' | head -1 | while read -r png; do cp "$png" "$OUT/$kind.png"; done
done
ls "$OUT"/*.png
