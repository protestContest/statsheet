#include "pack_image.h"
#include "gif.h"
#include "lzss.h"
#include "../../../inc/kit.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
PackImage: a direct-color image for the Mode 3 screen. The GIF's first
frame is composited over the background color onto the GIF's logical
canvas and emitted as:

  u16 width
  u16 height
  u16 pixels[width*height]   BGR555, row-major from the top-left

— exactly VRAM's layout, so drawing is a row copy (see DrawSplash in
main.c). Direct color rather than indexed because Mode 3 has no palette:
the GIF's table is resolved per pixel here, once, at pack time. Bit 15 —
ignored by the display and never produced by ToRGB15 — marks a
**transparent** pixel (0x8000): the drawer skips it, letting whatever is
already on screen show through. Uncovered canvas outside the frame rect
is transparent too. The whole payload is LZSS-compressed when that's
smaller; the loader's standard Uncompress serves either form.
*/

#define TRANSPARENT 0x8000

#define ToRGB15(c)  (((c).r >> 3) | (((c).g >> 3) << 5) | (((c).b >> 3) << 10))

static void PackImageError(ResInfo *info, char *msg)
{
  fprintf(stderr, "%s: %s\n", info->path, msg);
  exit(1);
}

void PackImage(ResInfo *info)
{
  GIF *gif = ReadGIF(info->path);
  if (VecCount(gif->images) == 0) PackImageError(info, "GIF has no images");
  if (!gif->hasColorTable) PackImageError(info, "GIF has no global color table");

  GIFImage *image = &gif->images[0];  // a splash is single-frame; extras ignored
  if (image->interlaced) PackImageError(info, "interlaced GIFs are unsupported");
  if (image->hasColorTable) PackImageError(info, "local color tables are unsupported");
  if (image->x + image->width > gif->width || image->y + image->height > gif->height) {
    PackImageError(info, "frame extends outside the canvas");
  }
  if (VecCount(image->pixels) != image->width * image->height) {
    PackImageError(info, "frame pixel data is incomplete");
  }
  for (u32 p = 0; p < VecCount(image->pixels); p++) {
    if (image->pixels[p] >= gif->numColors) PackImageError(info, "pixel outside color table");
  }

  u32 w = gif->width, h = gif->height;
  u32 payloadSize = 2*sizeof(u16) + w*h*sizeof(u16);
  u8 *payload = malloc(payloadSize);
  u16 *out = (u16*)payload;
  *out++ = (u16)w;
  *out++ = (u16)h;

  for (u32 y = 0; y < h; y++) {
    for (u32 x = 0; x < w; x++) {
      u16 pixel = TRANSPARENT;
      if (x >= image->x && x < image->x + image->width &&
          y >= image->y && y < image->y + image->height) {
        u8 p = image->pixels[(y - image->y)*image->width + (x - image->x)];
        if (!(image->hasTransparent && p == image->transparentColor)) {
          pixel = ToRGB15(gif->colors[p]);
        }
      }
      *out++ = pixel;
    }
  }

  // compress the payload, keeping it raw if that's smaller (as sprite tiles)
  u8 *blob;
  u32 blobSize = CompressLZSS(payload, payloadSize, &blob);
  if (blobSize >= payloadSize + sizeof(u32)) {
    free(blob);
    blobSize = sizeof(u32) + payloadSize;
    blob = malloc(blobSize);
    WriteHeader(blob, ResHeader(payloadSize, Uncompressed, 0));
    memcpy(blob + sizeof(u32), payload, payloadSize);
  }
  info->data = blob;
  info->size = blobSize;

  free(payload);
  FreeGIF(gif);
}
