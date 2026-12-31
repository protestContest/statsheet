# Statsheet

![Screenshot 1](https://github.com/protestContest/statsheet/blob/main/support/statsheet-0.png?raw=true)
![Screenshot 2](https://github.com/protestContest/statsheet/blob/main/support/statsheet-1.png?raw=true)

A D&D 5e (2024) character sheet for the Game Boy Advance, built for a wizard. It keeps
every stat, runs the game's flows (rolls, attacks, casting, damage, rests, leveling up),
and lets items, spells, features and effects change those flows through cards. Cards
are packed into the ROM, or scanned from NFC tags with a link-cable reader.

## Building

Requires the ARM EABI toolchain (`arm-none-eabi-gcc`) and Python 3.

```sh
make        # build the ROM to dist/statsheet.gba
make test   # run the engine tests (needs Docker); TESTS="name ..." picks some.
            # Also writes starter saves to dist/saves/
make emu SESSION=boot  # run the ROM in headless mGBA under a script (needs Docker)
make lint   # check every card's stack effects
make run    # build and open the ROM (macOS)
make clean  # remove build/ and dist/, any saves there included
```

## Layout

```
src/            engine: statlang interpreter, stats, cards, instances, flows, save
  kit/          framework: memory, strings, vecs, hashmap, text, canvas, input, resources
  views/        UI: pages, dialogs, menus, the roll dialog
  sys/          startup code and link script
inc/            headers
res/            resources: cards, stat formulas (Stats.txt), sprites, fonts
test/           the engine test harness (see test/README.md)
tools/
  rmake/        resource packer (cards, stats, images)
  romfix/       writes a valid ROM header
  lintcards.py  card stack-effect linter
  cardcheck.py  checks that every card packs and unpacks unchanged
  savecheck.py  checks that old saves still find their cards and stats
  gensymbols.py adds new names to res/symbols.txt
  sideload.py   adds test cards to a copy of the ROM
hardware/       the NFC card reader and write station
support/        docs
```

## Docs

| Doc | Covers |
|---|---|
| `support/model.md` | the game model: instances, context, flows, cards |
| `support/card authoring.md` | how to write a card, and the exact reference for keys, hooks and traps |
| `support/design.md` | platform and UI: stats, strings, storage, scanning, views |
| `support/statlang.md` | the card language and its host interface |
| `support/card format.md` | the binary card format |
| `support/save format.md` | the save file format, and keeping old saves working |
| `res/symbols.txt`, `inc/cardkeys.h` | the symbol table and the key and hook numbers, for tools that read or write cards |
| `support/res archive.md` | the resource archive format |
| `support/plan.md` | the migration plan to the model, stage by stage |
| `support/Testing.md` | the manual test checklist |
| `support/card tests/` | manual tests, card by card |
| `test/README.md` | the engine test harness |
| `hardware/DESIGN.md` | the card reader hardware and link protocol |

## How the ROM is built

The link script, `src/sys/gba_cart.ld`, lays out ROM, IWRAM and EWRAM and adds one
custom section, `.res`, for packed resources. `src/sys/gba_crt0.s` sits at the start of
ROM: it holds space for the header, sets up the machine, calls `main()`, and provides
the BIOS calls.

The Makefile compiles each source file, links an ELF, strips it to a binary, and runs
`romfix` to write the header and pad the ROM. Resources take a separate path: `rmake`
reads `res/Manifest.txt`, transforms each resource (cards, stat formulas, images) and
packs them into one archive, which becomes the `.res` section.

## Stats

`res/Stats.txt` defines every stat as a statlang formula:

```
PB = Level 1 - 4 / 2 +
SpellSaveDC = 8 SpellMod + PB +
```

Each stat's value is its formula plus an adjustment the player or a card can change.
When a stat changes, every stat that depends on it is recalculated. See
`support/design.md` and `support/statlang.md`.
