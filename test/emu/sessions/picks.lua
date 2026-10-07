-- Creation's Features step as Level 1's tree: headers, folded single-row
-- cards, a skill ^Choose, the cantrip picker, and the background's ability
-- increases.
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
  shot("features")                          -- the cursor on the first row to do
  press("A") wait(150)                      -- Cantrips: the picker
  shot("cantrips")
  press("A") wait(20) press("DOWN") press("A") wait(20)
  press("DOWN") press("A") wait(20)         -- three: the cursor jumps to Done
  press("A") wait(60)                       -- Done
  shot("cantrips-done")
  press("DOWN", 6) wait(10)
  shot("scrolled")
end)
