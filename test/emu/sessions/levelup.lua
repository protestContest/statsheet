-- Level up from a new Wizard: the level's tree with its Stats node, a
-- recurring spell row, and cancelling back to the checkpoint.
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
  shot("start")
  local function levelUp()
    press("START") wait(30)
    press("DOWN", 3) press("A") wait(20)    -- System
    press("DOWN") press("A") wait(20)       -- Level Up
    press("LEFT") press("A") wait(90)       -- confirm
    press("A") wait(30)                     -- Magic Initiate's level-up reminder
  end
  levelUp()
  shot("level2")
  press("B") wait(30)                       -- leave the checklist
  shot("cancel-confirm")
  press("LEFT") press("A") wait(90)         -- Cancel Level Up
  shot("cancelled")
  levelUp()
  press("A") wait(150)                      -- Wizard Spells: the picker
  shot("learn")
  press("A") wait(20) press("DOWN") press("A") wait(20)
  press("A") wait(60)                       -- Done
  shot("learned")
  press("START") press("A") wait(60)        -- the checklist's Done
  shot("level2-done")
end)
