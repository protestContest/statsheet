-- Through creation (Wizard, Acolyte, Aasimar), then pools on the Features
-- page: spend Arcane Recovery from its Edit entry, use Healing Hands until
-- it refuses, and see what each rest refills.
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
  for _ = 1, 4 do press("DOWN") wait(5) end -- Arcane Recovery (Level 1's)
  press("A") wait(20)                       -- its Edit
  shot("recovery-prompt")
  press("LEFT") press("A") wait(20)         -- 0 left
  shot("recovery-spent")
  for _ = 1, 5 do press("DOWN") wait(5) end -- Aasimar (Healing Hands), an origin card
  press("A") wait(20)
  shot("hands-menu")
  press("A") wait(30)                       -- Use: its menu
  press("A") wait(40)                       -- Healing Hands
  shot("hands-roll")
  press("B") wait(30)
  shot("hands-used")
  press("A") wait(20) press("A") wait(30)   -- Use again
  press("A") wait(30)                       -- Healing Hands
  shot("hands-refused")
  press("A") wait(30)                       -- dismiss the alert
  local function health(index)
    press("START") wait(30)
    press("DOWN", 2) press("A") wait(20)    -- Health
    press("DOWN", index) press("A") wait(30)
  end
  health(3)                                 -- Short Rest: its checklist
  shot("short-checklist")                   -- (Arcane Recovery is spent)
  press("START") press("A") wait(30)        -- Done
  shot("after-short")
  health(4)                                 -- Long Rest
  shot("long-confirm")
  press("LEFT") press("A") wait(30)         -- Rest
  shot("long-checklist")
  press("START") press("A") wait(30)        -- Done
  shot("after-long")
end)
