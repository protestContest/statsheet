#pragma once
#include "manifest.h"

/*
Takes a GIF file and transforms it into a custom sprite format for the GBA.

The sprite file format:

- u32 flags:
  - bits 0-3: shape/size:
    0: 8x8
    1: 16x8
    2: 8x16
    4: 16x16
    5: 32x8
    6: 8x32
    8: 32x32
    9: 32x16
    10: 16x32
    12: 64x64
    13: 64x32
    14: 32x64
  - bit 4: bits per pixel:
    0: 4bpp
    1: 8bpp
  - bits 5-7: reserved
  - bits 8-15: num colors (excluding transparent color)
  - bits 16-31: num frames
- for each color (excluding transparent color):
  - u16 color (15-bit BGR)
- padding to align to 4 bytes
- u32 compression header (see res.h)
- compressed image data

The uncompressed image data format is the GBA's VRAM tile format, in 1D mode. That is, each tile is
laid out one after another. Within a tile, each row of pixels from top to bottom. Within a row, it
depends on the bit depth: at 8bpp, each pixel is left-to-right. At 4bpp, each byte is 2 pixels,
left-to-right: within those bytes, the low 4 bits are the left pixel, high 4 bits the right.
*/

void PackSprite(ResInfo *info);
