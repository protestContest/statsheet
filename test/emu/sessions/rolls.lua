-- Through creation, then rolls: Bless on the Effects page, a skill check
-- with its d4, an edit, and the result.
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
  press("START") wait(20)
  press("UP") press("A") wait(20)            -- Add Effect
  press("DOWN") press("A") wait(20)          -- Other
  press("A") wait(30)                        -- Bless
  press("START") wait(20)
  press("A") wait(20)                        -- Dice Check
  press("A") wait(20)                        -- Skill Check
  press("DOWN", 6) press("A") wait(40)       -- Acrobatics
  shot("check-open")
  press("UP", 3) wait(10)                    -- the groups box
  press("A") wait(10)                        -- into the groups
  press("RIGHT", 2) press("A") wait(10)      -- the 1d20 row's modifier
  press("RIGHT") press("A") wait(20)         -- +1
  shot("check-edited")
  press("B") wait(10)
  press("DOWN", 3) wait(10)                  -- the Roll button
  press("A") wait(90)
  shot("check-rolled")
  press("A") wait(30)
  press("START") wait(20)
  press("A") wait(20)                        -- Dice Check
  press("DOWN") press("A") wait(20)          -- Saving Throw
  press("A") wait(40)                        -- STR
  shot("save-open")
  press("A") wait(90)                        -- Roll
  shot("save-rolled")
  press("LEFT") press("A") wait(40)          -- Heroic Inspiration
  shot("save-inspired")
  press("A") wait(90)                        -- Roll again
  shot("save-rerolled")
  press("A") wait(30)
end)
