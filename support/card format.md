# Card Binary Format

The compiled form of a card payload: what the packer (`PackCards`,
tools/rmake/src/pack_cards.c) emits from card files and what the app reads
(inc/card.h, src/card.c) from the scan path and the ROM card databases.
Version 1; the loader refuses any other version.

This document is the byte layout only. The source syntax and what every key
means are in "card authoring.md" Part II (§A the file, §C keys, §D state,
policy and variants, §G hooks and scopes) and in "model.md" ("Card format",
"Instances", "Hook index").

One format serves every kind (feature, effect, item, spell). A card is a
kind byte, a name, tables of attributes, hooks and state slots, and a
description. A ROM-packed card and a scanned card load through one path.

**Read in place.** Every multibyte field sits at a 4-aligned offset from the
card start, so a `Card*` points into the block itself (a ROM database entry,
or a scanned payload's heap copy) and no per-card descriptor is allocated.
Loading a card costs its index entries and nothing more, and runs no
statlang. The block itself starts 4-aligned: ROM packing guarantees it, and a
heap copy is aligned by allocation.

**Known symbols.** Keys, hook names, traps, stats and the most common strings
are numbered. Cards refer to them by number, which keeps payloads small
enough for NFC tags (see "The symbol table").

A physical card carries one payload. On a tag the payload travels as a single
resource data block (res archive v0, written by the write-station tool); the
format below is the content of that block. In a tag payload the descriptions
inside are stored raw and the outer block carries all the compression; the
scan commit recompresses each description into its normal embedded form, so
resident and ROM cards have the same layout.

All multibyte integers are little-endian. All offsets within a card are
measured from the start of that card's record.

## Layout

```
+----------------------+
| version         (1)  |  1
| card count      (1)  |  >= 1; card 0 is the primary
| padding         (2)  |  0x0000, so card 0 starts 4-aligned
+======================+
| card 0               |
+----------------------+
| card 1 (companion)   |
/                      /
+----------------------+
```

**Companions.** A card file may hold several cards (a spell and its `=E`
effect). Card 0 is the primary; every later card is a companion: flag bit 0
set, belonging to its primary, reached by name from code. A companion is a
separate card with its own identity.

Each card is a 16-byte header, three tables, a pool, and the description:

| Offset | Size | Field | |
|---|---|---|---|
| 0 | 4 | length | total bytes of this card including this field, a multiple of 4 |
| 4 | 4 | id | Hash(name) |
| 8 | 1 | kind | ASCII `F` feature, `E` effect, `S` spell, `I` item |
| 9 | 1 | flags | bit 0: companion |
| 10 | 1 | attr count | |
| 11 | 1 | hook count | |
| 12 | 1 | slot count | |
| 13 | 1 | padding | 0 |
| 14 | 2 | desc offset | from card start, 4-aligned; 0 = no description |
| 16 | 8 × n | attrs | |
| | 4 × n | hooks | |
| | 12 × n | slots | |
| | | pool | the name, then texts, code and list arrays |
| | | padding | zero, to 4-align |
| | | description | embedded resource data block, at desc offset |

The tables follow the header in attr/hook/slot order, so each table's
position is computed from the counts. Every record size is a multiple of 4,
so the runtime casts the tables to plain C structs.

**Identity is (kind, name).** `id` is the hash of the name; a spell and its
companion effect may share a name, two cards of one kind may not. The packer
checks uniqueness across every folder it packs.

## Records

### Value types

| Type | Name | value | offset | Used by |
|---|---|---|---|---|
| 0 | integer | the integer | 0 | attrs, slots |
| 1 | string | the string's hash | its text, or 0 for a known string | attrs, slots |
| 2 | code | 0 | the code | attrs |
| 3 | list | element count n | the array, or 0 when n = 0 | attrs, slots |
| 4 | pool | the regain code's offset, 0 = all | the max code | slots |
| 5 | text | 0 | the text | attrs |

- **String (1):** the hash is what the runtime compares and stores. A string
  in the symbol table has no text in the pool (offset 0): the table supplies
  it. Any other string carries its text, which the loader registers
  hash→text, so a scanned card displays without the ROM.
- **Code (2):** packed statlang (see "Code"). The loader registers the text
  of every inline `"…"` literal in it.
- **List (3):** `offset` points at a 4-aligned array of n i32 in the pool (an
  integer as-is, a string as its hash). Right after the array come the texts
  of the string elements that aren't in the symbol table, NUL-terminated; the
  loader registers each. Elements are constants only: integers and strings,
  no nesting.
- **Pool (4):** see "Slot".
- **Text (5):** NUL-terminated text the engine parses with its own grammar:
  `contains`, `weapon`, `armor`, `tool`, `material` (guide §C.3, §E.6–E.8). The
  loader registers every `"…"` literal in it.

### Attribute (8 bytes)

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | key (the attribute enum, below) |
| 1 | 1 | value type: 0, 1, 2, 3 or 5 |
| 2 | 2 | offset into the pool, by type |
| 4 | 4 | value, by type |

### Hook (4 bytes)

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | hook (the hook enum, below) |
| 1 | 1 | scope: 0 assigned, 1 equipped, 2 attuned, 3 prepared |
| 2 | 2 | code offset into the pool |

An unscoped hook packs as 0 (assigned). A hook may repeat within a card,
under one scope or several; each record is an independent callback,
registered over its own scope's window.

### Slot (12 bytes)

Slot names are each card's own, so they stay hashes.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | slot name hash |
| 4 | 4 | value, by type |
| 8 | 2 | offset into the pool, by type |
| 10 | 1 | value type: 0, 1, 3 or 4 |
| 11 | 1 | type 4: reset; else 0 |

| State type | Source (guide §D.1) | Slot type | Encoding |
|---|---|---|---|
| plain, number | `ward: 0` | 0 | the initial integer |
| plain, string | `form: "Bear"` | 1 | the hash, and its text unless known |
| plain, list | `skills: {}` | 3 | the initial elements; `{}` is n = 0, offset 0 |
| pool | `luck: pool [max] reset [regain]` | 4 | below |

**Pool** (type 4):
- `offset`: the max quote's body, as packed code, contract `-- n`.
- `value`: the regain quote's body the same way, or 0 (regain all).
- byte 11, reset: 0 `turn`, 1 `short`, 2 `long`, 3 `never`.

The slot table holds initial values only. At runtime a plain slot may hold
an integer or a list (`^SetState` takes either), laid out per model.md
"Instances". A pool stores its remaining count; a new instance's pool starts
full (max is evaluated when the instance is created, not at load).

### Pool (the data area)

The card's name comes first (`CardTitle`), NUL-terminated; after it the
packer writes each attribute's data in attribute order, then each hook's
code, then each slot's data. A list array is preceded by zero padding to the
next 4-aligned offset. Nothing else needs alignment.

### Description

An embedded resource data block per "res archive.md": a u32 header
(uncompressed size in the high 24 bits, compression type in bits 4–7)
followed by the data, normally LZSS-compressed. The text is NUL-terminated.
`CardDescription` decompresses one into the heap on demand and the caller
frees it.

## Code

Code attributes, hooks and pool formulas hold packed statlang: printable
text the interpreter runs as-is (statlang.md). The packer changes it in two
ways only, and the result still reads as statlang.

**Minified.** Comments don't exist in code; whitespace (including newlines)
is dropped except one space where two tokens would otherwise merge (two
numbers, two names, a number and a name). String literals are untouched.

**Known symbols become references.** A token that names an entry in the
symbol table packs as a **reference**: `'` followed by exactly two characters
from the reference alphabet (`A–Z a–z 0–9 + /`, in that order, so index =
64 × first + second).

| Source token | Packs as | When |
|---|---|---|
| `^Name` | `'xx` | the trap is in the table |
| `Name` (a symbol) | `'xx` | the stat is in the table |
| `"text"` | `'xx` | the string is in the table |

Everything else stays: numbers are decimal, ops are single characters,
unknown strings stay quoted, and the interpreter still accepts `^Name`,
symbols and `"…"` (scanned homebrew, debugging, and code written in C).
Strings the table lacks, like the slot name `"luck"`, stay quoted.

Lucky's `roll.actions`, packed:

```
'A5:#0=[_{}]?0@"value"'A40=[{}]?"luck"'AS1<[{}]?"Advantage"'A6[{}]?{{'Fk[1"luck"'AT_"Advantage"'Az'A0]0 1}}
```

A disassembler maps each reference back to its name, so packed code can
always be shown as source.

## The symbol table

The table only grows within a card format version (`PAYLOAD_VERSION`), so a
card packed once stays valid. Its source
of truth is **`res/symbols.txt`**, which external tools read: one entry per
line, `trap Name`, `stat Name` or `string text` (UTF-8; `#` lines are
comments), an entry's number being its position among the entries, from 0.
`tools/gensymbols.py` adds new entries to it; the packer only reads it, and packs it
into the ROM resource `Symbols`.

| Entry kind | Number | Holds | Taken from |
|---|---|---|---|
| trap | 1 | the trap name's hash | every trap in the model ("card authoring.md" §H) |
| stat | 2 | the stat name's hash | every stat in the model (§I) |
| string | 3 | the string's hash and text | every string three or more cards use (card names, string attributes, slot values and string literals, counted once per card) |

The ROM resource: a u32 entry count, then 8 bytes per entry (u8 kind, u8
padding, u16 text offset from the start of the texts, u32 hash), then the
NUL-terminated texts (strings and stat names). The interpreter resolves a
reference by index: a trap is dispatched by its hash, a stat fetched by its
hash, a string pushed as its hash. Its text is registered at boot.

**The table is append-only.** Tags and the save's scanned cards store indices, so an
entry's index never changes and entries are never removed. Renumbering bumps the format version.
New entries come from new cards, traps and stats; a scanned card made against
an older table still loads, and one made against a newer table carries its
unknown strings inline (the write tool packs against the table it was given).

## Encoding the source keys

Keys and hook names are closed vocabularies with fixed numbers. Their source
of truth is **`inc/cardkeys.h`** (shared by the packer, the loader and external
tools); the tables below are the vocabularies. 0 is reserved, and an unknown key is a
packer error.

**Hooks** (model.md "Hook index"):

| # | Hook | # | Hook | # | Hook |
|---|---|---|---|---|---|
| 1 | `roll.before` | 13 | `effect.before` | 25 | `reaction.list` |
| 2 | `roll.after` | 14 | `effect.after` | 26 | `shortrest.start` |
| 3 | `roll.actions` | 15 | `equip.before` | 27 | `shortrest.end` |
| 4 | `cast.before` | 16 | `equip.after` | 28 | `shortrest.rows` |
| 5 | `cast.after` | 17 | `turn.start` | 29 | `longrest.start` |
| 6 | `cast.methods` | 18 | `turn.end` | 30 | `longrest.end` |
| 7 | `damage.before` | 19 | `turn.rows` | 31 | `longrest.rows` |
| 8 | `damage.absorb` | 20 | `combat.start` | 32 | `levelup.before` |
| 9 | `damage.zero` | 21 | `combat.end` | 33 | `levelup.after` |
| 10 | `damage.after` | 22 | `attack.list` | 34 | `setup` |
| 11 | `heal.before` | 23 | `action.list` | 35 | `spells.prepared` |
| 12 | `heal.after` | 24 | `bonusaction.list` | 36 | `roll.verdict` |
| | | | | 37 | `defend.list` |
| | | | | 38 | `msg` |
| | | | | 39 | `levelup.rows` |
| | | | | 40 | `leveldown` |
| | | | | 41 | `spells.show` |
| | | | | 42 | `spells.hide` |
| | | | | 43 | `save.actions` |

**Messages:** a card's `msg.<name>: code` entries pack as one hook, number 38, scope
`assigned` (a message takes no scope word), at the first one's place. Its pool entry
is a run of pairs, the name then the code, each NUL-terminated, ended by an empty
name (a lone NUL). `^Send` walks the pairs for the name. A bare `msg:` key is a
packer error.

An optional `, scope` on the entry sets the scope byte (`assigned`,
`equipped`, `attuned`, `prepared`); an unknown scope word or a scope on a
non-hook key is a packer error.

**Attributes:**

| # | Key | Kinds | Type | Encoding |
|---|---|---|---|---|
| 1–6 | `onadd` `onremove` `onequip` `onunequip` `onattune` `onunattune` | all | 2 | lifecycle code |
| 7–8 | `onuse` `onedit` | all | 2 | verb code |
| 9 | `viewdef` | all | 2 | widget code |
| 10 | `prereq` | F | 2 | code, `-- 0/1` |
| 11 | `category` | all | 1 | the category (also `Class`, `Background`, `Species`) |
| 12 | `policy` | all | 0 | 0 `unique`, 1 `many`; absent reads as 0 |
| 13 | `variants` | all | 3 | list of strings |
| 14–15 | — | | | retired (`class`, `subclass`: features are granted by their parent cards now); the loader refuses them |
| 16 | `level` | S F | 0 | a spell's level, 0–9; a feature's grant level, 1–20 |
| 17 | `pinned` | F | 0 | |
| 18 | `abilities` | F | 3 | the six seed scores |
| 19 | `school` | S | 1 | |
| 20 | `time` | S, I | 1 | an item's: when its Use happens (absent = Action) |
| 21 | `range` | S | 1 | |
| 22 | `duration` | S E | 1 | |
| 23 | `material` | S | 5 | the priced material components, `name price [consumed]` parts separated by commas, alternatives by `or` (guide §C.3); the packer sets the M flag from it |
| 24 | `flags` | S, I | 0 | bitmask, below |
| 25 | `price` | I | 0 or 3 | the default price: whole GP, or one per variant in `variants` order (`price: 2 30 35`); each instance keeps its own (save format) |
| 26 | `classes` | S | 3 | list of class names (the class spell lists it's on) |
| 27 | `contains` | I, F | 5 | the manifest |
| 28 | `weapon` | I | 5 | guide §E.6 |
| 29 | `armor` | I | 5 | guide §E.7 |
| 30 | `tool` | I | 5 | guide §E.8 |
| 31 | `variant` | F, E, I | 1 | the variant an instance takes when this card itself is assigned (a scanned "Resistance (Fire)") |
| 32 | (retired: `levels`) | | | a feature's grant level is `level` (16) |
| 33 | `tags` | I | 3 | list of strings: what else the item counts as for a spell's material (`{"Holy Symbol"}`) |

**`state`** isn't an attribute: it becomes the slot table.

**`flags`** resolves from its per-kind source vocabulary:

| Kind | Bits |
|---|---|
| spell (letters) | V 1, S 2, C 4, R 8, E 16, M 32 (set from `material`, never written) |
| item (words) | wearable 1, attunable 2, container 4, holdable 16 |

Items take no `policy` (the packer rejects it): an item with no `state` and no
`onadd`/`onremove` stacks, its count the instance's count field (model.md "Items
stack").

## Hashing

Card ids, slot names, string values and every symbol-table hash use one
function, the app's `HashStr` (djb2 over the text as written), and the packer
must match it bit for bit. Keys, hooks, scopes, `policy`, `flags` and a
pool's reset are enum values, never hashed.

## Runtime model

Boot (and a scan commit) registers each card by pointer: an entry in the
kind's id→card map (`FindCard(kind, id)`), a push onto the kind's order vec
(pack order, which listing pages show), and string registrations for the
name, inline string values, list texts and the inline literals in code and
text. Accessors read the tables in place: attribute lookup by key byte, hook
registration by hook number (the hook registry is an array indexed by it),
and instance creation initializes state from the slot records. RAM holds
only the maps and vecs, a few dozen bytes per card.

## ROM packing

The ROM card databases use this same payload format. Each source folder
(`res/Spells`, …, searched recursively) packs to one resource named after
it, holding one payload per card file: the primary and its companions,
exactly what that physical card would carry. The resource is a u32 payload
count, then per payload a u32 byte length and the payload, zero-padded to
4-byte alignment. Payloads are ordered by the primary's (level, name): a spell's
`level` (a spell's, a feature's); a card without one sorts as 0.

The packer loads `res/symbols.txt` and packs every card against it; a
string, trap or stat the table lacks stays inline.

**One card for a tag:** `rmake -c card.txt res/symbols.txt` packs a single
card file the same way. `hardware/tools/cardlib.py` packs this way, so
a tag holds exactly the bytes the ROM does, and decodes and disassembles
payloads back to text. `tools/cardcheck.py` (run by `make test`) checks
both directions for every card.

## Sideloading

Statpack's Test in mGBA runs cards without a tag or a rebuild: it appends
a block to a copy of the ROM, and boot defines its cards after the ROM's.

**Where:** the build pads the image with 0xFF to a power of two of at least
1 MB (romfix), so the block starts at the end of that padding: append it to
the `.gba` file as built. The ROM looks only there (the first power of two
from 1 MB that holds the image), and a block that isn't there isn't read.

**Layout:** the magic `SPSIDELD` (8 bytes), u32 version 1, u32 card count,
then per card file a u32 length and that many bytes of a tag payload (the
resource data block a scan delivers, LZSS or raw), zero-padded to 4 bytes.
At most 255 payloads.

**Loading:** each payload is checked like a scan (a bad payload is skipped
whole). A sideloaded card with the kind and name of a ROM card replaces it
in place; the rest are added after the ROM's, so lists in ROM order show
them last. The block stays in ROM and never joins the save's card pool. A
save made with sideloaded cards keeps only the instances; on a plain ROM
those cards are the ROM's, or missing.

**Symbols:** the build writes `dist/statsheet.symbols`, a copy of
`res/symbols.txt`, beside `dist/statsheet.gba`. Pack sideloaded cards
against that pair's table. `tools/sideload.py` writes a block from `rmake
-c` payloads, for the engine's own checks (`make emu SESSION=sideload`).

## The save file

The save's byte layout, the scanned-card pool included, is in "save
format.md".

## Limits

- Cards per payload: 255.
- Card record: 64KB (u16 offsets). In practice bounded by the tag: about 870
  bytes usable on the default sticker, about 3.4KB on the large-format card,
  shared across all cards in the payload.
- Attributes, hooks, slots per card: 255 each.
- Symbol table: 4,096 entries (two reference characters).
