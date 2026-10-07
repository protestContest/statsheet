-- Through creation, then attacks from the Combat menu: the list, an attack
-- roll, and its damage roll with the damage type on the row.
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
  press("R") wait(20) press("R") wait(30)   -- the Items page: add a Dagger
  press("START") wait(30)
  press("UP") press("A") wait(20)           -- Add Item
  press("A") wait(20)                       -- Weapons
  for _ = 1, 3 do press("DOWN") wait(5) end -- Battleaxe, Blowgun, Club, Dagger
  press("A") wait(20)
  press("A") wait(20)                       -- the plain one
  press("A") wait(20)                       -- Free
  press("START") wait(20)
  press("DOWN") press("A") wait(20)          -- Combat
  press("DOWN") press("A") wait(20)          -- Attack
  shot("attack-list")
  press("A") wait(40)                        -- the first attack
  shot("attack-roll")
  press("A") wait(90)                        -- Roll
  shot("attack-rolled")
  press("RIGHT") press("A") wait(40)         -- Hit
  shot("damage-roll")
  press("UP", 2) press("A") wait(10)         -- into the rows
  press("RIGHT") press("A") wait(10)         -- the die
  press("RIGHT", 6) press("A") wait(20)      -- d100: the box grows
  shot("damage-d100")
  press("LEFT", 2) press("A") wait(20)       -- the type's menu
  press("UP", 4) wait(10)
  shot("damage-type-menu")
  press("A") wait(20)                        -- Fire
  shot("damage-fire")
  press("B") press("DOWN", 2) wait(10)
  press("A") wait(90)                        -- Roll
  shot("damage-rolled")
end)
