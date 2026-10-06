-- New game: name the character, then look at the creation rail, a picker,
-- and a card's detail.
run(function()
  wait(300)
  press("A")            -- New Game
  wait(60)
  press("DOWN")         -- the keyboard's Q
  press("A")            -- type it
  press("START")        -- done
  wait(60)
  shot("rail")
  press("A")            -- the next step (Class)
  wait(60)
  shot("picker")
  press("SELECT")       -- the highlighted card's detail
  wait(30)
  shot("detail")
  press("B")
  wait(30)
  shot("after-detail")
end)
