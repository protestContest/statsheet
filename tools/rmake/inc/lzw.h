#pragma once

/*
LZW decompressor for GIF image data. Ported from Moon3D (decompress side only).

GIF image data arrives in sub-blocks of up to 255 bytes, so decompression is chunked: codes may
straddle a chunk boundary, in which case the partial bits are saved and completed on the next call.
Decompressed symbols accumulate in `buffer`, a vec (see vec.h).
*/

#define LZW_MAX_CODE_SIZE   12
#define LZW_MAX_NUM_CODES   (1 << LZW_MAX_CODE_SIZE)

typedef struct {
  u32 prefix;
  u8 ext;
  u32 code;
  u32 length;
} LZWDictEntry;

typedef struct {
  u32 symbolSize;
  u32 codeSize;
  u32 nextCode;
  u32 stopCode;
  u32 clearCode;
  u32 curCode;
  u32 savedBits;
  u32 numBitsSaved;
  u32 chunkNum;
  bool stopped;
  u8 *buffer; // vec of decompressed symbols
  LZWDictEntry dictionary[LZW_MAX_NUM_CODES];
} LZWDecompressor;

LZWDecompressor *NewLZWDecompressor(u32 symbolSize);
void FreeLZWDecompressor(LZWDecompressor *comp);
u32 LZWDecompressChunk(LZWDecompressor *comp, void *src, u32 srcLength);
