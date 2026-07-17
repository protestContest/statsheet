# Card Binary Format

The compiled form of a card's payload: what the packer emits from card files
(see "card authoring.md" for the source syntax) and what the app parses out
of the scan path and the ROM card database. Version 0.

One format serves every kind — feature, effect, item, spell. A card is a
kind byte, a name, a flat list of typed attributes, and a description; the
kind decides which attributes the loader looks for, but the encoding is
identical. A spell's `level`/`school` are attributes exactly as a feature's
`level`/`subclass` are, so the same loader (and the same resident card
arena) handles a ROM-packed standard card and a scanned card without a
branch — the design's "ROM defs and scanned cards share one structure."

A physical card carries one payload. On an NFC tag, the payload travels as
a single resource data block (res archive v0, written by the write-station
tool); the format below is the *content* of that block. Because
descriptions are individually compressed inside it, the outer block is
typically stored uncompressed — the write tool picks whichever is smaller
automatically.

All multibyte integers are little-endian. All offsets are measured from the
start of the payload.

## Layout

```
+----------------------+
| version         (1)  |  0
| card count      (1)  |  >= 1; card 0 is the primary
+======================+
| card 0               |
+----------------------+
| card 1 (companion)   |
/                      /
+----------------------+
```

Each card:

```
+----------------------------+
| card data length      (3)  |  total bytes of this card, including
|                            |  this field — skip = advance this many
| card type             (1)  |  ASCII: 'F' feature, 'E' effect,
|                            |         'S' spell, 'I' item
| title            (NUL-str) |  the card's name; its ID is Hash(title)
| attribute count       (1)  |
| attributes...              |
| padding to 4-byte align    |  0x00 bytes, so the description's
|                            |  u32 header is aligned
| description                |  embedded resource data block
+----------------------------+
```

Each attribute:

```
+----------------------+
| value type      (1)  |
| name hash       (4)  |  e.g. Hash("onuse"), Hash("level")
| value                |  encoding per value type
+----------------------+
```

Value types:

| Type | Encoding | Meaning |
|---|---|---|
| 0 | 4-byte integer | numbers and bitmasks (level, flags, attrs) |
| 1 | NUL-terminated string | display string; **interned** at load (registered in the hash→text map, referenced by hash thereafter) |
| 2 | NUL-terminated statlang code | executable text; **not interned** — kept at a stable address in the resident copy and run in place |
| 3 | 4-byte scope hash, then NUL-terminated statlang code | a scoped hook callback: the scope hash selects the lifecycle window it is live for, the code is the callback body |
| 4 | slot count (1), then that many (4-byte name hash, 4-byte integer) pairs | private state slots and their initial values |

Type 3 (hook) is the only place a name hash may repeat within a card: the
same hook name may appear any number of times — under several scopes (a
`prepared`-scoped and an `equipped`-scoped `preroll`, say) or within one —
and each entry is an independent callback, registered separately over its
scope's window. That is how a card answers an offer-shaped hook more than
once: a versatile weapon's two `listattacks` entries are its two grips.
For every other type, a repeated name hash is an error.

Type 4 (state) is pre-parsed by the packer, not evaluated at load: the
loader copies the (name hash, initial value) pairs straight into the
instance's slot table, so a card can be reconstituted without running any
statlang — the property that lets the whole ROM set and a scanned card load
through the same eval-free path. Each slot value is a constant: an integer
literal stored as-is, or a string constant stored as its hash (slots are
`i32`, and a string slot holds a hash). `^State` matches a slot by its name
hash.

The description is an embedded resource data block per "res archive.md":
a u32 header — uncompressed size in the high 24 bits, compression type in
bits 4–7 — followed by the data, normally LZSS-compressed. A zero-length
description is permitted (a header of 0, no data). Descriptions stay
compressed in the resident card arena; GetDescription decompresses one
into the heap on demand, the same contract as ROM descriptions.

## Attribute keys

The key namespace is the card-file entry names — canonically lowercase —
hashed exactly as written (see "card authoring.md", Card files). The packer
decides an entry's value type from two small closed vocabularies plus the
literal shape of the value; the loader never needs the key to know the type,
because the type byte carries it.

**Code keys** — emitted as code (type 2). A fixed vocabulary: every
lifecycle edge (`onadd`, `onremove`, `onequip`, `onunequip`, `onattune`,
`onunattune`, `onprepare`, `onunprepare`, `onunconcentrate`, `onuse`,
`onedit`) plus `viewdef`. `viewdef` sits here rather than among the generic attributes so
that its statlang value is never mistaken for a bare-word string.

**Hook keys** — emitted as hooks (type 3). A fixed vocabulary of hook names
(`preroll`, `postroll`, `listattacks`, `castoffers`, `spellcast`,
`shortrest`, `longrest`, `damage`, `predamage`, `preadd`, `levelup`,
`preparedspells`, …). An optional `, scope` on the source entry sets the scope hash; omitted,
the scope is `assigned`.

**`state`** — emitted as a slot table (type 4), from the `{ slot: value, … }`
list.

**Everything else is a generic attribute**, typed by the value's literal
shape: a bare integer → integer (0); anything else → string (1), stored as
its hash. No quoting is needed — `level: 2` is an integer, `school:
Divination` and `duration: 1 min` are strings. This is where a kind's
metadata lives, open-endedly: a feature's `subclass`, a spell's `school`/
`time`/`range`/`duration`, an item's `flags`, the shared `attrs` bitmask
(Verbal 1, Somatic 2, Concentration 4, Ritual 8, Effect 16). Adding a new
metadata field needs no vocabulary change — it is just another attribute the
loader reads if its kind cares and skips if not.

The loader dispatches on the type byte, not the key, so a key it does not
recognize is skippable data rather than a parse error.

## Hashing

Name hashes, scope hashes, string-slot values, the title's ID, and statlang
string hashes are all the same function — the app's HashStr — and the packer
must match it bit-for-bit, hashing the text exactly as written (`Hash("onuse")`,
`Hash("prepared")`, lowercase). The scope hashes are `Hash("assigned")`,
`Hash("equipped")`, `Hash("attuned")`, `Hash("prepared")`; the loader maps
each to its `SCOPE_*` window. A mismatch produces cards that load but never
fire; there is no runtime check that can catch it.

## ROM packing

The ROM card databases use this same payload format: each kind's source
folder (`res/Spells`, …) packs to one resource named after it, holding one
payload per card file (the file's primary and its companions — exactly what
that physical card would carry). The resource is a framed sequence: a u32
payload count, then per payload a u32 byte length and the payload,
zero-padded to 4-byte alignment so every payload — and so every embedded
description header — stays word-aligned in ROM. Payloads are ordered by the
primary's (level, name), which is the database order listing pages show.
The packer is `PackCards` in tools/rmake; the loader registers each payload
in place at boot through the same parser a scanned card uses.

## Limits

- Cards per payload: 255 (count byte); in practice a primary and a few
  companions.
- Card record: 16MB (24-bit length); in practice bounded by the tag —
  ~870 bytes usable on the default sticker, ~3.4KB on the large-format
  card, shared across all cards in the payload.
- Attributes per card: 255.
- Title and string values: NUL-terminated, no length cap beyond the
  record's.
