-- Through creation (Wizard, Acolyte, Aasimar), then damage and healing from
-- the Health menu: Necrotic halved by the Aasimar's resistance, temporary
-- HP that don't stack, a drop to 0 and the death-save screen.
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
  press("UP") wait(10)                      -- Features: Done
  press("A") wait(30)
  press("A") wait(60)                       -- the rail's Done
  shot("start")
  local function health(index)
    press("START") wait(30)
    press("DOWN") press("A") wait(20)       -- Health
    press("DOWN", index) press("A") wait(30)
  end
  health(0)                                 -- Take Damage
  press("UP", 2) press("A") wait(30)        -- 10
  press("DOWN", 7) wait(10)
  shot("damage-type")
  press("A") wait(30)                       -- Necrotic: halved
  shot("resisted")
  health(2)                                 -- Temp HP
  press("UP") press("A") wait(30)           -- 5
  shot("temp-5")
  health(2)
  press("RIGHT", 3) press("A") wait(30)     -- 3: the 5 stays
  shot("temp-still-5")
  health(0)
  press("UP", 2) press("A") wait(30)        -- 10, untyped
  press("A") wait(30)
  shot("unconscious")
  press("A") wait(60)                       -- the alert
  shot("death-screen")
  press("A") wait(40)                       -- Roll: the roll dialog
  shot("death-roll")
  press("A") wait(90)
  shot("death-rolled")
  press("A") wait(40)                       -- the verdict
  shot("death-tally")
  press("START") wait(20) press("A") wait(40)  -- Stabilize
  shot("stable")
  press("START") wait(20) press("DOWN", 2) press("A") wait(40)  -- Exit
  shot("after-exit")
end)
