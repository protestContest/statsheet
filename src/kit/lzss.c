#include "kit.h"

/*
The LZSS compressor, emitting the GBA BIOS format LZSSUnComp decodes (see
kit.h LZSSData): groups of eight blocks behind a flag byte — a literal
byte, or a 16-bit backreference of length 3-18 reaching up to 4096 back.
A port of the build-time packer (tools/rmake/src/lzss.c), sharing its
"linked hash" match search: a hash table of the last position of every
trigram, chained through a prev table, so matching needs only the chain
walk, never a window scan. Like the packer, distance-1 references are
never emitted (the BIOS VRAM decompressor can't read the byte just before
the write position), so the output is safe for any decoder.

The save calls this at commit points only — never on a hot path — so the
chain tables live in two short-lived heap allocations (32KB total).
*/

#define LEN_BITS    4
#define DIST_BITS   12
#define MIN_MATCH   3

#define WINDOW_SIZE (1 << DIST_BITS)
#define MAX_MATCH   ((1 << LEN_BITS) - 1 + MIN_MATCH)

#define HASH_BITS   12
#define HASH_SIZE   (1 << HASH_BITS)
#define HASH_MASK   (HASH_SIZE - 1)
#define NO_MATCH    0xFFFFFFFFu

#define HashTrigram(data)        (Hash((data), MIN_MATCH) & HASH_MASK)
#define OutsideWindow(pos, cur)  ((cur) - (pos) > WINDOW_SIZE)

typedef struct {
  u32 capacity;
  u32 index;
  u8 *data;
} DataStream;

typedef struct {
  u32 pos;
  u32 length;
} Match;

typedef struct {
  u32 byte;
  u32 bit;
} BitCursor;

typedef struct {
  u32 *head;   // hash -> pos of last match
  u32 *prev;   // pos (mod window) -> pos of prev match
} HashChain;

// append a new flag byte in the output
static void AdvanceBitCursor(BitCursor *cursor, DataStream *output)
{
  cursor->bit = 0;
  cursor->byte = output->index++;
  output->data[cursor->byte] = 0;
}

// build a match at a given backreference position
static Match BuildMatch(u32 pos, DataStream *input, u32 index)
{
  Match match = {pos, 0};
  for (u32 i = 0; i < MAX_MATCH && index + i < input->capacity; i++) {
    if (input->data[index + i] != input->data[match.pos + i]) break;
    match.length++;
  }
  return match;
}

// find the longest match in the hash chain of the current index
static Match FindMatch(u32 hash, HashChain *chain, DataStream *input, u32 index)
{
  Match empty = {0, 1};
  Match match, longest;

  u32 pos = chain->head[hash];
  if (pos == NO_MATCH) return empty;

  // never distance 1: the BIOS 16-bit decompressor buffers a halfword, so a
  // backreference must reach at least 2 bytes back
  if (index - pos < 2) {
    pos = chain->prev[pos % WINDOW_SIZE];
    if (pos == NO_MATCH) return empty;
  }

  match = BuildMatch(pos, input, index);
  if (OutsideWindow(match.pos, index)) return empty;
  longest = match;

  while (chain->prev[match.pos % WINDOW_SIZE] != NO_MATCH) {
    match = BuildMatch(chain->prev[match.pos % WINDOW_SIZE], input, index);
    if (OutsideWindow(match.pos, index)) break;
    if (match.length > longest.length) {
      longest = match;
      if (match.length == MAX_MATCH) break;
    }
  }

  if (longest.length < MIN_MATCH) return empty;
  return longest;
}

// output either a byte literal or a backreference, and set the flag
static void WriteMatch(Match match, DataStream *input, DataStream *output,
    BitCursor *flags)
{
  if (flags->bit == 8) AdvanceBitCursor(flags, output);

  if (match.length >= MIN_MATCH) {
    output->data[flags->byte] |= 1 << (7 - flags->bit);
    u8 len = (u8)((match.length - MIN_MATCH) << LEN_BITS);
    u16 offset = (u16)(input->index - match.pos - 1);
    output->data[output->index++] = len | ((offset >> 8) & 0x0F);
    output->data[output->index++] = offset & 0xFF;
  } else {
    output->data[output->index++] = input->data[input->index];
  }
  flags->bit++;
}

// for each input byte in the match, add the trigram hash to the chain
static void UpdateHashChain(HashChain *chain, Match match, DataStream *input)
{
  u32 end = Min(input->index + match.length, input->capacity - MIN_MATCH + 1);
  for (u32 i = input->index; i < end; i++) {
    u32 hash = HashTrigram(input->data + i);
    chain->prev[i % WINDOW_SIZE] = chain->head[hash];
    chain->head[hash] = i;
  }
  input->index += match.length;
}

static void LZSSEncode(DataStream *input, DataStream *output)
{
  HashChain chain;
  BitCursor flags;

  chain.head = Alloc(HASH_SIZE*sizeof(u32));
  chain.prev = Alloc(WINDOW_SIZE*sizeof(u32));
  for (u32 i = 0; i < HASH_SIZE; i++) chain.head[i] = NO_MATCH;
  for (u32 i = 0; i < WINDOW_SIZE; i++) chain.prev[i] = NO_MATCH;

  AdvanceBitCursor(&flags, output);

  while (input->index + MIN_MATCH <= input->capacity) {
    u32 hash = HashTrigram(input->data + input->index);
    Match match = FindMatch(hash, &chain, input, input->index);

    // check for a longer match one byte later
    if (input->index + 1 + MIN_MATCH <= input->capacity) {
      u32 hash2 = HashTrigram(input->data + input->index + 1);
      Match match2 = FindMatch(hash2, &chain, input, input->index + 1);
      if (match2.length > match.length + 1) {
        match.length = 1;  // emit the current byte as a literal
        WriteMatch(match, input, output, &flags);
        UpdateHashChain(&chain, match, input);
        match = match2;
      }
    }

    WriteMatch(match, input, output, &flags);
    UpdateHashChain(&chain, match, input);
  }

  // literal blocks for the last bytes of input
  while (input->index < input->capacity) {
    Match match = {0, 1};
    WriteMatch(match, input, output, &flags);
    input->index++;
  }

  // pad to 4 bytes, as the packer does
  while (output->index % 4 != 0) output->data[output->index++] = 0;

  Free(chain.head);
  Free(chain.prev);
}

u32 LZSSComp(u8 *src, u32 len, u8 *dst)
{
  DataStream input, output;
  input.data = src;
  input.index = 0;
  input.capacity = len;
  output.data = dst;
  output.index = 0;
  output.capacity = LZSSCompBound(len);

  // the resource header Uncompress dispatches on: size in the high 24 bits,
  // compression type in bits 4-7
  u32 header = (len << 8) | (LZSS << 4);
  dst[0] = (u8)header;
  dst[1] = (u8)(header >> 8);
  dst[2] = (u8)(header >> 16);
  dst[3] = (u8)(header >> 24);
  output.index = 4;

  LZSSEncode(&input, &output);
  return output.index;
}
