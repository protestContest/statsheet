-- Armor as data: add Leather Armor and a Shield from Add Item, equip them,
-- and watch AC follow.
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
  press("R") wait(20) press("R") wait(30)   -- the Items page
  shot("items")
  local function addArmor(index)
    press("START") wait(30)
    press("UP") press("A") wait(20)         -- Add Item
    press("DOWN") press("A") wait(20)       -- Armor
    for _ = 1, index do press("DOWN") wait(5) end
    press("A") wait(20)                     -- the armor
    press("A") wait(20)                     -- the plain one
    press("A") wait(20)                     -- Free
  end
  addArmor(5)                               -- Leather Armor
  local function equipLast(key)
    press(key) wait(10)                     -- the newest item, at the bottom
    press("A") wait(20)
    press("A") wait(30)                     -- Equip
  end
  equipLast("UP")                           -- from the top, wrapping
  shot("leather")                           -- AC 11 + DEX
  addArmor(10)                              -- Shield
  equipLast("DOWN")                         -- below the Leather Armor
  shot("shield")                            -- +2
end)
