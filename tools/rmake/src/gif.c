#include "gif.h"
#include "lzw.h"
#include "vec.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GIF_ImageBlock        0x2C
#define GIF_ExtensionBlock    0x21
#define GIF_Trailer           0x3B

#define GIF_GraphicControlExt 0xF9
#define GIF_ApplicationExt    0xFF

typedef enum {
  GIF_HeaderStage,
  GIF_ScreenStage,
  GIF_ColorTableStage,
  GIF_ImageColorTableStage,
  GIF_BlockStage,
  GIF_ImageStage,
  GIF_DataStage,
  GIF_DoneStage,
} GIFStage;

typedef enum {
  GIF_Ok,
  GIF_Done,
  GIF_ReadError,   // ran off the end of the file
  GIF_FormatError,
} GIFStatus;

typedef struct {
  u8 *data;
  u32 length;
  u32 pos;
  char *path;
  GIFStage stage;
  LZWDecompressor *decomp;
  GIF *gif;
  GIFImage *image;
} GIFReader;

static bool ReadBytes(GIFReader *r, void *dst, u32 num)
{
  if (r->pos + num > r->length) return false;
  memcpy(dst, r->data + r->pos, num);
  r->pos += num;
  return true;
}

static bool ReadByte(GIFReader *r, u8 *dst)
{
  return ReadBytes(r, dst, 1);
}

static bool ReadU16(GIFReader *r, u32 *dst)
{
  u8 bytes[2];
  if (!ReadBytes(r, bytes, 2)) return false;
  *dst = bytes[0] | (bytes[1] << 8);
  return true;
}

static bool SkipBytes(GIFReader *r, u32 num)
{
  if (r->pos + num > r->length) return false;
  r->pos += num;
  return true;
}

static GIF *NewGIF(void)
{
  GIF *gif = calloc(1, sizeof(GIF));
  if (!gif) {
    fprintf(stderr, "Out of memory\n");
    exit(1);
  }
  return gif;
}

void FreeGIF(GIF *gif)
{
  FreeVec(gif->colors);
  for (u32 i = 0; i < VecCount(gif->images); i++) {
    FreeVec(gif->images[i].colors);
    FreeVec(gif->images[i].pixels);
  }
  FreeVec(gif->images);
  free(gif);
}

static GIFImage *NewGIFImage(GIFReader *r)
{
  GIFImage *image = VecNext(r->gif->images);
  memset(image, 0, sizeof(GIFImage));
  return image;
}

static GIFStatus ReadGIFHeader(GIFReader *r)
{
  char header[6];
  if (!ReadBytes(r, header, 6)) return GIF_ReadError;
  if (header[0] != 'G' || header[1] != 'I' || header[2] != 'F' ||
      header[3] != '8' || (header[4] != '7' && header[4] != '9') || header[5] != 'a') {
    return GIF_FormatError;
  }

  return GIF_Ok;
}

static GIFStatus ReadGIFScreen(GIFReader *r)
{
  if (!ReadU16(r, &r->gif->width)) return GIF_ReadError;
  if (!ReadU16(r, &r->gif->height)) return GIF_ReadError;
  u8 fields;
  if (!ReadByte(r, &fields)) return GIF_ReadError;
  r->gif->hasColorTable = (fields & 0x80) ? true : false;
  if (r->gif->hasColorTable) {
    r->gif->numColors = 1 << ((fields & 0x07) + 1);
  }
  if (!ReadByte(r, &r->gif->background)) return GIF_ReadError;
  u8 aspectRatio;
  if (!ReadByte(r, &aspectRatio)) return GIF_ReadError;

  r->stage = r->gif->hasColorTable ? GIF_ColorTableStage : GIF_BlockStage;
  return GIF_Ok;
}

static GIFStatus ReadGIFColorTable(GIFReader *r)
{
  for (u32 i = 0; i < r->gif->numColors; i++) {
    GIFColor color;
    if (!ReadBytes(r, &color, 3)) return GIF_ReadError;
    VecPush(r->gif->colors, color);
  }

  r->stage = GIF_BlockStage;
  return GIF_Ok;
}

static GIFStatus ReadGIFImageColorTable(GIFReader *r)
{
  GIFImage *image = r->image;
  for (u32 i = 0; i < image->numColors; i++) {
    GIFColor color;
    if (!ReadBytes(r, &color, 3)) return GIF_ReadError;
    VecPush(image->colors, color);
  }

  r->stage = GIF_ImageStage;
  return GIF_Ok;
}

static GIFStatus ReadGIFImageBlock(GIFReader *r)
{
  if (r->image == 0) {
    r->image = NewGIFImage(r);
  }

  if (!ReadU16(r, &r->image->x)) return GIF_ReadError;
  if (!ReadU16(r, &r->image->y)) return GIF_ReadError;
  if (!ReadU16(r, &r->image->width)) return GIF_ReadError;
  if (!ReadU16(r, &r->image->height)) return GIF_ReadError;
  u8 fields;
  if (!ReadByte(r, &fields)) return GIF_ReadError;
  r->image->hasColorTable = (fields & 0x80) ? true : false;
  r->image->interlaced = (fields & 0x40) ? true : false;
  if (r->image->hasColorTable) {
    r->image->numColors = 1 << ((fields & 0x07) + 1);
  }

  r->stage = r->image->hasColorTable ? GIF_ImageColorTableStage : GIF_ImageStage;
  return GIF_Ok;
}

// skips a chain of data sub-blocks: (length, bytes) pairs ending with a zero length
static GIFStatus SkipSubBlocks(GIFReader *r)
{
  u8 blockSize;
  if (!ReadByte(r, &blockSize)) return GIF_ReadError;
  while (blockSize != 0) {
    if (!SkipBytes(r, blockSize)) return GIF_ReadError;
    if (!ReadByte(r, &blockSize)) return GIF_ReadError;
  }

  return GIF_Ok;
}

static GIFStatus ReadGIFGraphicControlExt(GIFReader *r)
{
  r->image = NewGIFImage(r);

  u8 blockSize;
  if (!ReadByte(r, &blockSize)) return GIF_ReadError;
  if (blockSize != 4) return GIF_FormatError;
  u8 fields;
  if (!ReadByte(r, &fields)) return GIF_ReadError;
  r->image->disposal = (fields & 0x1C) >> 2;
  r->image->hasTransparent = (fields & 0x01) ? true : false;
  u32 delay;
  if (!ReadU16(r, &delay)) return GIF_ReadError;
  r->image->delay = delay * 10; // stored in centiseconds
  if (!ReadByte(r, &r->image->transparentColor)) return GIF_ReadError;
  u8 terminator;
  if (!ReadByte(r, &terminator)) return GIF_ReadError;
  if (terminator != 0) return GIF_FormatError;

  return GIF_Ok;
}

static GIFStatus ReadGIFApplicationExt(GIFReader *r)
{
  u8 blockSize;
  if (!ReadByte(r, &blockSize)) return GIF_ReadError;
  if (blockSize != 11) return GIF_FormatError;

  char appId[9] = {0};
  char appAuth[4] = {0};
  if (!ReadBytes(r, appId, 8)) return GIF_ReadError;
  if (!ReadBytes(r, appAuth, 3)) return GIF_ReadError;

  if (strcmp(appId, "NETSCAPE") == 0 && strcmp(appAuth, "2.0") == 0) {
    if (!ReadByte(r, &blockSize)) return GIF_ReadError;
    u8 block[255];
    if (!ReadBytes(r, block, blockSize)) return GIF_ReadError;
    if (blockSize == 3 && block[0] == 1) {
      r->gif->numIterations = block[2] << 8 | block[1];
      r->gif->loop = true;
    }
  }

  return SkipSubBlocks(r);
}

static GIFStatus ReadGIFExtensionBlock(GIFReader *r)
{
  u8 type;
  if (!ReadByte(r, &type)) return GIF_ReadError;

  switch (type) {
  case GIF_GraphicControlExt:
    return ReadGIFGraphicControlExt(r);
  case GIF_ApplicationExt:
    return ReadGIFApplicationExt(r);
  default:
    // comment, plain text, or something unknown: nothing we want. all extensions
    // are structured as sub-blocks, so they can be skipped without understanding them.
    return SkipSubBlocks(r);
  }
}

static GIFStatus ReadGIFBlock(GIFReader *r)
{
  u8 blockType;
  if (!ReadByte(r, &blockType)) return GIF_ReadError;

  switch (blockType) {
  case GIF_ImageBlock:
    return ReadGIFImageBlock(r);
  case GIF_ExtensionBlock:
    r->stage = GIF_BlockStage;
    return ReadGIFExtensionBlock(r);
  case GIF_Trailer:
    r->stage = GIF_DoneStage;
    return GIF_Ok;
  default:
    return GIF_FormatError;
  }
}

static GIFStatus ReadGIFImageData(GIFReader *r)
{
  u8 symbolSize;
  if (!ReadByte(r, &symbolSize)) return GIF_ReadError;
  if (symbolSize > 8) return GIF_FormatError;

  if (r->decomp) FreeLZWDecompressor(r->decomp);
  r->decomp = NewLZWDecompressor(symbolSize);
  r->stage = GIF_DataStage;

  return GIF_Ok;
}

static GIFStatus ReadGIFDataBlock(GIFReader *r)
{
  u8 blockSize;
  if (!ReadByte(r, &blockSize)) return GIF_ReadError;
  if (blockSize == 0) {
    r->image->pixels = r->decomp->buffer;
    r->decomp->buffer = 0;
    r->image = 0;
    r->stage = GIF_BlockStage;
    return GIF_Ok;
  }

  u8 imageData[255];
  if (!ReadBytes(r, imageData, blockSize)) return GIF_ReadError;

  LZWDecompressChunk(r->decomp, imageData, blockSize);
  return GIF_Ok;
}

static GIFStatus ReadGIFChunk(GIFReader *r)
{
  switch (r->stage) {
  case GIF_HeaderStage:
    r->stage = GIF_ScreenStage;
    return ReadGIFHeader(r);
  case GIF_ScreenStage:
    return ReadGIFScreen(r);
  case GIF_ColorTableStage:
    return ReadGIFColorTable(r);
  case GIF_ImageColorTableStage:
    return ReadGIFImageColorTable(r);
  case GIF_BlockStage:
    return ReadGIFBlock(r);
  case GIF_ImageStage:
    return ReadGIFImageData(r);
  case GIF_DataStage:
    return ReadGIFDataBlock(r);
  case GIF_DoneStage:
    return GIF_Done;
  }

  return GIF_FormatError;
}

GIF *ReadGIF(char *path)
{
  FILE *file = fopen(path, "rb");
  if (!file) {
    fprintf(stderr, "Could not open \"%s\"\n", path);
    exit(1);
  }

  GIFReader r = {0};
  fseek(file, 0, SEEK_END);
  r.length = ftell(file);
  fseek(file, 0, SEEK_SET);
  r.data = malloc(r.length);
  if (fread(r.data, r.length, 1, file) != 1) {
    fprintf(stderr, "Could not read \"%s\"\n", path);
    exit(1);
  }
  fclose(file);

  r.path = path;
  r.gif = NewGIF();

  GIFStatus status = GIF_Ok;
  while (status == GIF_Ok) {
    status = ReadGIFChunk(&r);
  }
  if (status != GIF_Done) {
    char *problem = (status == GIF_ReadError) ? "Unexpected end of file" : "Format error";
    fprintf(stderr, "%s in \"%s\" at byte %u\n", problem, path, r.pos);
    exit(1);
  }

  free(r.data);
  if (r.decomp) FreeLZWDecompressor(r.decomp);
  return r.gif;
}

void PrintGIF(GIF *gif)
{
  printf("GIF %ux%u\n", gif->width, gif->height);
  if (gif->hasColorTable) {
    printf("  Global color table: %u colors (background: %u)\n", gif->numColors, gif->background);
  }
  if (gif->loop) {
    printf("  Loops: %u iterations\n", gif->numIterations);
  }

  printf("  %u images:\n", VecCount(gif->images));
  for (u32 i = 0; i < VecCount(gif->images); i++) {
    GIFImage *image = &gif->images[i];
    printf("    [%u] %ux%u at (%u, %u), %u pixels", i, image->width, image->height,
           image->x, image->y, VecCount(image->pixels));
    if (image->hasColorTable) printf(", local color table (%u colors)", image->numColors);
    if (image->hasTransparent) printf(", transparent: %u", image->transparentColor);
    if (image->interlaced) printf(", interlaced");
    if (image->delay > 0) printf(", delay: %u ms", image->delay);
    if (image->disposal == GIF_NoDisposal) printf(", disposal: none");
    if (image->disposal == GIF_BackgroundDisposal) printf(", disposal: background");
    if (image->disposal == GIF_PreviousDisposal) printf(", disposal: previous");
    printf("\n");
  }
}
