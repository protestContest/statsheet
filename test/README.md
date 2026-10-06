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
- **Dialogs are scripted.** `RunConfirm`, `RunMenu` (any menu, recognized by its
  view), `RunMultiChoose`, `RunNumberPrompt` and `RunKeyboard` take their answers
  from `Answer(n)`, in order. With nothing queued a dialog fails the test, unless
  the test called `Lenient(true)` (then: no, the first item, cancel). Any other
  modal view is dismissed at once. Every prompt and alert goes to a transcript
  (`Transcript("text")`, `PrintTranscript()`).
- **Known bugs** are `KNOWN_FAIL(name, "bug", "expected message")` tests: they pass
  while the bug reproduces with that message, and report FIXED once it doesn't;
  then turn them into `TEST`s.

## The tests

| File | Covers |
|---|---|
| tests/baseline.c | every card loads; adding and removing every feature, effect, item and spell restores every stat (with a list of known exceptions) |
| tests/saves.c | a character saved by one process loads identically in another |
| tests/bugs.c | reproductions of BUGS.md items |
| tests/smoke.c | the engine boots |
