# Card Binary Format

The compiled form of a card's payload: what the packer emits from card files
(see "card authoring.md" for the source syntax) and what the app reads from
the scan path and the ROM card database. Version 0.

One format serves every kind — feature, effect, item, spell. A card is a
kind byte, a name, a flat list of typed attributes, and a description; the
kind decides which attributes the loader looks for, but the encoding is
identical. A spell's `level`/`school` are attributes exactly as a feature's
`level`/`subclass` are, so the same loader handles a ROM-packed standard
card and a scanned card without a branch — the design's "ROM defs and
scanned cards share one structure."

The format is **read in place**: every multibyte field sits at a 4-byte
offset from the card start (fixed-size header, fixed-size records, ordered
tables), so a `Card*` is a pointer into the block itself — a ROM database
entry or a scanned payload's heap copy — and no per-card descriptor is ever
allocated. Loading a card costs its index entries (the id→card map, the
kind's order vec, the string-map registrations), nothing more. The block
must itself start 4-aligned: ROM packing guarantees it, and a heap copy is
aligned by allocation.

A physical card carries one payload. On an NFC tag, the payload travels as
a single resource data block (res archive v0, written by the write-station
tool); the format below is the *content* of that block. In a tag payload
the descriptions inside are stored raw and the outer block carries all the
compression — one pass over prose and code together beats per-description
compression under an outer pass, whose already-compressed blocks are noise
to it (≈8% of the payload on the measured card). The write tool still
emits the outer block stored if that is smaller. The scan commit
recompresses each description into its normal embedded form as it makes
the def's heap copy, so resident and ROM cards keep the same layout below.

All multibyte integers are little-endian. All offsets within a card are
measured from the start of that card's record.

## Layout

```
+----------------------+
| version         (1)  |  0
| card count      (1)  |  >= 1; card 0 is the primary
| padding         (2)  |  0x0000, so card 0 starts 4-aligned
+======================+
| card 0               |
+----------------------+
| card 1 (companion)   |
/                      /
+----------------------+
```

Each card is a 16-byte header, three fixed-record tables, a string/code
pool, and the description:

```
offset
  0  | length          (4) |  total bytes of this card, including this
     |                     |  field, always a multiple of 4 — skip =
     |                     |  advance this many
  4  | id              (4) |  Hash(title), precomputed by the packer
  8  | card type       (1) |  ASCII: 'F' feature, 'E' effect,
     |                     |         'S' spell, 'I' item
  9  | flags           (1) |  bit 0: companion (payload position > 0)
 10  | attr count      (1) |
 11  | hook count      (1) |
 12  | slot count      (1) |
 13  | padding         (1) |
 14  | desc offset     (2) |  from card start, 4-aligned; 0 = none
 16  | attrs           (12 each)
     | hooks           (8 each)
     | slots           (8 each)
     | pool                |  NUL-terminated strings and code; the TITLE
     |                     |  is first by convention
     | padding to 4-align  |
     | description         |  embedded resource data block, at desc offset
```

The tables follow the header immediately, in attr/hook/slot order, so each
table's position is computed from the counts. Record sizes keep every u32
field naturally aligned; the runtime casts the tables to plain C structs.

## Records

**Attribute** (12 bytes): generic metadata and lifecycle code.

```
  0  | name hash   (4) |  e.g. Hash("level"), Hash("onuse")
  4  | value       (4) |  by value type, below
  8  | offset      (2) |  from card start into the pool, or 0
 10  | value type  (1) |
 11  | padding     (1) |
```

| Type | value | offset | Meaning |
|---|---|---|---|
| 0 | the integer | 0 | numbers and bitmasks (level, flags, attrs) |
| 1 | the string's hash | the string text | display string; the loader registers hash→text in the string map, and readers compare or `GetString` by the hash — one aligned word either way |
| 2 | 0 | the statlang text | executable code, run in place from the pool |

Type 1 carries both the hash (what the runtime compares) and the text
(what `GetString` serves and what makes a scanned payload self-contained);
registration is a map entry, no copy.

**Hook** (8 bytes): a scoped callback.

```
  0  | name hash    (4) |  e.g. Hash("preroll")
  4  | code offset  (2) |  from card start into the pool
  6  | scope        (1) |  0 assigned, 1 equipped, 2 attuned, 3 prepared
  7  | padding      (1) |
```

The scope is the resolved enum, not a scope hash: the packer owns the
scope vocabulary (an unrecognized source scope packs as assigned), and the
loader consumes the byte directly.

A hook name may repeat within a card — under several scopes or within one —
and each entry is an independent callback, registered separately over its
scope's window. That is how a card answers an offer-shaped hook more than
once: a versatile weapon's two `listattacks` entries are its two grips.
For attributes and slots, a repeated name hash is an error.

**Slot** (8 bytes): a private state slot and its initial value.

```
  0  | name hash  (4) |
  4  | value      (4) |  integer literal as-is; a string constant as its
                        hash (slots are i32)
```

Slots are pre-parsed by the packer, not evaluated at load: instance
creation copies the pairs straight into the instance's slot table, so a
card is reconstituted without running any statlang — the property that
lets the whole ROM set and a scanned card load through the same eval-free
path. `^State` matches a slot by its name hash.

The description is an embedded resource data block per "res archive.md":
a u32 header — uncompressed size in the high 24 bits, compression type in
bits 4–7 — followed by the data, normally LZSS-compressed (raw inside a
tag payload's outer block — see above — until the commit recompresses it). No description
is a desc offset of 0. Descriptions stay compressed in place;
CardDescription decompresses one into the heap on demand and the viewer
frees it (fetch-show-free).

## Attribute keys

The key namespace is the card-file entry names — canonically lowercase —
hashed exactly as written (see "card authoring.md", Card files). The packer
decides an entry's value type from two small closed vocabularies plus the
literal shape of the value; the loader never needs the key to know the
type, because the type byte carries it.

**Code keys** — emitted as code (type 2). A fixed vocabulary: every
lifecycle edge (`onadd`, `onremove`, `onequip`, `onunequip`, `onattune`,
`onunattune`, `onunconcentrate`, `onuse`, `onedit`, `onlevelup`,
`onshortrest`, `onlongrest`) plus `viewdef`, `contains`, `featoffers`,
and `abilities`. `viewdef` sits here rather than among the
generic attributes so that its statlang value is never mistaken for a
bare-word string.

**Hook keys** — emitted as hook records. A fixed vocabulary of hook names
(`preroll`, `postroll`, `listattacks`, `castoffers`, `spellcast`,
`shortrest`, `longrest`, `damage`, `predamage`, `preadd`, `levelup`,
`setup`, `preparedspells`, …). An optional `, scope` on the source entry
sets the scope; omitted, the scope is assigned.

**`state`** — emitted as the slot table, from the `{ slot: value, … }`
list.

**Everything else is a generic attribute**, typed by the value's literal
shape: a bare integer → integer (0); anything else → string (1), stored as
hash + pool text. No quoting is needed — `level: 2` is an integer,
`school: Divination` and `duration: 1 min` are strings. This is where a
kind's metadata lives, open-endedly: a feature's `subclass`, a spell's
`school`/`time`/`range`/`duration`, and the shared `flags` bitmask,
whose source vocabulary is per-kind — a spell's letters (Verbal 1,
Somatic 2, Concentration 4, Ritual 8, Effect 16), an item's words
(wearable 1, attunable 2).
Adding a new metadata field needs no vocabulary change — it is just
another attribute the loader reads if its kind cares and skips if not.

The runtime dispatches on the type byte, not the key, so a key it does not
recognize is skippable data rather than a parse error.

## Hashing

Name hashes, string-slot values, the title's id, and statlang string
hashes are all the same function — the app's HashStr — and the packer must
match it bit-for-bit, hashing the text exactly as written (`Hash("onuse")`,
lowercase). A mismatch produces cards that load but never fire; there is
no runtime check that can catch it. (Scopes are no longer hashed in the
payload — the packer resolves them to the enum byte.)

## Runtime model

Boot (and a scan commit) registers each card by pointer: an entry in the
kind's id→card hashmap, a push onto the kind's order vec (`NumCardsOfType`
/ `CardOfTypeAt` — pack order, which listing pages show), and string-map
registrations for the title and each string attribute. Accessors read the
tables in place: `CardInt`/`CardStringHash`/`CardCode` walk the attr
records, hook registration walks the hook records, instance creation
copies the slot records. RAM holds only the maps and vecs — a few dozen
bytes per card — regardless of how many cards the database carries.

## ROM packing

The ROM card databases use this same payload format: each kind's source
folder (`res/Spells`, …) packs to one resource named after it, holding one
payload per card file (the file's primary and its companions — exactly
what that physical card would carry). The resource is a framed sequence:
a u32 payload count, then per payload a u32 byte length and the payload,
zero-padded to 4-byte alignment so every payload — and with the in-card
offsets, every field — stays word-aligned in ROM. Payloads are ordered by
the primary's (level, name), which is the database order listing pages
show. The packer is `PackCards` in tools/rmake; the loader indexes each
payload in place at boot through the same path a scanned card uses.

## Limits

- Cards per payload: 255 (count byte); in practice a primary and a few
  companions.
- Card record: 64KB (u16 pool/desc offsets; the u32 length is not the
  binding bound). In practice bounded by the tag — ~870 bytes usable on
  the default sticker, ~3.4KB on the large-format card, shared across all
  cards in the payload.
- Attributes, hooks, slots per card: 255 each.
- Title and string values: NUL-terminated, no length cap beyond the
  record's.
