#include "lzw.h"
#include "vec.h"
#include <stdlib.h>
#include <assert.h>

// Bit stream reader (LSB-first, as GIF packs its codes)

typedef struct {
  u8 *data;
  u32 length;
  u32 byte;
  u32 bit;
} BitStream;

#define BitsLeft(stream)  ((stream)->length*8 - ((stream)->byte)*8 - (stream)->bit)

static void InitBitStream(BitStream *stream, void *data, u32 length)
{
  stream->data = data;
  stream->length = length;
  stream->byte = 0;
  stream->bit = 0;
}

static u32 ReadBitsRight(BitStream *stream, u32 numBits)
{
  if (numBits == 0 || stream->byte >= stream->length) return 0;

  u32 bitsRead = Min(numBits, 8 - stream->bit);
  u8 mask = (u8)(~(0xFF << bitsRead)) << stream->bit;
  u32 result = (mask & stream->data[stream->byte]) >> stream->bit;

  stream->bit = (stream->bit + bitsRead) % 8;
  if (stream->bit == 0) {
    stream->byte++;
    if (bitsRead < numBits) {
      return (ReadBitsRight(stream, numBits - bitsRead) << bitsRead) | result;
    }
  }

  return result;
}

// LZW decompression

static void ResetDictCodes(LZWDecompressor *comp)
{
  comp->codeSize = comp->symbolSize + 1;
  comp->nextCode = 1 << comp->symbolSize;
  comp->clearCode = comp->nextCode++;
  comp->stopCode = comp->nextCode++;
}

LZWDecompressor *NewLZWDecompressor(u32 symbolSize)
{
  assert(symbolSize <= 8);

  LZWDecompressor *comp = calloc(1, sizeof(LZWDecompressor));
  assert(comp);
  comp->symbolSize = symbolSize;
  ResetDictCodes(comp);

  for (u32 i = 0; i < (u32)1 << symbolSize; i++) {
    comp->dictionary[i].code = i;
    comp->dictionary[i].prefix = i;
    comp->dictionary[i].ext = i;
    comp->dictionary[i].length = 1;
  }

  return comp;
}

void FreeLZWDecompressor(LZWDecompressor *comp)
{
  FreeVec(comp->buffer);
  free(comp);
}

// reads a code. if there aren't enough bits for a whole one, saves what's left for the next chunk
static bool ReadCompressionCode(LZWDecompressor *comp, u32 *code, BitStream *in)
{
  u32 bitsLeft = BitsLeft(in);
  if (bitsLeft < comp->codeSize) {
    comp->savedBits = ReadBitsRight(in, bitsLeft);
    comp->numBitsSaved = bitsLeft;
    assert(in->bit == 0);
    return false;
  } else {
    *code = ReadBitsRight(in, comp->codeSize);
    return true;
  }
}

static u32 WriteSymbolString(LZWDecompressor *comp, LZWDictEntry *entry)
{
  u32 length = entry->length;
  u8 buf[length];

  for (u32 i = 0; i < length; i++) {
    buf[length - i - 1] = entry->ext;
    entry = &comp->dictionary[entry->prefix];
  }

  for (u32 i = 0; i < length; i++) {
    VecPush(comp->buffer, buf[i]);
  }

  return length;
}

static u8 SymbolStringHead(LZWDecompressor *comp, LZWDictEntry *entry)
{
  while (entry->prefix != entry->ext) {
    entry = &comp->dictionary[entry->prefix];
  }

  return entry->ext;
}

u32 LZWDecompressChunk(LZWDecompressor *comp, void *src, u32 srcLength)
{
  BitStream in;
  InitBitStream(&in, src, srcLength);
  u32 numSymbols = 0;
  u32 code;

  // on the first chunk, initialize the dict by processing the first code
  if (comp->chunkNum == 0) {
    if (!ReadCompressionCode(comp, &code, &in)) return 0;

    // skip past any clear codes
    while (code == comp->clearCode) {
      if (!ReadCompressionCode(comp, &code, &in)) return 0;
    }
    numSymbols += WriteSymbolString(comp, &comp->dictionary[code]);
  } else {
    code = comp->curCode;
  }

  comp->chunkNum++;

  // read all codes until stop or we run out of data
  while (!comp->stopped && in.byte < srcLength) {
    comp->curCode = code;

    if (comp->numBitsSaved > 0) {
      // read the rest of a partially-read code from the previous chunk
      u32 bitsNeeded = comp->codeSize - comp->numBitsSaved;
      u32 highBits = ReadBitsRight(&in, bitsNeeded);
      code = (highBits << comp->numBitsSaved) | comp->savedBits;
      comp->savedBits = 0;
      comp->numBitsSaved = 0;
    } else {
      // read a code. if we can't read the whole thing, bail until the next chunk
      if (!ReadCompressionCode(comp, &code, &in)) break;
    }

    if (code > comp->nextCode) {
      // corrupt chunk
      return numSymbols;
    }

    if (code == comp->stopCode) {
      comp->stopped = true;
      break;
    } else if (code == comp->clearCode) {
      // reset the dict and process the first code (as in the beginning)
      ResetDictCodes(comp);
      while (code == comp->clearCode) {
        if (!ReadCompressionCode(comp, &code, &in)) return numSymbols;
      }
      if (code == comp->stopCode) {
        comp->stopped = true;
        break;
      }
      numSymbols += WriteSymbolString(comp, &comp->dictionary[code]);
      continue;
    } else {
      // add new code to the dictionary
      if (comp->nextCode < LZW_MAX_NUM_CODES) {
        comp->dictionary[comp->nextCode].code = comp->nextCode;
        comp->dictionary[comp->nextCode].prefix = comp->curCode;
        comp->dictionary[comp->nextCode].ext = (code == comp->nextCode)
                ? SymbolStringHead(comp, &comp->dictionary[comp->curCode])   // KwKwK case
                : SymbolStringHead(comp, &comp->dictionary[code]);
        comp->dictionary[comp->nextCode].length = comp->dictionary[comp->curCode].length + 1;
      }
      numSymbols += WriteSymbolString(comp, &comp->dictionary[code]);
    }

    if (comp->nextCode < LZW_MAX_NUM_CODES) {
      // update next code and code size, if the dict isn't full
      comp->nextCode++;
      if (comp->nextCode == (u32)1 << comp->codeSize && comp->codeSize < LZW_MAX_CODE_SIZE) {
        comp->codeSize++;
      }
    }

    // if the block had a whole number of codes, we need to save the code for the next chunk
    if (in.byte >= srcLength) {
      comp->curCode = code;
    }
  }

  return numSymbols;
}
