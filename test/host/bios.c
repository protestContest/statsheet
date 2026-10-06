#include "kit.h"
#include <math.h>

/*
C versions of the BIOS calls the kit reaches through crt0's SWI wrappers
(src/sys/gba_crt0.s), per GBATEK. The VRAM variants differ on hardware only
in their write width, which plain memory doesn't care about.
*/

void Reset(void) {}
void Halt(void) {}
void Stop(void) {}
void IntrWait(bool clearIF, u32 interrupts) {}
void VBlankIntrWait(void) {}

void BlockFill(void *src, void *dst, u32 numWords)
{
  u32 v = *(u32*)src;
  numWords = (numWords + 7) & ~7u;
  for (u32 i = 0; i < numWords; i++) ((u32*)dst)[i] = v;
}

void BlockCopy(void *src, void *dst, u32 numWords)
{
  numWords = (numWords + 7) & ~7u;
  for (u32 i = 0; i < numWords; i++) ((u32*)dst)[i] = ((u32*)src)[i];
}

u16 Sqrt(u32 n) { return (u16)sqrt((double)n); }

// tan in 1.1.14 fixed point -> angle, -pi/2..pi/2 as 0xC000..0x4000
u16 Atan(u16 tan)
{
  double t = (i16)tan / 16384.0;
  return (u16)(i32)(atan(t) / M_PI * 0x8000);
}

// 0..2pi as 0..0xFFFF
u16 Atan2(u16 x, u16 y)
{
  double a = atan2((i16)y, (i16)x);
  if (a < 0) a += 2 * M_PI;
  return (u16)(u32)(a / (2 * M_PI) * 0x10000);
}

void LZSSUnComp(LZSSData *src, void *dst)
{
  u8 *in = (u8*)src + 4;
  u8 *out = dst;
  u32 size = src->header >> 8;
  u8 *end = out + size;
  while (out < end) {
    u8 flags = *in++;
    for (i32 b = 7; b >= 0 && out < end; b--) {
      if (flags & (1 << b)) {
        u32 len = (in[0] >> 4) + 3;
        u32 disp = (((in[0] & 0xF) << 8) | in[1]) + 1;
        in += 2;
        for (u32 i = 0; i < len && out < end; i++, out++) *out = *(out - disp);
      } else {
        *out++ = *in++;
      }
    }
  }
}

void LZSSUnCompVRAM(LZSSData *src, void *dst) { LZSSUnComp(src, dst); }

void RLUnComp(RLData *src, void *dst)
{
  u8 *in = (u8*)src + 4;
  u8 *out = dst;
  u8 *end = out + (src->header >> 8);
  while (out < end) {
    u8 flag = *in++;
    if (flag & 0x80) {
      u32 len = (flag & 0x7F) + 3;
      u8 v = *in++;
      for (u32 i = 0; i < len && out < end; i++) *out++ = v;
    } else {
      u32 len = (flag & 0x7F) + 1;
      for (u32 i = 0; i < len && out < end; i++) *out++ = *in++;
    }
  }
}

void RLUnCompVRAM(RLData *src, void *dst) { RLUnComp(src, dst); }

void HuffUnComp(HuffData *src, void *dst)
{
  u32 header = src->header;
  u32 dataBits = header & 0xF;
  u32 size = header >> 8;
  u8 *tree = (u8*)src + 4;
  u8 *root = tree + 1;
  u32 *stream = (u32*)(tree + (tree[0] + 1) * 2);
  u32 *out = dst;
  u32 written = 0, acc = 0, accBits = 0;
  u8 *node = root;
  while (written < size) {
    u32 word = *stream++;
    for (i32 b = 31; b >= 0 && written < size; b--) {
      u32 bit = (word >> b) & 1;
      u8 val = *node;
      u8 *next = (u8*)(((uintptr_t)node & ~(uintptr_t)1) + (val & 0x3F) * 2 + 2) + bit;
      bool isData = bit ? (val & 0x40) : (val & 0x80);
      if (isData) {
        acc |= (u32)*next << accBits;
        accBits += dataBits;
        if (accBits == 32) {
          *out++ = acc;
          written += 4;
          acc = 0;
          accBits = 0;
        }
        node = root;
      } else {
        node = next;
      }
    }
  }
}

void Diff8bitUnFilter(void *src, void *dst)
{
  u32 size = *(u32*)src >> 8;
  u8 *in = (u8*)src + 4, *out = dst;
  u8 v = 0;
  for (u32 i = 0; i < size; i++) out[i] = v = (u8)(v + in[i]);
}

void Diff8bitUnFilterVRAM(void *src, void *dst) { Diff8bitUnFilter(src, dst); }

void Diff16bitUnFilter(void *src, void *dst)
{
  u32 size = *(u32*)src >> 8;
  u16 *in = (u16*)((u8*)src + 4), *out = dst;
  u16 v = 0;
  for (u32 i = 0; i < size / 2; i++) out[i] = v = (u16)(v + in[i]);
}

void BitUnPack(void *src, void *dst, UnpackInfo *info)
{
  u8 *in = src;
  u32 *out = dst;
  u32 mask = (1u << info->srcBits) - 1;
  u32 offset = info->dataOffset & 0x7FFFFFFF;
  bool zeroToo = (info->dataOffset >> 31) != 0;
  u32 acc = 0, accBits = 0;
  for (u32 i = 0; i < info->srcLength; i++) {
    for (u32 s = 0; s < 8; s += info->srcBits) {
      u32 v = (in[i] >> s) & mask;
      if (v || zeroToo) v += offset;
      acc |= v << accBits;
      accBits += info->dstBits;
      if (accBits >= 32) {
        *out++ = acc;
        acc = 0;
        accBits = 0;
      }
    }
  }
}
