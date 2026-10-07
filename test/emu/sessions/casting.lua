-- Through creation (Wizard, Acolyte, Aasimar), then casting from the
-- spellbook page: the method menu (slot rows), a cast, and Forget.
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
  press("R", 3) wait(30)                    -- the spellbook page
  shot("spellbook")
  press("START") wait(20)
  press("UP") press("A") wait(20)           -- Learn Spell
  press("DOWN") press("A") wait(20)         -- 1st level
  shot("learn-list")
  press("A") wait(30)                       -- the first one
  shot("learned")
  press("DOWN") wait(10)
  press("A") wait(20)                       -- its menu
  shot("spell-menu")
  press("A") wait(30)                       -- Cast: the method menu
  shot("methods")
  press("A") wait(30)                       -- Level 1: not prepared
  shot("unprepared")
  press("LEFT") press("A") wait(40)         -- Cast
  shot("slot-spent")
  press("A") wait(20) press("DOWN", 2) wait(10)
  shot("forget-row")
  press("A") wait(20)                       -- Forget: the confirm
  shot("forget-confirm")
  press("LEFT") press("A") wait(30)
  shot("forgotten")
end)
