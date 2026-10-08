-- Combat mode: Begin Combat (Initiative), the turn checklist, Dodge from
-- the Action list, and End Combat removing Dodging.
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
  press("A") wait(40)                       -- OK
  combat(0)                                 -- Take Turn
  shot("turn")
  press("DOWN") press("A") wait(30)         -- Action: the list
  shot("action-list")
  for _ = 1, 4 do press("DOWN") wait(5) end
  press("A") wait(40)                       -- Dodge
  shot("dodged")
  press("B") wait(30)
  press("R") wait(30)                       -- the Effects page
  shot("effects")
  combat(4)                                 -- End Combat (after Defend, React)
  shot("ended")
end)
