#!/usr/bin/env python3
"""a52sim.py -- drive the 5200 FujiNet Golf in MAME from a scenario
(FujiBlast's tools/a52sim/a52sim.py, from M.U.L.E.'s).

usage: a52sim.py CART.a52 GAME.map SCENARIO OUTDIR

Runs the image in MAME's 5200 on the FujiNet 5200 cartridge (MAME with
fujinet-firmware's pico/atari-5200/emu grafted in, ~/Workspace/mame-a5200:
its "fujinet" cart slot; no window, as fast as it goes; MAME's own
settings go to OUTDIR/cfg). A claimed image takes CONFIG's place, so the
console's BIOS hands straight over to it. Times are 60ths of a second on
the crt0's clock (RTCLOK, $01-$02: it counts on through a script). One
command a line:

    test SCENE [ARG]            a TEST=1 build's scene (src/test.c): poked into
                                test_hook once the game marks [1] $C3 (the first step)
    wait N                      let N frames pass
    mwait N                     let N of MAME's frames pass (the clock restarts when
                                one program chains to the other)
    until SYMBOL VALUE [N]      frames till the byte at SYMBOL is VALUE (N at most)
    snap NAME                   save OUTDIR/NAME.png
    hold DIRS                   hold directions: any of u d l r (or 'none')
    press                       tap the button
    key CHAR|NUM                a key (RETURN = 13, ESC = 27, TAB = 9)
    peek SYMBOL [N]             print N bytes at a symbol (from the map)
    pc N                        print the CPU's PC for N frames, then quit
    trace FILE | trace off      log every instruction to OUTDIR/FILE (slow)
    dump FROM TO FILE           save memory (hex addresses) to OUTDIR/FILE
    poke SYMBOL[+OFFSET] VALUE
    watch N SYMBOL[+OFFSET]...  for N frames, print the frame and a byte at
                                each symbol whenever one of them changes (WATCH)
    pad DIRS|1|2|start|pause|reset|star|hash|k0-k9|none   the real stick,
                                buttons and keypad (MAME's ports), not the
                                test hook
    swaps N                     N MAME frames later, print the cart's swaps
    wcount N SYMBOL             for N frames, count the stores to SYMBOL
    wpc N SYMBOL|0xADDR         for N frames, print each store's PC and value (WPC)
    burst N PREFIX              a snapshot every frame for N frames: OUTDIR/PREFIX-001.png...
    pots X Y | pots none        the stick's pots at raw values X, Y (0-228; - keeps
                                one): an adapter's rest, a drift; none: MAME's own
    hwtap on | hwtap off        from on to off, in the background, every store to
                                CONSOL, GRACTL, POKEY's AUDCTL-SKCTL, ANTIC's NMIEN/
                                NMIRES, a chip's mirrors and the cart's window, by
                                register, PC and value (HWTAP lines at off)
    bgwatch SYM... | bgwatch off  in the background, as watch (BGWATCH lines)

The input goes through the game's test hook (inp_hook in input.c) but for
pad; the addresses come from the linker map (the game's: the menu, bank 0,
has its own). A52WAV=out.wav records the sound. The cartridge is pointed at
a port nothing listens on (FUJINET_TCP), so no fujinet-pc is needed or
disturbed; FUJINET_TCP=host:port names a private fujinet-pc's BoIP and
A52SIM_THROTTLE=1 runs MAME in real time (a live server's clock).

The real cart (fujinet-firmware before the O(1) switch) is slow to switch
a Super Cart's bank: core1 rebuilds its page table (about a microsecond)
and serves nothing meanwhile, so a cart read in the next cycle or two gets
the byte it drove last. MAME switches at once; here taps do what the cart
does: after a read (or write) of $BFC0-$BFFF changes the bank, cart reads
in the next A52SIM_CARTLAG bus cycles (default 2; 0 = MAME's own) return
that byte. CARTLAG prints how many did. (M.U.L.E.'s a52sim.py.)
"""
import os
import re
import subprocess
import sys

MAME = os.environ.get("MAME", os.path.expanduser("~/Workspace/mame-a5200"))
ROMS = os.environ.get("ROMS", os.path.expanduser("~/Workspace/mame/roms"))
SECS = int(os.environ.get("A52SIM_SECONDS", "600"))   # a run's limit, in the console's seconds


def symbols(mapfile):
    syms = {}
    text = open(mapfile).read()
    part = text.split("Exports list by name:")[1].split("Exports list by value:")[0]
    for name, addr in re.findall(r"(\S+)\s+([0-9A-F]{6})\s+\S+", part):
        syms[name] = int(addr, 16)
    return syms


DIRBITS = {"u": 1, "d": 2, "l": 4, "r": 8}      # (input.h IN_*)


def main():
    disk, mapfile, scen, out = sys.argv[1:5]
    out = os.path.abspath(out)
    os.makedirs(out, exist_ok=True)
    syms = symbols(mapfile)
    def sym(n):                     # NAME, or NAME+OFFSET[+OFFSET...], or 0xADDR
        n, *off = n.split("+")
        if n.startswith("0x"):
            return int(n, 16) + sum(int(x, 0) for x in off)
        return (syms["_" + n] if "_" + n in syms else syms[n]) + sum(int(x, 0) for x in off)
    steps = []
    for line in open(scen):
        line = line.split("#")[0].strip()
        if not line:
            continue
        w = line.split()
        c = w[0]
        if c == "test":
            args = [int(x, 0) for x in w[1:]] + [0, 0]
            steps.append(("test", sym("test_hook"), args[0], args[1]))
        elif c == "until":
            steps.append(("until", sym(w[1]), int(w[2], 0), int(w[3]) if len(w) > 3 else 3600))
        elif c == "wait":
            steps.append(("wait", int(w[1])))
        elif c == "mwait":
            steps.append(("mwait", int(w[1])))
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
        elif c == "dump":
            steps.append(("dump", int(w[1], 16), int(w[2], 16), w[3]))
        elif c == "trace":
            steps.append(("trace", w[1]))
        elif c == "type":
            steps.append(("type", line.split(None, 1)[1].replace("\\n", "\n").replace("\\s", " ")))
        elif c == "pc":
            steps.append(("pc", int(w[1]) if len(w) > 1 else 1))
        elif c == "poke":
            steps.append(("poke", sym(w[1]), int(w[2], 0)))
        elif c == "pad":
            steps.append(("pad", w[1]))
        elif c == "swaps":
            steps.append(("swaps", int(w[1])))
        elif c == "wcount":
            steps.append(("wcount", int(w[1]), sym(w[2])))
        elif c == "watch":
            steps.append(("watch", int(w[1]), [sym(x) for x in w[2:]]))
        elif c == "burst":
            steps.append(("burst", int(w[1]), w[2]))
        elif c == "wpc":
            a = int(w[2], 16) if w[2].startswith("0x") else sym(w[2])
            steps.append(("wpc", int(w[1]), a))
        elif c == "pots":
            if w[1] == "none":
                steps.append(("pots", -2, -2))
            else:
                steps.append(("pots",) + tuple(-1 if v == "-" else int(v, 0) for v in w[1:3]))
        elif c == "hwtap":
            steps.append(("hwtap", w[1]))
        elif c == "bgwatch":
            steps.append(("bgwatch", [] if w[1] == "off" else [sym(x) for x in w[1:]]))
        else:
            sys.exit("unknown command: " + line)

    lua = ["local steps = {"]
    for s in steps:
        if s[0] == "poke":
            lua.append('{"poke", %d, %d},' % (s[1], s[2]))
        elif s[0] == "wait":
            lua.append('{"wait", %d},' % s[1])
        elif s[0] == "mwait":
            lua.append('{"mwait", %d},' % s[1])
        elif s[0] == "snap":
            lua.append('{"snap", "%s"},' % s[1])
        elif s[0] == "peek":
            lua.append('{"peek", "%s", %d, %d},' % (s[1], s[2], s[3]))
        elif s[0] == "pc":
            lua.append('{"pc", %d},' % s[1])
        elif s[0] == "pad":
            lua.append('{"pad", "%s"},' % s[1])
        elif s[0] == "swaps":
            lua.append('{"swaps", %d},' % s[1])
        elif s[0] == "wcount":
            lua.append('{"wcount", %d, %d},' % (s[1], s[2]))
        elif s[0] == "watch":
            lua.append('{"watch", %d, {%s}},' % (s[1], ", ".join(str(a) for a in s[2])))
        elif s[0] == "burst":
            lua.append('{"burst", %d, "%s"},' % (s[1], s[2]))
        elif s[0] == "wpc":
            lua.append('{"wpc", %d, %d},' % (s[1], s[2]))
        elif s[0] == "pots":
            lua.append('{"pots", %d, %d},' % (s[1], s[2]))
        elif s[0] == "hwtap":
            lua.append('{"hwtap", "%s"},' % s[1])
        elif s[0] == "bgwatch":
            lua.append('{"bgwatch", {%s}},' % ", ".join(str(a) for a in s[1]))
        elif s[0] == "dump":
            lua.append('{"dump", %d, %d, "%s"},' % (s[1], s[2], os.path.join(out, s[3])))
        elif s[0] == "type":
            lua.append('{"type", %s},' % ('"' + s[1].replace('"', '\\"').replace("\n", "\\n") + '"'))
        elif s[0] == "trace":
            f = "off" if s[1] == "off" else os.path.join(out, s[1])
            lua.append('{"trace", "%s"},' % f)
        elif s[0] == "test":
            lua.append('{"test", %d, %d, %d},' % s[1:])
        elif s[0] == "until":
            lua.append('{"until", %d, %d, %d},' % s[1:])
    lua.append("}")
    lua.append("local cartlag = %d" % int(os.environ.get("A52SIM_CARTLAG", "2")))
    lua.append("""
local out = "%s"
local mem = manager.machine.devices[":maincpu"].spaces["program"]
local started = false
local i = 1
local wait_until = nil
local last_fc = 0
local frames = 0
local pcdump = 0
local asked = false
local watch_until = nil
local swap_until = nil
local watch_last = ""
-- MAME's 5200 ports: the analog stick (its value: 0 or $E4 pushed), the
-- two buttons, the keypad
local ports = manager.machine.ioport.ports
local function field(port, name)
  local p = ports[port]
  return p and p.fields[name]
end
local padnames = { u = { ":analog_1", "AD Stick Y", 0x00 }, d = { ":analog_1", "AD Stick Y", 0xE4 },
                   l = { ":analog_0", "AD Stick X", 0x00 }, r = { ":analog_0", "AD Stick X", 0xE4 },
                   ["1"] = { ":djoy_b", "P1 Button 1", 1 }, ["2"] = { ":djoy_b", "P1 Button 2", 1 },
                   start = { ":keypad.3", "Start", 1 }, pause = { ":keypad.2", "Pause", 1 },
                   reset = { ":keypad.1", "Reset", 1 }, star = { ":keypad.0", "[*]", 1 },
                   hash = { ":keypad.0", "[#]", 1 }, k0 = { ":keypad.0", "[0]", 1 },
                   k1 = { ":keypad.3", "[1]", 1 }, k2 = { ":keypad.3", "[2]", 1 },
                   k3 = { ":keypad.3", "[3]", 1 }, k4 = { ":keypad.2", "[4]", 1 },
                   k5 = { ":keypad.2", "[5]", 1 }, k6 = { ":keypad.2", "[6]", 1 },
                   k7 = { ":keypad.1", "[7]", 1 }, k8 = { ":keypad.1", "[8]", 1 },
                   k9 = { ":keypad.1", "[9]", 1 } }
local padheld = {}
local function pad(spec)
  for _, f in pairs(padheld) do f:clear_value() end
  padheld = {}
  if spec == "none" then return end
  local keys = {}
  if padnames[spec] ~= nil then keys = { spec }
  else for ch in spec:gmatch(".") do keys[#keys + 1] = ch end end
  for _, k in ipairs(keys) do
    local n = padnames[k]
    local f = n and field(n[1], n[2])
    if f ~= nil then f:set_value(n[3]); padheld[#padheld + 1] = f
    else print("PAD no field " .. k) end
  end
end
-- pots: raw values on the stick's two analog fields (-1 keeps, -2 lets go)
local potf = { field(":analog_0", "AD Stick X"), field(":analog_1", "AD Stick Y") }
local function pots(x, y)
  for k, v in ipairs({ x, y }) do
    if v == -2 then potf[k]:clear_value() elseif v >= 0 then potf[k]:set_value(v) end
  end
end
-- hwtap: who stores to the registers that can stop or skew the stick
local hw, hwtaps = {}, nil
local function hwrec(kind, off, d, keepval)
  local cpu = manager.machine.devices[":maincpu"]
  local k = string.format("%%-12s %%04X pc %%04X", kind, off, cpu.state["PC"].value)
  if keepval then k = k .. string.format(" val %%02X", d) end
  local t = mem:read_u8(1) * 256 + mem:read_u8(2)
  local e = hw[k]
  if e == nil then e = { 0, t, t }; hw[k] = e end
  e[1] = e[1] + 1; e[3] = t
end
local function hwtap(on)
  if on then
    hw = {}
    hwtaps = {
      mem:install_write_tap(0xC000, 0xCFFF, "hwg", function(off, d)
        if off >= 0xC020 then hwrec("GTIA-MIRROR", off, d, true)
        elseif off == 0xC01F then hwrec("CONSOL", off, d, true)
        elseif off == 0xC01D then hwrec("GRACTL", off, d, true) end
      end),
      mem:install_write_tap(0xE800, 0xEFFF, "hwp", function(off, d)
        local r = off & 0x0F
        if off >= 0xE810 then hwrec("POKEY-MIRROR", off, d, true)
        elseif r == 0x08 then hwrec("AUDCTL", off, d, true)
        elseif r == 0x09 then hwrec("STIMER", off, d, false)
        elseif r == 0x0A then hwrec("SKRES", off, d, false)
        elseif r == 0x0B then hwrec("POTGO", off, d, false)
        elseif r == 0x0C then hwrec("POKEY-0C", off, d, true)
        elseif r == 0x0D then hwrec("SEROUT", off, d, true)
        elseif r == 0x0E then hwrec("IRQEN", off, d, true)
        elseif r == 0x0F then hwrec("SKCTL", off, d, true) end
      end),
      mem:install_write_tap(0xD000, 0xDFFF, "hwa", function(off, d)
        if off < 0xD400 or off >= 0xD410 then hwrec("ANTIC-STRAY", off, d, true)
        elseif off == 0xD40E then hwrec("NMIEN", off, d, true)
        elseif off == 0xD40F then hwrec("NMIRES", off, d, false) end
      end),
      mem:install_write_tap(0x4000, 0xBFBF, "hwc", function(off, d)
        hwrec("CART-WRITE", off, d, true)
      end) }
  else
    if hwtaps ~= nil then for _, t in ipairs(hwtaps) do t:remove() end end
    hwtaps = nil
    local keys = {}
    for k in pairs(hw) do keys[#keys + 1] = k end
    table.sort(keys)
    for _, k in ipairs(keys) do
      local e = hw[k]
      print(string.format("HWTAP %%s  x%%d  frames %%d-%%d", k, e[1], e[2], e[3]))
    end
    print("HWTAP done, " .. #keys .. " kinds")
  end
end
local bgw, bgw_last = {}, ""
-- the real cart's slow bank switch (see the top of a52sim.py): it tracks
-- the bank as a52map_sc_bank() does, four banks, bank 3 at power-on. The
-- 6502 is on the bus every cycle, so the taps count cycles; ANTIC's DMA
-- reads count too (the time passes all the same).
if cartlag > 0 and _G.__lagtaps == nil then
  local bank, owed, held = 3, 0, 0xFF
  _G.__lagged = 0
  local function switch(off)
    local o, nb = off - 0x4000, 3
    if (o & 0x20) == 0 then
      if (o & 0x10) ~= 0 then nb = (bank & 0x0C) | ((o & 0x0C) >> 2)
      else nb = (bank & 0x03) | (o & 0x0C) end
      nb = nb & 3
    end
    if nb ~= bank then bank = nb; owed = cartlag end
  end
  _G.__lagtaps = {
    mem:install_read_tap(0x0000, 0xFFFF, "cartlag", function(off, data)
      if owed > 0 then
        owed = owed - 1
        if off >= 0x4000 and off < 0xC000 then
          _G.__lagged = _G.__lagged + 1
          return held                       -- what the cart still drives
        end
        return
      end
      if off >= 0x4000 and off < 0xC000 then
        held = data
        if off >= 0xBFC0 then switch(off) end
      end
    end),
    -- (no R/W on the edge: a store there is a read to the cart)
    mem:install_write_tap(0x0000, 0xFFFF, "cartlagw", function(off, data)
      if owed > 0 then owed = owed - 1
      elseif off >= 0xBFC0 and off < 0xC000 then switch(off) end
    end) }
end
if _G.__a52sim then return end
_G.__a52sim = emu.add_machine_frame_notifier(function()
  frames = frames + 1
  if frames > 60 * %d then
    if hwtaps ~= nil then hwtap(false) end
    manager.machine:exit()
  end
  if pcdump > 0 then
    print(string.format("PC %%04X", manager.machine.devices[":maincpu"].state["PC"].value))
    pcdump = pcdump - 1
    if pcdump == 0 then manager.machine:exit() end
    return
  end
  local now = mem:read_u8(1) * 256 + mem:read_u8(2)
  if not started then
    -- until the game has started: the first step may be the test hook,
    -- poked every frame until the game answers $A5
    local s = steps[1]
    if s ~= nil and s[1] == "test" then
      local h0 = mem:read_u8(s[2])
      if h0 == 0xA5 and asked then started = true; i = 2
      elseif not asked and mem:read_u8(s[2] + 1) == 0xC3 then
        -- the game asks (test.c's test_check): the scene, its argument
        mem:write_u8(s[2] + 2, s[3]); mem:write_u8(s[2] + 3, s[4])
        mem:write_u8(s[2], 0x5A)
        asked = true
        return
      else return end
    elseif frames > 60 * 25 then started = true
    else return end
  end
  if #bgw > 0 then
    local t = {}
    for _, a in ipairs(bgw) do t[#t + 1] = string.format("%%d", mem:read_u8(a)) end
    local v = table.concat(t, " ")
    if v ~= bgw_last then print("BGWATCH " .. now .. " m" .. frames .. " " .. v); bgw_last = v end
  end
  while i <= #steps do
    local s = steps[i]
    if s[1] == "pots" then
      pots(s[2], s[3]); i = i + 1
    elseif s[1] == "hwtap" then
      hwtap(s[2] == "on"); i = i + 1
    elseif s[1] == "bgwatch" then
      bgw = s[2]; bgw_last = ""; i = i + 1
    elseif s[1] == "wait" then
      if wait_until == nil then wait_until = now + s[2] end
      if ((now - wait_until) & 0xFFFF) < 0x8000 then wait_until = nil; i = i + 1 else return end
    elseif s[1] == "poke" then
      mem:write_u8(s[2], s[3]); i = i + 1
    elseif s[1] == "mwait" then
      if swap_until == nil then swap_until = frames + s[2] end
      if frames >= swap_until then swap_until = nil; i = i + 1 else return end
    elseif s[1] == "until" then
      if wait_until == nil then wait_until = now + s[4] end
      if mem:read_u8(s[2]) == s[3] then wait_until = nil; i = i + 1
      elseif ((now - wait_until) & 0xFFFF) < 0x8000 then
        print("UNTIL ran out: " .. s[2]); wait_until = nil; i = i + 1
      else return end
    elseif s[1] == "snap" then
      manager.machine.video:snapshot()
      print("SNAP " .. s[2] .. " game frame " .. now .. " mame frame " .. frames)
      local f = io.open(out .. "/snaps.txt", "a"); f:write(s[2] .. "\\n"); f:close()
      i = i + 1
      return
    elseif s[1] == "dump" then
      local f = io.open(s[4], "wb")
      for a = s[2], s[3] do f:write(string.char(mem:read_u8(a))) end
      f:close(); i = i + 1
    elseif s[1] == "type" then
      manager.machine.natkeyboard:post(s[2]); i = i + 1
    elseif s[1] == "trace" then
      if s[2] == "off" then manager.machine.debugger:command("trace off")
      else manager.machine.debugger:command("trace " .. s[2] .. ",0,noloop") end
      i = i + 1
    elseif s[1] == "pc" then
      pcdump = s[2]; i = i + 1; return
    elseif s[1] == "swaps" then
      -- N MAME frames later (the game's clock stops when CONFIG takes over): the cart's swaps
      if swap_until == nil then swap_until = frames + s[2] end
      if frames >= swap_until then
        print("SWAPS " .. manager.machine.output:get_value("fujinet_swaps")); swap_until = nil; i = i + 1
      else return end
    elseif s[1] == "pad" then
      pad(s[2]); i = i + 1
    elseif s[1] == "wcount" then
      if watch_until == nil then
        watch_until = now + s[2]
        _G.__wc = 0
        _G.__wtap = mem:install_write_tap(s[3], s[3], "wc", function() _G.__wc = _G.__wc + 1 end)
      end
      if ((now - watch_until) & 0xFFFF) < 0x8000 then
        print(string.format("WCOUNT %%d stores %%d frames", _G.__wc, s[2]))
        _G.__wtap:remove(); _G.__wtap = nil
        watch_until = nil; i = i + 1
      else return end
    elseif s[1] == "burst" then
      -- a snapshot every MAME frame for N frames (OUTDIR/PREFIX-nnn.png)
      _G.__burst = (_G.__burst or 0) + 1
      manager.machine.video:snapshot()
      local f = io.open(out .. "/snaps.txt", "a"); f:write(string.format("%%s-%%03d\\n", s[3], _G.__burst)); f:close()
      if _G.__burst >= s[2] then _G.__burst = nil; i = i + 1 end
      return
    elseif s[1] == "wpc" then
      if watch_until == nil then
        watch_until = now + s[2]
        local cpu = manager.machine.devices[":maincpu"]
        _G.__wptap = mem:install_write_tap(s[3], s[3], "wpc", function(o, d)
          local sp = cpu.state["SP"].value & 0xFF
          local t = {}
          for k = 1, 8 do t[#t + 1] = string.format("%%02X", mem:read_u8(0x100 + ((sp + k) & 0xFF))) end
          print(string.format("WPC %%04X %%02X at %%d stack %%s", cpu.state["PC"].value, d,
            mem:read_u8(1) * 256 + mem:read_u8(2), table.concat(t, " "))) end)
      end
      if ((now - watch_until) & 0xFFFF) < 0x8000 then
        _G.__wptap:remove(); _G.__wptap = nil; watch_until = nil; i = i + 1
      else return end
    elseif s[1] == "watch" then
      if watch_until == nil then watch_until = now + s[2]; watch_last = "" end
      local t = {}
      for _, a in ipairs(s[3]) do t[#t + 1] = string.format("%%d", mem:read_u8(a)) end
      local v = table.concat(t, " ")
      if v ~= watch_last then print("WATCH " .. now .. " " .. v); watch_last = v end
      if ((now - watch_until) & 0xFFFF) < 0x8000 then watch_until = nil; i = i + 1 else return end
    elseif s[1] == "peek" then
      local t = {}
      for k = 0, s[4] - 1 do t[#t + 1] = string.format("%%02X", mem:read_u8(s[3] + k)) end
      print("PEEK " .. s[2] .. " " .. table.concat(t, " ") .. "  (mame frame " .. frames .. ")")
      i = i + 1
    end
  end
  if hwtaps ~= nil then hwtap(false) end
  if _G.__lagged ~= nil then print("CARTLAG " .. _G.__lagged .. " stale reads") end
  manager.machine:exit()
end)
""" % (out, SECS))
    luafile = os.path.join(out, "scenario.lua")
    open(luafile, "w").write("\n".join(lua))
    snapdir = os.path.join(out, "raw")
    subprocess.run(["rm", "-rf", snapdir, os.path.join(out, "snaps.txt")])
    cfg = os.path.join(out, "cfg")
    system = os.environ.get("A52SIM_SYSTEM", "a5200")
    cmd = ["./a5200", system, "-rompath", ROMS, "-cartslot", "fujinet", "-cart", os.path.abspath(disk),
           "-video", "none", "-sound", "none", "-nothrottle", "-snapshot_directory", snapdir,
           "-cfg_directory", cfg, "-nvram_directory", cfg,
           "-autoboot_script", luafile, "-skip_gameinfo"]
    if os.environ.get("A52SIM_THROTTLE"):  # real time (a live server's clock)
        cmd.remove("-nothrottle")
    if any(x[0] == "trace" for x in steps):
        cmd[2:2] = ["-debug", "-debugger", "none"]
    if os.environ.get("A52WAV"):        # record the sound: A52WAV=out.wav
        i = cmd.index("-sound")
        cmd[i + 1] = "auto"
        cmd += ["-wavwrite", os.path.abspath(os.environ["A52WAV"])]
    env = dict(os.environ)
    env.setdefault("FUJINET_TCP", "127.0.0.1:1")
    env.setdefault("SDL_VIDEODRIVER", "dummy")
    r = subprocess.run(cmd, cwd=MAME, capture_output=True, text=True, timeout=SECS + 300, env=env)
    for line in r.stdout.splitlines():
        if line.startswith(("PEEK", "SNAP", "PC ", "PAD", "WATCH", "WCOUNT", "SWAPS", "UNTIL", "WPC", "CARTLAG",
                            "HWTAP", "BGWATCH", "[LUA")):
            print(line)
    if r.returncode:
        print(r.stdout[-2000:], r.stderr[-2000:])
    names = []
    if os.path.exists(os.path.join(out, "snaps.txt")):
        names = open(os.path.join(out, "snaps.txt")).read().split()
    sd = os.path.join(snapdir, system)
    shots = sorted(os.listdir(sd)) if os.path.isdir(sd) else []
    for n, f in zip(names, shots):
        os.replace(os.path.join(sd, f), os.path.join(out, n + ".png"))
        print(os.path.join(out, n + ".png"))


if __name__ == "__main__":
    main()
