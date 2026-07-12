# Card Binary Format

The compiled form of a physical card's payload: what the packer emits from
card files (see "card authoring.md" for the source syntax) and what the app
parses out of the scan path and the ROM card database. Version 0.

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

Duplicate name hashes within one card are disallowed; the packer rejects
them. (A hook that needs several behaviors branches or offers within its
one expression.)

The description is an embedded resource data block per "res archive.md":
a u32 header — uncompressed size in the high 24 bits, compression type in
bits 4–7 — followed by the data, normally LZSS-compressed. A zero-length
description is permitted (a header of 0, no data). Descriptions stay
compressed in the resident card arena; GetDescription decompresses one
into the heap on demand, the same contract as ROM descriptions.

## Attribute keys

The key namespace is the card-file entry names — canonically lowercase —
hashed exactly as written (see "card authoring.md", Card files).
Expected types:

- integer (0): `level`, `flags`, `attrs` (Verbal 1, Somatic 2,
  Concentration 4, Ritual 8)
- string (1): `school`, `time`, `range`, `duration`
- code (2): every lifecycle edge (`onadd`, `onequip`, `onuse`, …), every
  hook name (`preroll`, `listattacks`, …), `viewdef`, and `state` (a list
  expression of name/initial-value pairs, run at assignment to initialize
  the instance's private state)

The loader dispatches on the type byte, not the key, so unknown keys are
skippable data rather than parse errors.

## Hashing

Name hashes, the title's ID, and statlang string hashes are all the same
function — the app's HashStr — and the packer must match it bit-for-bit,
hashing the key text exactly as written (`Hash("onuse")`, lowercase).
A mismatch produces cards that load but never fire; there is no runtime
check that can catch it.

## Limits

- Cards per payload: 255 (count byte); in practice a primary and a few
  companions.
- Card record: 16MB (24-bit length); in practice bounded by the tag —
  ~870 bytes usable on the default sticker, ~3.4KB on the large-format
  card, shared across all cards in the payload.
- Attributes per card: 255.
- Title and string values: NUL-terminated, no length cap beyond the
  record's.
