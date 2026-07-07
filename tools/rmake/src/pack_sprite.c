#include "pack_sprite.h"
#include "gif.h"
#include "lzss.h"
#include "vec.h"
#include "../../inc/kit/res.h"
#include <stdlib.h>
#include <string.h>

typedef struct {
  u32 width;
  u32 height;
  u8 shapeSize;
} ObjSize;

// the twelve legal object sizes, ordered by area so the first fit is the smallest
static const ObjSize objSizes[] = {
  {8,  8,  0x0},
  {16, 8,  0x1},
  {8,  16, 0x2},
  {16, 16, 0x4},
  {32, 8,  0x5},
  {8,  32, 0x6},
  {32, 16, 0x9},
  {16, 32, 0xA},
  {32, 32, 0x8},
  {64, 32, 0xD},
  {32, 64, 0xE},
  {64, 64, 0xC},
};

static void PackSpriteError(ResInfo *info, char *msg)
{
  fprintf(stderr, "%s: %s\n", info->path, msg);
  exit(1);
}

#define ToRGB15(c)  (((c).r >> 3) | (((c).g >> 3) << 5) | (((c).b >> 3) << 10))

// a frame's pixel, remapped so 0 is transparent and colors are 1..numColors
static u8 RemapPixel(GIFImage *image, u8 *remap, u32 x, u32 y)
{
  u8 pixel = image->pixels[y*image->width + x];
  if (image->hasTransparent && pixel == image->transparentColor) return 0;
  return remap[pixel];
}

void PackSprite(ResInfo *info)
{
  GIF *gif = ReadGIF(info->path);
  u32 numFrames = VecCount(gif->images);

  if (numFrames == 0) PackSpriteError(info, "GIF has no images");
  if (numFrames > 0xFFFF) PackSpriteError(info, "too many frames");
  if (!gif->hasColorTable) PackSpriteError(info, "GIF has no global color table");
  if (gif->width > 64 || gif->height > 64) PackSpriteError(info, "canvas is larger than 64x64");

  // find the smallest object size that fits the canvas
  const ObjSize *obj = 0;
  for (u32 i = 0; i < ArrayCount(objSizes); i++) {
    if (objSizes[i].width >= gif->width && objSizes[i].height >= gif->height) {
      obj = &objSizes[i];
      break;
    }
  }
  if (!obj) PackSpriteError(info, "no object size fits the canvas");

  for (u32 i = 0; i < numFrames; i++) {
    GIFImage *image = &gif->images[i];
    if (image->interlaced) PackSpriteError(info, "interlaced GIFs are unsupported");
    if (image->hasColorTable) PackSpriteError(info, "local color tables are unsupported");
    if (image->disposal != GIF_AnyDisposal && image->disposal != GIF_BackgroundDisposal) {
      PackSpriteError(info, "frames must dispose to background (or not specify)");
    }
    if (image->x + image->width > gif->width || image->y + image->height > gif->height) {
      PackSpriteError(info, "frame extends outside the canvas");
    }
    if (VecCount(image->pixels) != image->width * image->height) {
      PackSpriteError(info, "frame pixel data is incomplete");
    }
    for (u32 p = 0; p < VecCount(image->pixels); p++) {
      if (image->pixels[p] >= gif->numColors) PackSpriteError(info, "pixel outside color table");
    }
  }

  // find every color used opaquely in any frame, and remap so they're contiguous from 1
  bool opaque[256] = {0};
  for (u32 i = 0; i < numFrames; i++) {
    GIFImage *image = &gif->images[i];
    for (u32 p = 0; p < VecCount(image->pixels); p++) {
      u8 pixel = image->pixels[p];
      if (!(image->hasTransparent && pixel == image->transparentColor)) opaque[pixel] = true;
    }
  }

  u8 remap[256] = {0};
  u32 numColors = 0;
  u16 palette[255];
  for (u32 i = 0; i < 256; i++) {
    if (!opaque[i]) continue;
    palette[numColors] = ToRGB15(gif->colors[i]);
    remap[i] = ++numColors;
  }

  if (numColors > 255) PackSpriteError(info, "too many colors");
  u32 bpp = (numColors <= 15) ? 4 : 8;

  for (u32 i = 0; i < numColors; i++) {
    for (u32 j = i + 1; j < numColors; j++) {
      if (palette[i] == palette[j]) {
        fprintf(stderr, "Warning: %s: colors %u and %u are equal at 15-bit depth\n", info->path, i+1, j+1);
      }
    }
  }

  // composite each frame onto an object-sized canvas, then serialize its tiles in 1D order
  u32 frameBytes = obj->width * obj->height * bpp / 8;
  u8 *tiles = malloc(frameBytes * numFrames);
  u8 *canvas = malloc(obj->width * obj->height);
  u8 *out = tiles;

  for (u32 i = 0; i < numFrames; i++) {
    GIFImage *image = &gif->images[i];

    // every frame disposes to background, so the canvas resets to transparent each time
    memset(canvas, 0, obj->width * obj->height);
    for (u32 y = 0; y < image->height; y++) {
      for (u32 x = 0; x < image->width; x++) {
        canvas[(image->y + y)*obj->width + image->x + x] = RemapPixel(image, remap, x, y);
      }
    }

    for (u32 ty = 0; ty < obj->height/8; ty++) {
      for (u32 tx = 0; tx < obj->width/8; tx++) {
        for (u32 row = 0; row < 8; row++) {
          u8 *pixels = canvas + (ty*8 + row)*obj->width + tx*8;
          if (bpp == 4) {
            for (u32 b = 0; b < 4; b++) {
              *out++ = pixels[2*b] | (pixels[2*b+1] << 4);
            }
          } else {
            memcpy(out, pixels, 8);
            out += 8;
          }
        }
      }
    }
  }

  // compress the tile data, keeping it raw if that's smaller
  u32 tileBytes = frameBytes * numFrames;
  u8 *blob;
  u32 blobSize = CompressLZSS(tiles, tileBytes, &blob);
  if (blobSize >= tileBytes + sizeof(u32)) {
    free(blob);
    blobSize = sizeof(u32) + tileBytes;
    blob = malloc(blobSize);
    WriteHeader(blob, ResHeader(tileBytes, Uncompressed, 0));
    memcpy(blob + sizeof(u32), tiles, tileBytes);
  }

  // assemble: resource header, flags, palette, pad, tile data blob
  u32 palBytes = 2*numColors;
  u32 padBytes = Align(palBytes, 4) - palBytes;
  u32 contentSize = sizeof(u32) + palBytes + padBytes + blobSize;

  info->size = sizeof(u32) + contentSize;
  info->data = malloc(info->size);
  u8 *cur = info->data;
  WriteHeader(cur, ResHeader(contentSize, Uncompressed, 0));
  cur += sizeof(u32);
  *((u32*)cur) = obj->shapeSize | ((bpp == 8) << 4) | (numColors << 8) | (numFrames << 16);
  cur += sizeof(u32);
  memcpy(cur, palette, palBytes);
  cur += palBytes;
  memset(cur, 0, padBytes);
  cur += padBytes;
  memcpy(cur, blob, blobSize);

  free(blob);
  free(tiles);
  free(canvas);
  FreeGIF(gif);
}
