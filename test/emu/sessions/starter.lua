-- A starter save from dist/saves (make emu SESSION=starter loads
-- "Wizard 20.sav"): the splash lists it, and it opens on its pages.
-- mgba-headless doesn't load <rom>.sav as the desktop app does: load it
-- and restart.
local loaded = false
callbacks:add("frame", function()
  if loaded then return end
  loaded = true
  emu:loadSaveFile("build/emu/starter/statsheet.sav", true)
  emu:reset()
end)

run(function()
  wait(300)
  shot("splash")
  press("A") wait(600)  -- the save's row comes first (it loads in ~9 s)
  shot("stats")
  press("R") wait(30)
  shot("features")
  press("R") wait(30)
  shot("effects")
  press("R") wait(30)
  shot("spells")
  press("R") wait(30)
  shot("items")
end)
