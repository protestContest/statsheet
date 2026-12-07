# Save Format

The cartridge's battery SRAM as the app writes it (src/save.c): one shared
pool of scanned cards, then any number of characters. Enough to read and
write a save byte for byte; what the values mean is in "model.md" ("The
save", "Instances") and "card authoring.md" (§D state, §I stats).

As a file it's the `.sav` mGBA loads from the ROM's folder: `<rom name>.sav`,
exactly 32 KB. The build writes starter saves, one character each, to
`dist/saves/` (`make test`, test/tests/savesize.c). The app rewrites it every 30 seconds
of play, so a tool should change a save only while the game isn't running.

## Conventions

- Little-endian; no alignment anywhere (fields follow each other byte by byte).
- **Hash:** djb2 over bytes: `h = 5381; for each byte b: h = h * 33 + b` (u32,
  wrapping). A **name hash** is that over a string's bytes, without the NUL;
  card ids, stat ids, slot names, variants and string values are all name
  hashes. Checksums are the same hash over raw bytes.
- **LZSS:** the GBA BIOS LZ77 stream (SWI 11h): a u32 header `rawLength << 8 |
  0x10`, then groups of a flag byte and up to eight blocks, the flag's bits
  MSB first: 0 is one literal byte; 1 is two bytes, `(length - 3) << 4 |
  disp >> 8` then `disp & 0xFF`, copying length bytes from `disp + 1` back
  in the output. Any stream that decodes right will do.

## The image

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | magic `BSQ3` |
| 4 | … | the card pool |
| … | … | the records, back to back |
| … | 2 | terminator: u16 0 |

The image is 32,768 bytes. A save writes the magic through the terminator
and leaves the bytes after it as they were: stale data, or 0xFF on a fresh
chip. Readers stop at a length of 0 or 0xFFFF, at a record that would run
past 32 KB, or at one shorter than its header. Any other magic reads as no
saves, and the next save writes a fresh image over it.

## The card pool

The cards the player scanned, stored once for every character. Boot defines
them after the ROM's (a card the ROM already has stays the ROM's).

| Size | Field |
|---|---|
| 4 | block count n; when 0, the pool ends here |
| 4 | raw length |
| 4 | compressed length: the whole stream, its 4-byte header included |
| 4 | checksum: the hash of those compressed-length bytes |
| compressed length | the LZSS stream of the raw bytes; its header's size is the raw length |

The raw bytes are the n blocks back to back, each a u32 length and a card
payload ("card format.md": version byte, card count, the cards), unwrapped.

Caps: raw length at most 64 KB, compressed length at least 4, a block at
most 16 KB. A pool whose header is out of range ends the walk (no records
load); one whose checksum or stream header disagrees loads as empty, and
the records after it still walk.

## Records

One per character, in the order they were created:

| Size | Field |
|---|---|
| 2 | record length, header included |
| 1 | version: 1 |
| 16 | name: up to 15 bytes, NUL-padded |
| 4 | checksum: the hash of the payload (the record's bytes after this field) |
| … | payload |

The header is 23 bytes. The splash lists every record; one whose version
isn't the app's, or whose checksum fails, refuses to load but keeps its
bytes when other characters save.

## The payload

Four sections, in this order.

### Strings

| Size | Field |
|---|---|
| 2 | count |
| … | each a NUL-terminated text (at most 127 bytes are kept) |

The texts behind the string hashes the instances hold (variants and state
values) that the ROM's tables don't already have, such as a variant made at
runtime ("Level 4") or a chosen skill's name. Load interns each one, so its
hash shows as text again. A hash with no text anywhere still works but
shows as a number. The save writes every such text once, in instance order.

### Stats

| Size | Field |
|---|---|
| 2 | count |
| 4 + 4 | each: stat id (the name hash, e.g. of `"INTBase"`), adjustment (i32) |

Only stats whose adjustment isn't 0, in `res/Stats.txt` order. A stat's
value is its default or formula (`res/Stats.txt`) plus the adjustment: this
is where everything the character's cards and the player have done to a
stat lives (an ASI's +2, spent slots, Gold, HP). An unknown id is ignored.

### Proficiencies

| Size | Field |
|---|---|
| 1 | count |
| 1 | each: kind (0 Skill, 1 Save, 2 Weapon, 3 Armor, 4 Tool, 5 Language, 6 Mastery, 7 Check) |
| … | name, NUL-terminated text (at most 63 bytes are kept) |
| 1 + 1 | proficiency grants, expertise grants |
| 1 | hand offset (i8) |

The proficiency set (model.md "Proficiencies"), in the order the rows were made.
The name is always text, so a name the ROM doesn't know (a homebrew tool) comes back
as itself. A row's tier is 2 with any expertise grant, else 1 with any proficiency
grant, else 0, plus the offset, clamped to 0–2. Rows with all three zero aren't
written. A tool may write rows here for a test character; load reads them before
building it.

### Instances

| Size | Field |
|---|---|
| 4 | next id: the next instance gets this id; ids are never reused |
| 2 | count |
| … | the instances, in id order |

Each instance:

| Size | Field |
|---|---|
| 1 | kind: `F` `E` `S` `I` (ASCII) |
| 4 | def: the card's name hash |
| 4 | id |
| 4 | source: the id of the instance that brought it (its granter, its container), 0 for none |
| 4 | variant: a name hash, 0 for none |
| 2 | flags |
| 2 | count: a stack's size (items, stacked effects); 0 reads as 1 |
| 1 | level: the character level a feature was granted at (the Features page groups by it, and lowering the level removes the features above it); 0 for the other kinds |
| 4 | effects only (kind `E`): ttl, its time to live in rounds, 0 for none (model.md "Durations"); the other kinds omit it |
| 4 | items only (kind `I`): price, the item's own value in whole GP (set from its card's `price` when added, editable); the other kinds omit it |
| 1 | items only: time, the item's own Use time (0 Action, 1 Bonus Action, 2 Reaction; set from its card's `time` when added, changed by `^SetTime`); the other kinds omit it |
| 1 | slot count |
| … | each slot: u32 slot name hash, u8 n, then n u32 values |

Flags: 1 equipped, 2 attuned, 4 open (a container), 8 prepared (a spell in
the player's prepared list), 16 slowed (worn armor whose Strength
requirement took 10 ft of Speed), 32 pinned (a feature on the Features
page's Pinned list). Other bits are 0.

Slots are the card's `state` slots, by name. A list slot stores its
elements (at most 255); every other slot stores n = 1: a number, a string's
hash, or for a pool the uses spent (left is the max less these, so a max that
rises brings its uses at once). Load matches slots by name: a slot the
card no longer has is dropped, one the save lacks keeps the card's initial
value. At most 32 slots load.

The variant is what the instance was added as: an effect's variant
(`"Fire"`), a learned spell's
spellcasting ability (`"INT"`, or 0 for the class's), a magic item's
`"+1"`.

## What load assumes

Load restores without running any card code: no `onadd`, no setup. So a
save must be consistent with itself:

- **Stats and instances agree.** A card's contribution to a stat lives in
  the stat's adjustment, not in its instance. Removing an instance without
  undoing its adjustment (or the reverse) leaves the stat wrong.
- **Ids:** unique, ascending in the file, all below next id.
- **Sources** name an instance in the save, or 0. An instance whose card
  isn't defined (not in the ROM, the pool or a sideload) is skipped, with
  every instance whose source chain leads to it.
- **One instance per card for `policy: unique` cards** (per card and variant
  for features). Load doesn't check.
- **Derived on load, not stored:** formula stats; the prepared set beyond
  the player's list (always-prepared spells); every row, view and hook.
  Nothing else is added: load restores exactly what was saved.
- **Every feature has a parent or is a root.** A feature's source is the card
  that granted it; the roots (source 0) are `Character`, the Class,
  Background and Species cards, and anything added by hand. Its level is at
  most the Level stat.

## A record built on load

A record with **no instances** is built on its first load, which is how a
tool makes a test character. Write its name, the stats you want (`Level`,
`Class`, `Species`, `Background` as the card names' hashes, ability bases,
Gold…), next id 1 and an instance count of 0. Load then does what creation
does: it grants `Character` and the cards those three stats name (running
their `onadd`), and their grants fill in everything up to `Level`, setup rows
left to fill. HP is set to Max HP, and the next save writes the full record.
- **Not stored:** combat mode and the turn (a loaded character is out of
  combat; `ActionUsed`, `BonusActionUsed` and `ReactionUsed` are stats and are kept),
  and open dialogs.

## Compatibility

Every app loads every save since record version 1.

- **The version** (1) covers the payload's layout and meaning. A change to either bumps
  it, and load converts the older versions' records. A record keeps the version it was
  written with until its character next saves.
- **The magic** covers the image's outer layout (the pool and the record header). A
  change to it also converts the old image.
- **Names are for good.** A save knows cards, state slots, variants and stats by the hash
  of their names. A card that's gone or renamed takes its instances, and everything they
  granted, out of the save; a slot loses its value; a stat, its adjustment. So a rename or
  removal comes with a conversion on load.
- **Numbers are for good:** the instance flags, proficiency kinds and Use times above; and,
  since the pool holds packed cards, the card payload version, key and hook numbers
  (`inc/cardkeys.h`) and the symbol table's order (`res/symbols.txt`, append-only).
- **What a card gave stays given.** Load runs no card code, so a changed `onadd` reaches
  only new copies, while a changed `onremove` runs on old ones too: an amount that changes
  in both leaves the stat off by the difference when an old copy goes. A changed stat
  default or formula moves every character.

`make test` checks this: `test/saves/v1.sav`, a version 1 save, must load whole (each
new version adds its own file), and `tools/savecheck.py` lists the names the
working tree loses from the last commit.
