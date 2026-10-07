-- A ROM copy with a sideload block (make emu SESSION=sideload builds it
-- from test/cards/sideload.txt): creation, then the 1st-level Learn Spell
-- list ends with the sideloaded Aardvark Ward (cards list in registration
-- order) and has no Shield (the sideloaded Shield is 2nd level).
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
  press("R", 3) wait(30)                    -- the spellbook page
  press("START") wait(20)
  press("UP") press("A") wait(20)           -- Learn Spell
  press("DOWN") press("A") wait(20)         -- 1st level
  press("UP") wait(10)                      -- wraps to the last row
  shot("learn-list")
  press("A") wait(30)                       -- Aardvark Ward
  shot("learned")
end)
