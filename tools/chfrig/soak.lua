-- soak.lua -- a whole round, the hole's screen recorded every STEP frames once
-- the client's pass is over (soak.sh). TESTHK+3 = PLAY: 2 has the test image
-- play the shots and pass the scorecards by itself, 0 leaves them to the shot
-- clock. Ends when the room is back at its waiting room.
if soak == nil then
  soak = {last = 0, phase = -1, hole = 0, over = false}
  wr("TESTHK", PLAY, 3)
end
local phase, shown, hole = rd("ST"), rd("SHOWN"), rd("ST", 3)
if phase ~= soak.phase or hole ~= soak.hole then
  say(string.format("frame %d phase %d hole %d stroke %d bad %d resyncs %d",
      frame(), phase, hole, rd("ST", 19), rd("NBAD"), rd("NRESY")))
  soak.phase = phase; soak.hole = hole
end
if frame() - soak.last >= STEP and resting() then
  soak.last = frame()
  if shown == 2 then record("rec.bin") end
end
if shown == 3 and rd("CPAGE") ~= soak.page then
  soak.page = rd("CPAGE"); snap("card" .. hole .. "_" .. soak.page)
end
if phase == 3 then soak.over = true end
if soak.over and phase == 0 then
  say("round over: bad " .. rd("NBAD") .. " resyncs " .. rd("NRESY"))
  return true
end
return false
