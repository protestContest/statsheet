#include "kit.h"

extern const ResFile __Resources__;
#define resFile (&__Resources__)

static void *FindResource(char *name)
{
  Assert(resFile->magic[0] == 'R' && resFile->magic[1] == 'E' &&
         resFile->magic[2] == 'S' && resFile->magic[3] == 0);
  Assert(resFile->flags == 0);  // version 0, no encryption

  u32 id = Hash(name, StrLen(name));
  for (u32 i = 0; i < resFile->count; i++) {
    if (resFile->resMap[i].id == id) {
      return ((u8*)resFile) + resFile->resMap[i].offset;
    }
  }
  AssertMsg(false, name);
  return 0;
}

bool HasResource(char *name)
{
  u32 id = Hash(name, StrLen(name));
  for (u32 i = 0; i < resFile->count; i++) {
    if (resFile->resMap[i].id == id) return true;
  }
  return false;
}

void *GetResource(char *name)
{
  return Uncompress(FindResource(name), 0);
}

void *LoadResource(char *name, void *dst)
{
  return Uncompress(FindResource(name), dst);
}

u32 ResourceSize(char *name)
{
  u32 header = *((u32*)FindResource(name));
  return header >> 8;
}

void *Uncompress(void *src, void *dst)
{
  if (!src) return 0;

  u32 header = *((u32*)src);
  u8 type = (header & 0xFF) >> 4;
  u32 size = header >> 8;
  u8 *data = ((u8*)src) + sizeof(u32);

  if (type == Uncompressed && !dst) return data;

  if (!dst) dst = Alloc(size);

  switch (type) {
  case Uncompressed:
    Copy(data, dst, size);
    break;
  case Huffman:
    HuffUnComp((HuffData*)src, dst);
    break;
  case LZSS:
    LZSSUnComp((LZSSData*)src, dst);
    break;
  case RunLength:
    RLUnComp((RLData*)src, dst);
    break;
  case SubFilter:
    if ((header & 0x0F) == 1) {
      Diff8bitUnFilter(src, dst);
    } else if ((header & 0x0F) == 2) {
      Diff16bitUnFilter(src, dst);
    } else {
      Assert(false);
      return 0;
    }
    break;
  default:
    Assert(false);
    return 0;
  }

  return dst;
}
