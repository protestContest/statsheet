# Engine tests

`make test` runs the engine core (everything in `src/` except `main.c`) as a 32-bit
ARM Linux program in a Docker container, against the real packed cards in
`build/Resources`, then runs the card linter. Statlang keeps pointers in 32-bit
values, so the tests need a 32-bit target; the container (test/Dockerfile) provides
one through Docker's ARM emulation. The first run builds the image.

```sh
make test                          # every test
make test TESTS="save_round_trip"  # some tests
make test VERBOSE=1                # list every result, print transcripts of failures
```

## How it works

- **The GBA's memory map** is recreated at the same addresses (test/host/platform.c),
  so the kit's canvas, text, sprite and input code runs unchanged against plain
  memory. The BIOS calls are C (test/host/bios.c).
- **Each test runs in its own process,** forked from a booted engine, so a crash or
  a failed assert ends only that test. `Isolated(fn, arg)` does the same inside a
  test (the round-trip tests run each card that way).
- **Dialogs are scripted.** `RunConfirm`, `RunButtons`, `RunMenu` (any menu, recognized by its
  view), checklists (each answer runs a row, until one closes it), `RunMultiChoose`,
  `RunNumberPrompt` and `RunKeyboard` take their answers from `Answer(n)`, in order;
  -1 is [B]. With nothing queued a dialog fails the test, unless the test called
  `Lenient(true)` (then: no, the last button, the first item, a checklist's Done, cancel). Any other
  modal view is dismissed at once.
- **Rolls are scripted too.** The roll dialog's answer picks among its offers, then
  Roll (while a die is unrolled) or the verdicts (Fail/Pass, Miss/Hit) or OK; the
  default rolls, then takes the suggested verdict. Each state of the roll goes to the
  transcript as `roll <title>: <groups> | <dice> | <flags>`, each button row as
  `<title> buttons: [..] [..]`; `RollAs(n)` makes the next roll's dice land on n. Every prompt and alert goes to a transcript
  (`Transcript("text")`, `PrintTranscript()`).
- **Known bugs** are `KNOWN_FAIL(name, "bug", "expected message")` tests: they pass
  while the bug reproduces with that message, and report FIXED once it doesn't;
  then turn them into `TEST`s.

## The tests

| File | Covers |
|---|---|
| tests/baseline.c | every card loads; adding and removing every feature, effect, item and spell restores every stat (with a list of known exceptions) |
| tests/saves.c | a character saved by one process loads identically in another; an old save (`saves/v1.sav`) loads whole |
| tests/data.c | untrusted data: scanned card payloads and save memory |
| tests/execution.c | code runs as its own instance; two-phase removal |
| tests/instances.c | the instance store, `unique`/`many`, variants |
| tests/pools.c | pools, rests, list slots |
| tests/rolls.c | the roll flow, riders, damage types per die |
| tests/damage.c | damage and healing to you, temporary HP, death saves |
| tests/statlang.c, tests/kit.c | language and kit edge cases |
| tests/bugs.c | reproductions of BUGS.md items |
| tests/smoke.c | the engine boots |

`make test` then runs the card linter; `tools/cardcheck.py`, which packs every
card alone (as for a tag), compares it with the ROM's copy, and checks that the
disassembled text packs back to the same bytes; and `tools/savecheck.py`, which lists
the card, state slot and stat names the working tree loses from the last commit.

## Emulator sessions

`make emu SESSION=name` runs the real ROM in mGBA's headless frontend, built from
source with Lua scripting (test/emu/Dockerfile; the release builds have no headless
frontend), under the script `test/emu/sessions/name.lua`. Each session starts with
fresh save memory and writes its screenshots, its log, and `sheet.png` (every
screenshot tiled in order) to `build/emu/name/`.

A session is a sequence of steps, run one frame at a time (test/emu/session.lua):

```lua
run(function()
  wait(90)          -- frames (60 per second)
  shot("splash")    -- build/emu/<session>/splash.png
  press("A")        -- a quick press; press("DOWN", 3) presses three times
  hold("UP", 30)    -- hold for 30 frames
end)
```

The mGBA scripting API (`emu:read16(addr)`, `emu:readRegister("pc")`, …) is available
too: https://mgba.io/docs/scripting.html.
