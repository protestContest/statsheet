#include "util.h"
#include <stdio.h>
#include <stdlib.h>

u32 FileSize(char *path)
{
  FILE *file = fopen(path, "r+b");
  if (!file) {
    fprintf(stderr, "Could not open resource \"%s\"\n", path);
    exit(2);
  }

  fseek(file, 0, SEEK_END);
  u32 size = ftell(file);
  fclose(file);
  return size;
}

/* standard CRC32 (poly 0xEDB88320 reflected, init/xorout 0xFFFFFFFF) */
u32 CRC32(u8 *data, u32 size)
{
  static u32 table[256];
  static bool tableReady = false;

  if (!tableReady) {
    for (u32 n = 0; n < 256; n++) {
      u32 c = n;
      for (u32 k = 0; k < 8; k++) {
        c = (c & 1) ? 0xEDB88320 ^ (c >> 1) : c >> 1;
      }
      table[n] = c;
    }
    tableReady = true;
  }

  u32 result = 0xFFFFFFFF;
  for (u32 i = 0; i < size; i++) {
    result = (result >> 8) ^ table[(result ^ data[i]) & 0xFF];
  }
  return result ^ 0xFFFFFFFF;
}


