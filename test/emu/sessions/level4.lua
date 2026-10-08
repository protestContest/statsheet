-- Up to level 4: the Feat row picks Ability Score Improvement, whose row
-- nests under it in the tree.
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
  local function levelUp()
    press("START") wait(30)
    press("DOWN", 3) press("A") wait(20)    -- System
    press("DOWN") press("A") wait(20)       -- Level Up
    press("LEFT") press("A") wait(90)       -- confirm
    press("A") wait(30)                     -- Magic Initiate's level-up reminder
  end
  for _ = 1, 2 do                           -- levels 2 and 3, rows left for later
    levelUp()
    press("START") press("A") wait(60)
  end
  levelUp()
  shot("level4")
  press("A") wait(60)                       -- the first row to do
  shot("feat-picker")
  press("A") wait(60)                       -- Ability Score Improvement
  shot("feat-picked")                       -- its row nests under the Feat
  press("A") wait(30)                       -- its Ability Scores row
  shot("bumps")
  for _ = 1, 3 do press("DOWN") wait(5) end  -- INT
  for _ = 1, 2 do press("RIGHT") wait(5) end -- +2
  shot("bumps-set")
  for _ = 1, 3 do press("DOWN") wait(5) end  -- Done
  press("A") wait(60)
  shot("after-bumps")
  press("START") press("A") wait(60)        -- close the level
  shot("features")
  press("DOWN") wait(5)                     -- the Level 4 row, under the pinned
  press("A") wait(60)                       -- its checklist again
  shot("reopened")                          -- the finished Feat collapsed
  press("UP") wait(5) press("A") wait(30)  -- open it
  shot("expanded")
end)
