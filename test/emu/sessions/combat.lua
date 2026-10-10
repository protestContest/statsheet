-- Combat mode: Begin Combat (Initiative) lands on the Combat page; Start
-- Turn, the Action list beside the rail, Dodge; End Turn, Defend's list; End
-- Combat lands on Effects, Dodging gone.
run(function()
  wait(300)
  press("A")            -- New Game
  wait(60)
  press("DOWN")         -- the keyboard's Q
  press("A")
  press("START")
  wait(60)
  press("A") wait(30) press("A") wait(30)   -- Class: Wizard
  press("A") wait(30) press("A") wait(30)   -- Background: Acolyte
  press("A") wait(30) press("A") wait(30)   -- Species: Aasimar
  press("A") wait(30)                       -- Languages
  press("A") press("DOWN") press("A")       -- two languages
  press("START") wait(30)                   -- to Done
  press("A") wait(30)                       -- Ability Scores opens
  press("UP") wait(10)                      -- Done, keeping the seed
  press("A") wait(30)
  press("START") wait(10)                   -- Features: Done
  press("A") wait(30)
  press("A") wait(60)                       -- the rail's Done
  local function combat(index)
    press("START") wait(30)
    press("DOWN") press("A") wait(20)       -- Combat
    for _ = 1, index do press("DOWN") wait(5) end
    press("A") wait(60)
  end
  combat(0)                                 -- Begin Combat: Initiative
  shot("initiative")
  press("A") wait(90)                       -- Roll
  press("A") wait(60)                       -- OK: the Combat page
  shot("page")
  press("A") wait(40)                       -- Start Turn: the turn's rows
  shot("turn")
  press("DOWN") wait(30)                    -- Action: its list beside the rail
  shot("action-list")
  press("RIGHT") wait(20)                   -- into the list
  for _ = 1, 4 do press("DOWN") wait(5) end
  press("A") wait(40)                       -- Dodge: Action checked
  shot("dodged")
  press("DOWN") press("DOWN") wait(10)      -- End Turn
  press("A") wait(40)
  press("DOWN") wait(30)                    -- Defend: its list
  shot("defend")
  press("DOWN") press("DOWN") wait(10)      -- End Combat
  press("A") wait(60)                       -- the Effects page, Dodging gone
  shot("ended")
end)
