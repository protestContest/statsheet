-- Through creation, then the roll dialog: the check menu, [B] going back one
-- level, an edit, Add Dice and removing a group, Adv, and the roll.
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
  shot("features")                           -- Heroic Inspiration unspent
  press("START") wait(20)
  press("A") wait(20)                        -- Dice Check
  press("A") wait(20)                        -- Skill Check
  press("UP") wait(10)                       -- wraps to the bottom
  shot("check-menu-bottom")
  press("B") wait(20)
  shot("back-to-dice-check")
  press("A") wait(20)                        -- Skill Check again
  press("DOWN") press("A") wait(40)          -- Acrobatics
  shot("check-open")
  press("UP", 3) wait(10)                    -- the groups box
  press("A") wait(10)                        -- into the groups
  press("DOWN") press("A") wait(20)          -- Add Dice
  shot("added")
  press("RIGHT", 3) wait(10)                 -- the new row's X
  shot("on-x")
  press("A") wait(20)                        -- remove it
  shot("removed")
  press("B") wait(10)
  press("DOWN") press("A") wait(20)          -- Adv
  shot("adv")
  press("DOWN", 2) press("A") wait(90)       -- Roll
  shot("rolled")
  press("A") wait(30)
end)
