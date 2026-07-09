# Resource Archive Format

The resource archive format is a general container file format. It can store arbitrary data blobs by
name, and supports compression and encryption.

## Limits

Each data blob is limited to an uncompressed size representable in 24 bits, i.e. 16MB. The total
file size of an archive is limited to 4GB.

## Format

All multibyte fields are little-endian. All unspecified fields must be 0. This document describes
version 1, except where specified.

```
     +----------------+
     | magic          |
     | flags          |
     | crc32          |
     +================+
     | item count     |  \
     +----------------+  |
     | item1 ID       |  |
  +-╴| item1 offset   |  |
  |  +----------------+  +- Item map
  |  | item2 ID       |  |
+-|--| item2 offset   |  |
| |  +----------------+  |
| |  | EOF ID         |  |
| |  | EOF offset     |  /
| |  +================+
| +->| item1 header   |
|    | item1 data     |
|    /                /
|    +----------------+
+--->| item2 header   |
     | item2 data     |
     /                /
     +----------------+
```

### Header

The file begins with a header:

- Magic bytes: 0x52, 0x45, 0x53, 0x00
- Flags word
- Checksum: standard CRC32 of the whole file (with the checksum as 0)

The flags word includes this information:

- bits 0-7: version (0 or 1)
- bits 8-11: encryption type:
  - 0x0: none
  - 0x1: ChaCha
  - 0x2: AES
  - 0xF: custom
- bits 12-15: encryption argument
  - For ChaCha, the number of rounds divided by 4 (so 2 == 8 rounds, 5 == 20 rounds). Must not be 0.
- bits 16-31: reserved (0)

### Encryption

> In version 0, encryption is not supported and must be 0.

When encryption is enabled, each data block is encrypted with the given cipher. The exact format of
the encrypted block depends on the encryption type; for "custom", it's undefined. For both ChaCha
and AES, the format is:

- 12 byte IV
- Ciphertext: block data, including compression header and padding
- HMAC tag: HMAC-SHA256(Concat(iv, ciphertext))

ChaCha uses the IETF layout, with a 32-bit little-endian block counter starting at 0. AES uses
AES-256-CTR, with counter block = Concat(IV, block counter) (where the block counter is 32-bit big-
endian, starting at 0).

The ciphertext is the data block, including compression header, plus any padding to align to 4
bytes. The length of the ciphertext can be derived from neighboring offsets in the item map. The
cipher key is derived from a password with SHA256(password); the HMAC key is similarly derived with
SHA256(Concat(password, "mac")).

For effective security, IVs must be unique per key.

### Item Map

The item map follows the header. It begins with a count of items, followed by a list of (ID,
offset) pairs for each item, and ends with the end-of-file item. The count is the number of items,
including the names item (if present), but excluding the end-of-file item. An item ID is the DJB2
hash of its name. Each item offset points to the start of the item data from the beginning of the
file. The item map must be sorted by ID. The end-of-file item's ID is 0xFFFFFFFF and its offset
points to the end of the file. All item offsets must be aligned to 4 bytes. The IDs 0 and
0xFFFFFFFF are reserved. IDs must be unique.

The names of the items may optionally be included. If included, the names are stored in the item
names block, which is a normal data block with ID 0. Within the block, item names are null-
terminated strings, and must appear in the same order as the item map. The item names block itself
and the end-of-file block are unnamed, and have no entry in the item names block.

```
 Item map                    Name data
+----------------+          +----------------+
| item count     |  +------>| names header   |
+----------------+  | +---->| "item1"        /
| names ID (0)   |  | | +-->/ "item2"        /
| names offset   |--+ | |   +----------------+
+----------------+    | |
| item1 ID       |----+ |
| item1 offset   |      |
+----------------+      |
| item2 ID       |------+
| item2 offset   |
+----------------+
```

### Data Blocks

Each (unencrypted) item block begins with a header. The high 24 bits are the item's uncompressed
size. The low 8 bits are flags:

```
  3         2         1
 109876543210987654321098 7654 3210
+------------------------+----+----+
|                        |    |    |
+------------------------+----+----+
                       |    |    |
Uncompressed Size------+    |    |
Compression type------------+    |
Argument-------------------------+
```

- Bit 0-3: Compression argument
  - For huffman, data bit size
  - For sub-filter, data unit size in bytes (1 or 2)
- Bit 4-5: Compression type/options:
  - Uncompressed: 0
  - LZSS: 1
  - Huffman: 2
  - Run length: 3
- Bit 6: set if the data includes another compression header
- Bit 7: data is sub-filtered (applied before compression)

> In version 0, LZSS compression must not specify a distance of 1.
> In version 0, huffman data bit size must be 4 or 8.
> In version 0, bit 6 must be 0
> In version 0, bit 7 is exclusive with bits 4-5

### Compression: LZSS

The compressed data format is a list of blocks. Each block begins with a flag byte, followed by 8
data blocks. A data block is either a literal byte or a back-reference. Each bit in the flag byte
(MSB-first) specifies the type of the following data block: 0 for literal, 1 for back-reference.

A back-reference is a 2-byte value with this format:

```
Byte 1      Byte 2
+--------+  +--------+
|NNNNDDDD|  |DDDDDDDD|
+--------+  +--------+
```

The top 4 bits of the first byte form N, which is the number of bytes to copy minus 3. The lower 4
bits of the first byte are the most significant bits of the displacement value D, with the second
byte forming the least significant bits. The displacement specifies to copy from the destination - D
- 1.

For example, if the backreference is `37 04`:

- N = 0b0011 = 3
- D = 0b0111_00000100 = 1796

So the decoder should copy 6 bytes into the destination from (dest - 1797).

### Compression: Huffman

The compressed data format is:

- Tree size (1 byte): size of the tree table / 2 - 1. The bitstream begins at `(tree size + 1)*2`
  after this byte.
- Tree table (list of 8-bit nodes, starting with the root node)
  - Root node and non-data-child nodes:
    - Bit 0-5: offset to next child node
      - Left child is at `(cur & ~1) + offset * 2 + 2`
      - Right child is at `(cur & ~1) + offset * 2 + 2 + 1`
    - Bit 6: Right child is data node
    - Bit 7: Left child is data node
  - Data nodes: value of symbol (upper bits must be 0)
- Bitstream, stored in units of 32-bits, MSB-first:
  - 0: left child
  - 1: right child

### Compression: Run length

The compressed data format is a list of runs. Each run begins with a flag byte. Flag bit 7
determines the run type (0 = uncompressed, 1 = compressed). Flag bits 0-6 are the length parameter
L. For uncompressed runs, L+1 literal bytes follow the flag byte. For compressed runs, one byte
follows the flag byte, which is repeated L+3 times.

For example, the compressed stream `02 AB CD EF 83 55` expands to:

- Run 1: 02 (uncompressed, 3 bytes) -> `AB CD EF`
- Run 2: 83 (compressed, 6 bytes) -> `55 55 55 55 55 55`
- Result: `AB CD EF 55 55 55 55 55 55`

### Compression: Sub-filter

The sub-filter scheme isn't actually compression. Instead, it's a transformation of the original
data into differences. When the data unit size is 1, it operates on bytes; when the data unit size
is 2, it operates on 16-bit chunks. The first chunk is copied verbatim. Then, each subequent chunk
is replaced with the difference with its predecessor. Differences are calculated with wrapping
arithmetic. For example:

```
unfiltered:   10  11  12  13  14  15  16  17  18  19
filtered:     10  +1  +1  +1  +1  +1  +1  +1  +1  +1
```

## Convention: File Archives

When packing files into a resource archive, each file will be an item in the archive. The file's
path relative to the archive root will be the item's name, and should use "/" as the path separator.
