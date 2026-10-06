-- Through creation with the first choice at every step, then to the
-- Effects page.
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
  press("A") wait(60)
  press("R") wait(30)                       -- the Effects page
  shot("start")
  local function addEffect(category, index)
    press("START") wait(20)
    press("UP") press("A") wait(20)          -- Add Effect
    press("DOWN", category) press("A") wait(20)
    press("DOWN", index) press("A") wait(20)
  end
  addEffect(0, 3)                            -- Exhaustion
  shot("exhaustion1")
  for _ = 1, 2 do
    addEffect(0, 3)                          -- already active: its row menu
    press("A") wait(20)                      -- Edit
    press("A") wait(20)                      -- Add a level
  end
  shot("exhaustion3")
  addEffect(0, 8)                            -- Paralyzed
  addEffect(0, 13)                           -- Stunned
  shot("paralyzed-stunned")
  addEffect(1, 2)                            -- Cover
  shot("cover-variants")
  press("DOWN") press("A") wait(20)          -- Three-Quarters
  shot("cover-three-quarters")
  addEffect(1, 2)
  press("A") wait(20)                        -- Half
  shot("cover-half")
  press("DOWN", 2)                           -- the Paralyzed row
  press("A") wait(20)
  shot("paralyzed-menu")
  press("A") wait(20)                        -- Remove Effect
  shot("paralyzed-removed")
  press("UP")                                -- the Exhaustion row
  press("A") wait(20)
  press("DOWN") press("A") wait(20)          -- Remove Effect
  shot("exhaustion2")
end)
