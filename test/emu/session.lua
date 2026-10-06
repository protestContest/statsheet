-- The session library: loaded before a session script, which calls run(fn).
-- fn runs as a coroutine resumed once per frame, so it reads as a sequence
-- of steps: wait(frames), press("A"), hold("UP", frames), shot("name").

local KEYS = { A = 0, B = 1, SELECT = 2, START = 3, RIGHT = 4, LEFT = 5,
  UP = 6, DOWN = 7, R = 8, L = 9 }
local OUT = os.getenv("EMU_OUT") or "."
local co

function wait(frames)
  for _ = 1, frames or 1 do coroutine.yield() end
end

-- hold keys down for some frames, then release and let the game settle
function hold(names, frames)
  local mask = 0
  for name in string.gmatch(names, "%S+") do
    mask = mask | (1 << assert(KEYS[name], "no key " .. name))
  end
  emu:setKeys(mask)
  wait(frames or 2)
  emu:setKeys(0)
  wait(10)
end

-- a quick press; press("DOWN", 3) presses three times
function press(names, times)
  for _ = 1, times or 1 do hold(names, 2) end
end

function shot(name)
  emu:screenshot(OUT .. "/" .. name .. ".png")
  console:log("shot " .. name)
end

function run(fn)
  co = coroutine.create(fn)
  callbacks:add("frame", function()
    local ok, err = coroutine.resume(co)
    if not ok then
      console:error(err)
      os.exit(2)
    end
    if coroutine.status(co) == "dead" then os.exit(0) end
  end)
end
