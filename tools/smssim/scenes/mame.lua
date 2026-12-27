-- mame.lua -- rig.sh with MACHINE=sms: a round of three holes played by
-- itself in MAME, a picture every ten seconds, and what the link needed
local mem = manager.machine.devices[":maincpu"].spaces["program"]
local pad = {}
for tag, port in pairs(manager.machine.ioport.ports) do
    for name, field in pairs(port.fields) do pad[#pad + 1] = { tag, name, field } end
end
local syms = {}
for line in io.lines(os.getenv("MAP")) do
    local name, addr = line:match("^(_[%w_]+)%s+= %$(%x%x%x%x)")
    if name then syms[name] = tonumber(addr, 16) end
end
local function peek(name) return mem:read_u8(syms[name]) end
local button
for _, one in ipairs(pad) do
    if one[1]:find("ctrl1") and one[2]:find("Button 1") then button = one[3] end
end
local frame, begun, over = 0, 0, 0
_G.keep = emu.add_machine_frame_notifier(function()
    frame = frame + 1
    if frame < 900 then return end              -- (the BIOS)
    if frame == 900 then manager.machine.video:snapshot() end
    if frame == 960 then
        button:set_value(1)             -- (PLAY or WATCH: PLAY)
    elseif frame == 966 then
        button:set_value(0)
    elseif frame == 1100 then
        mem:write_u8(syms["_play_auto"], 2)
        button:set_value(1)
    elseif frame == 1106 then
        button:set_value(0)
    end
    if frame % 600 == 0 then manager.machine.video:snapshot() end
    if begun == 0 and peek("_st") == 1 then begun = frame end
    if begun > 0 and over == 0 and peek("_st") == 3 then over = frame end
    if (over > 0 and frame == over + 60) or frame == 20000 then
        manager.machine.video:snapshot()
        print(string.format("mame: begun at %d, over at %d, resyncs %d", begun, over, peek("_net_resyncs")))
        manager.machine:exit()
    end
end)
