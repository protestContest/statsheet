-- Boot to the splash and start a new game.
run(function()
  wait(300)  -- the splash shows before boot finishes
  shot("splash")
  press("A")
  wait(60)
  shot("after-new-game")
end)
