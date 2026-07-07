#pragma once

/*
GIF reader, ported from Moon3D. Reads the whole file into memory and parses it in one pass,
decompressing each image's LZW data as it goes (see lzw.h). Only reading is supported.

Each image (animation frame) may cover only a sub-rect of the canvas and may carry its own color
table; consumers are expected to check for and reject what they can't handle.
*/

typedef enum {
  GIF_AnyDisposal        = 0,
  GIF_NoDisposal         = 1,
  GIF_BackgroundDisposal = 2,
  GIF_PreviousDisposal   = 3,
} GIFDisposalMethod;

typedef struct {
  u8 r;
  u8 g;
  u8 b;
} GIFColor;

typedef struct {
  GIFDisposalMethod disposal;
  bool hasTransparent;
  u32 delay; // ms
  u8 transparentColor;
  u32 x;
  u32 y;
  u32 width;
  u32 height;
  bool hasColorTable;
  bool interlaced;
  u32 numColors;
  GIFColor *colors; // vec; empty unless the image has a local color table
  u8 *pixels;       // vec of width*height palette indices, row-major from the top-left
} GIFImage;

typedef struct {
  u32 width;
  u32 height;
  bool hasColorTable;
  bool loop;
  u32 numIterations;
  u32 numColors;
  u8 background;
  GIFColor *colors; // vec
  GIFImage *images; // vec
} GIF;

GIF *ReadGIF(char *path);
void FreeGIF(GIF *gif);
void PrintGIF(GIF *gif);
