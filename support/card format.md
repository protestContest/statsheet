# Card Binary Format

The compiled form of a card payload: what the packer (`PackCards`,
tools/rmake/src/pack_cards.c) emits from card files and what the app reads
(inc/card.h, src/card.c) from the scan path and the ROM card databases.
Version 1 (new: the slot record grew to 12 bytes; the loader refuses any
other version).

This document is the byte layout only. The source syntax and what every key
means are in "card authoring.md" Part II (§A the file, §C keys, §D state,
policy and variants, §G hooks and scopes) and in "model.md" ("Card format",
"Instances", "Hook index"). Where this document says how a key is encoded,
those documents say what it does.

One format serves every kind (feature, effect, item, spell). A card is a
kind byte, a name, flat tables of typed attributes, hooks and state slots,
and a description. The kind decides which attributes the runtime looks
for, but the encoding is the same, so a ROM-packed card and a scanned card
load through one path.

The format is **read in place**: every multibyte field sits at a 4-aligned
offset from the card start (fixed-size header, fixed-size records, aligned
tables and arrays), so a `Card*` is a pointer into the block itself (a ROM
database entry, or a scanned payload's heap copy) and no per-card
descriptor is allocated. Loading a card costs its index entries (the
(kind, id)→card map, the kind's order vec, the string-map registrations)
and nothing more. The block must itself start 4-aligned: ROM packing
guarantees it, and a heap copy is aligned by allocation. Loading is
eval-free: no statlang runs to load a card.

A physical card carries one payload. On an NFC tag the payload travels as
a single resource data block (res archive v0, written by the write-station
tool); the format below is the *content* of that block. In a tag payload
the descriptions inside are stored raw and the outer block carries all the
compression (one pass over prose and code together beats per-description
compression under an outer pass). The write tool still emits the outer
block stored if that is smaller. The scan commit recompresses each
description into its normal embedded form as it makes the heap copy, so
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
effect). Card 0 is the primary; every later card is a companion: flag bit
0 set, belonging to its primary, reached by name from code, never offered
for manual add. A companion is a separate card with its own identity.

Each card is a 16-byte header, three fixed-record tables, a pool, and the
description:

| Offset | Size | Field | |
|---|---|---|---|
| 0 | 4 | length | total bytes of this card including this field, a multiple of 4; skip = advance this many |
| 4 | 4 | id | Hash(name) |
| 8 | 1 | kind | ASCII `F` feature, `E` effect, `S` spell, `I` item |
| 9 | 1 | flags | bit 0: companion (payload position > 0) |
| 10 | 1 | attr count | |
| 11 | 1 | hook count | |
| 12 | 1 | slot count | |
| 13 | 1 | padding | 0 |
| 14 | 2 | desc offset | from card start, 4-aligned; 0 = no description |
| 16 | 12 × n | attrs | |
| | 8 × n | hooks | |
| | 12 × n | slots | (new: 12 bytes, was 8) |
| | | pool | the name first, then strings, code and list arrays |
| | | padding | zero, to 4-align |
| | | description | embedded resource data block, at desc offset |

The tables follow the header immediately, in attr/hook/slot order, so each
table's position is computed from the counts, and the name (the pool's
first entry) starts right after the slot table. Every record size is a
multiple of 4, so every u32 field is naturally aligned and the runtime
casts the tables to plain C structs.

**Identity is (kind, name).** `id` is the hash of the name; a spell and its
companion effect may share a name, two cards of one kind may not. The pair
is unique across the whole ROM: the packer checks it across every card
folder it packs, not per folder.

## Records

### Value types

Attributes and slots share one value-type numbering:

| Type | Name | value | offset | byte 11 | Used by |
|---|---|---|---|---|---|
| 0 | integer | the integer | 0 | 0 | attrs, slots |
| 1 | string | the string's hash | the text | 0 | attrs, slots |
| 2 | text | 0 | the text | 0 | attrs |
| 3 | list (new) | element count n | the array, or 0 when n = 0 | string-element count k | attrs, slots |
| 4 | pool (new) | regain-code offset, 0 = all | the max code | reset | slots |

- **String (1)** carries both the hash (what the runtime compares and
  stores) and the text (what `GetString` serves, and what makes a scanned
  payload self-contained). The loader registers hash→text in the string
  map; no copy.
- **Text (2)** is NUL-terminated pool text the runtime runs or parses in
  place: statlang code, or a structured value with its own grammar
  (`contains`, `weapon`, `armor`, `tool`, `material`). The loader interns
  every `"…"` literal in it, so any string the text can push is
  displayable without having run.
- **List (3)** (new): `offset` points at a 4-aligned array of n i32 in the
  pool (an integer as-is, a string as its hash), followed immediately by
  the text of each string element, NUL-terminated, in element order. Byte
  11 is k, the number of those texts; the loader registers each. Elements
  are constants only: integers and quoted strings, no nesting.
- **Pool (4)** (new): see Slot.

### Attribute (12 bytes)

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | name hash, e.g. Hash("level"), Hash("onuse") |
| 4 | 4 | value, by type |
| 8 | 2 | offset into the pool, by type |
| 10 | 1 | value type: 0, 1, 2 or 3 |
| 11 | 1 | type 3: k; else 0 |

### Hook (8 bytes)

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | name hash: Hash of the full `flow.stage` name, e.g. Hash("roll.before") |
| 4 | 2 | code offset into the pool |
| 6 | 1 | scope: 0 assigned, 1 equipped, 2 attuned, 3 prepared |
| 7 | 1 | padding, 0 |

The scope is the resolved enum (`SCOPE_*` in inc/card.h), not a hash; an
unscoped hook packs as 0 (assigned). A hook name may repeat within a card,
under one scope or several; each record is an independent callback,
registered over its own scope's window.

### Slot (12 bytes, new)

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | slot name hash |
| 4 | 4 | value, by type |
| 8 | 2 | offset into the pool, by type |
| 10 | 1 | value type: 0, 1, 3 or 4 |
| 11 | 1 | type 3: k; type 4: reset; else 0 |

The slot type encodes the model's two state types:

| State type | Source (guide §D.1) | Slot type | Encoding |
|---|---|---|---|
| plain, number | `ward: 0` | 0 | the initial integer |
| plain, string | `form: "Bear"` | 1 | the hash, and the text in the pool |
| plain, list | `skills: {}` | 3 | the initial elements as a list; `{}` is n = 0, offset 0 |
| pool | `luck: pool [max] reset [regain]` | 4 | below |

**Pool** (type 4):
- `offset`: the max formula, as code: the quote's body with its brackets
  stripped, NUL-terminated in the pool, contract `-- n`.
- `value`: the regain formula's code offset, the same way (contract
  `-- n`); 0 when the source gives none (regain all).
- byte 11, reset: 0 `turn`, 1 `short`, 2 `long`, 3 `never`.

The slot table holds initial values only. A plain slot's type is its
initial shape; at runtime any plain slot may hold an integer or a list
(`^SetState` takes either), laid out per model.md "Instances". A pool
stores its remaining count; a new instance's pool starts full (max is
evaluated when the instance is created, which is not part of loading).
`^GetState` and the pool verbs match a slot by its name hash.

### Pool (the string/code area)

NUL-terminated strings and text, and list arrays. The card's name comes
first (`CardTitle`); after it the packer writes each attribute's data in
attribute order, then each hook's code, then each slot's data. A list array
is preceded by zero padding to the next 4-aligned offset. No string or
code entry needs alignment.

### Description

An embedded resource data block per "res archive.md": a u32 header
(uncompressed size in the high 24 bits, compression type in bits 4–7)
followed by the data, normally LZSS-compressed (raw inside a tag payload's
outer block until the scan commit recompresses it). The text is
NUL-terminated. No description is a desc offset of 0. Descriptions stay
compressed in place; `CardDescription` decompresses one into the heap on
demand and the caller frees it (fetch-show-free).

## Encoding the source keys

The packer types each entry from closed vocabularies first, then from the
literal shape of the value. The loader never needs the key to know the
type: the type byte carries it, and a key the runtime doesn't read is
skippable data. Keys are hashed exactly as written (lowercase); a repeated
attribute or slot name within a card is an error, a repeated hook is not.

**Hook keys → hook records.** Exactly the names in model.md "Hook index":

```
roll.before roll.after roll.actions
cast.before cast.after cast.methods
damage.before damage.absorb damage.zero damage.after
heal.before heal.after
effect.before effect.after
equip.before equip.after
turn.start turn.end turn.rows
combat.start combat.end
attack.list action.list bonusaction.list reaction.list
shortrest.start shortrest.end shortrest.rows
longrest.start longrest.end longrest.rows
levelup.before levelup.after
setup
spells.prepared
```

An optional `, scope` on the entry sets the scope byte (`assigned`,
`equipped`, `attuned`, `prepared`); an unknown scope word, a scope on a
non-hook key, or a dotted key not in this list is a packer error.

**`state` → the slot table**, one record per `name: type` entry, as above.

**Attribute keys:**

| Key | Kinds | Type | Encoding |
|---|---|---|---|
| `onadd` `onremove` `onequip` `onunequip` `onattune` `onunattune` | all | 2 | lifecycle code |
| `onuse` `onedit` | all | 2 | verb code |
| `viewdef` | all | 2 | code (here, not generic, so its value is never taken for a string) |
| `prereq` | F | 2 | code, `-- 0/1` |
| `category` | all | 1 | the category word(s) (also carries what was `type`: `Class`, `Background`, `Species`) |
| `policy` | all | 0 | (new) resolved by the packer: 0 `unique`, 1 `many`; absent reads as 0 |
| `variants` | all | 3 | list of strings |
| `class` `subclass` | F | 1 | |
| `level` | F, S | 0 or 3 | one integer; a feature's several levels (`level: 4 8 12 16 19`) as a list of integers (new). Readers accept both |
| `pinned` | F | 0 | |
| `abilities` | F | 3 | (new) the six seed scores as a list of integers |
| `school` `time` `range` `duration` | S | 1 | |
| `material` | S | 2 | (new) the text `cost [consumed]`, parsed by the engine |
| `flags` | S, I | 0 | bitmask, below |
| `price` `bonus` | I | 0 | |
| `contains` | I, F | 2 | the manifest text (it nests, so it is not a list) |
| `weapon` `armor` `tool` | I | 2 | (new) the grammar text, guide §E.6–E.8, parsed by the engine |

**`flags`** resolves from its per-kind source vocabulary (a bare integer is
also accepted):

| Kind | Bits |
|---|---|
| spell (letters) | V 1, S 2, C 4, R 8, E 16, M 32 (new) |
| item (words) | wearable 1, attunable 2, container 4, stackable 8, holdable 16 (new) |

A stackable item declares no `state`: the packer rejects it. Its count is
the instance's count field (model.md "Instances"), not a slot, so the
packer adds no slot for it.

**Any other key is a generic attribute**, typed by the value's literal
shape: an integer → 0; a `{ … }` of integer and quoted-string literals →
3; anything else → 1 (no quoting needed: `duration: 1 min` is a string).
New metadata needs no vocabulary change: it is another attribute the
runtime reads if its kind cares and skips if not.

**Removed keys** are packer errors, so an old card can't pack into a
silently ignored attribute: `viewpriority`, `editactions`, `repeatable`
(use `policy: many`), `universal`, `repeatlevels` (`level` takes a list),
`onunconcentrate`, `onrefresh`, `type` (`category`), `gold` (`price`; an
origin card's gold is a `"Gold" n` entry in `contains`), `featoffers`
(`prereq`), `attrs` (`flags`), the flag word `countable` (`stackable`),
the event keys `onlevelup`, `onshortrest`, `onlongrest` (events are hooks:
the `levelup.*`, `shortrest.*`, `longrest.*` stages), and every hook name not
in `flow.stage` form (`preroll`, `postroll`, `listattacks`, `castoffers`,
`spellcast`, `damage`, `predamage`, `preadd`, `preparedspells`,
`levelupactions`, `shortrestactions`, `longrestactions`).

## Hashing

Card ids, attribute, hook and slot name hashes, string values, list
string elements, and statlang string hashes are all one function, the
app's `HashStr`, and the packer must match it bit-for-bit, hashing the text
exactly as written: `Hash("onuse")`, `Hash("roll.before")`. A mismatch
produces cards that load but never fire, and no runtime check can catch
it. Scopes, `policy`, `flags` and a pool's reset are resolved to integers
by the packer and never hashed.

## Runtime model

Boot (and a scan commit) registers each card by pointer: an entry in the
kind's id→card map (`FindCard(kind, id)`), a push onto the kind's order vec
(`NumCardsOfType` / `CardOfTypeAt`: pack order, which listing pages show),
and string-map registrations for the name, each string attribute or slot,
each list's string texts, and the `"…"` literals in every text attribute
and hook. Accessors read the tables in place: `CardInt` /
`CardStringHash` / `CardCode` (and a list reader, new) walk the attribute
records, hook registration walks the hook records, and instance creation
initializes the instance's state from the slot records. RAM holds only the
maps and vecs, a few dozen bytes per card, however many cards the
databases carry.

## ROM packing

The ROM card databases use this same payload format. Each source folder
(`res/Spells`, …, searched recursively) packs to one resource named after
it, holding one payload per card file: the file's primary and its
companions, exactly what that physical card would carry. The resource is a
framed sequence: a u32 payload count, then per payload a u32 byte length
and the payload, zero-padded to 4-byte alignment so every payload, and with
the in-card offsets every field, stays word-aligned in ROM. Payloads are
ordered by the primary's (level, name), the database order listing pages
show; a list `level` sorts by its first element, and a card with no
integer level sorts as 0. The loader indexes each payload in place at boot
through the same path a scanned card uses.

## Limits

- Cards per payload: 255 (count byte); in practice a primary and a few
  companions.
- Card record: 64KB (u16 pool and desc offsets; the u32 length is not the
  binding bound). In practice bounded by the tag: about 870 bytes usable on
  the default sticker, about 3.4KB on the large-format card, shared across
  all cards in the payload.
- Attributes, hooks, slots per card: 255 each.
- String elements per list: 255 (byte 11).
- Names, strings and text: NUL-terminated, no length cap beyond the
  record's.
