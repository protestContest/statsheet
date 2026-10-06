#include "strings.h"
#include "hashmap.h"
#include "util.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *strs = 0;
static u32 strLen = 0;
static HashMap strMap = EmptyHashMap;

// the MacRoman high half, indexed by (byte - 0x80) -> Unicode codepoint
// (generated from Python's mac_roman codec)
static const u16 macHigh[128] = {
  0x00C4, 0x00C5, 0x00C7, 0x00C9, 0x00D1, 0x00D6, 0x00DC, 0x00E1,  // 0x80
  0x00E0, 0x00E2, 0x00E4, 0x00E3, 0x00E5, 0x00E7, 0x00E9, 0x00E8,  // 0x88
  0x00EA, 0x00EB, 0x00ED, 0x00EC, 0x00EE, 0x00EF, 0x00F1, 0x00F3,  // 0x90
  0x00F2, 0x00F4, 0x00F6, 0x00F5, 0x00FA, 0x00F9, 0x00FB, 0x00FC,  // 0x98
  0x2020, 0x00B0, 0x00A2, 0x00A3, 0x00A7, 0x2022, 0x00B6, 0x00DF,  // 0xA0
  0x00AE, 0x00A9, 0x2122, 0x00B4, 0x00A8, 0x2260, 0x00C6, 0x00D8,  // 0xA8
  0x221E, 0x00B1, 0x2264, 0x2265, 0x00A5, 0x00B5, 0x2202, 0x2211,  // 0xB0
  0x220F, 0x03C0, 0x222B, 0x00AA, 0x00BA, 0x03A9, 0x00E6, 0x00F8,  // 0xB8
  0x00BF, 0x00A1, 0x00AC, 0x221A, 0x0192, 0x2248, 0x2206, 0x00AB,  // 0xC0
  0x00BB, 0x2026, 0x00A0, 0x00C0, 0x00C3, 0x00D5, 0x0152, 0x0153,  // 0xC8
  0x2013, 0x2014, 0x201C, 0x201D, 0x2018, 0x2019, 0x00F7, 0x25CA,  // 0xD0
  0x00FF, 0x0178, 0x2044, 0x20AC, 0x2039, 0x203A, 0xFB01, 0xFB02,  // 0xD8
  0x2021, 0x00B7, 0x201A, 0x201E, 0x2030, 0x00C2, 0x00CA, 0x00C1,  // 0xE0
  0x00CB, 0x00C8, 0x00CD, 0x00CE, 0x00CF, 0x00CC, 0x00D3, 0x00D4,  // 0xE8
  0xF8FF, 0x00D2, 0x00DA, 0x00DB, 0x00D9, 0x0131, 0x02C6, 0x02DC,  // 0xF0
  0x00AF, 0x02D8, 0x02D9, 0x02DA, 0x00B8, 0x02DD, 0x02DB, 0x02C7,  // 0xF8
};

static u32 MacByte(u32 cp, char *ctx, u32 ctxLen)
{
  for (u32 m = 0; m < 128; m++) {
    if (macHigh[m] == cp) return 0x80 + m;
  }
  fprintf(stderr, "No MacRoman form of U+%04X in \"%.*s\"\n",
          cp, (int)ctxLen, ctx);
  exit(99);
}

u32 MacRomanize(char *dst, char *src, u32 len)
{
  u32 out = 0, i = 0;
  while (i < len) {
    u8 c = (u8)src[i];
    if (c < 0x80) {
      dst[out++] = (char)c;
      i++;
      continue;
    }
    u32 n = (c & 0xE0) == 0xC0 ? 1
          : (c & 0xF0) == 0xE0 ? 2
          : (c & 0xF8) == 0xF0 ? 3 : 0;
    if (n == 0 || i + n >= len) {
      fprintf(stderr, "Invalid UTF-8 in \"%.*s\"\n", (int)len, src);
      exit(99);
    }
    u32 cp = c & (0x3Fu >> n);
    for (u32 k = 1; k <= n; k++) {
      u8 cc = (u8)src[i + k];
      if ((cc & 0xC0) != 0x80) {
        fprintf(stderr, "Invalid UTF-8 in \"%.*s\"\n", (int)len, src);
        exit(99);
      }
      cp = (cp << 6) | (cc & 0x3F);
    }
    i += n + 1;
    dst[out++] = (char)MacByte(cp, src, len);
  }
  return out;
}

u32 AddString(char *str, u32 len)
{
  u32 key = Hash(str, len);
  u32 offset;

  if (HashMapFetch(&strMap, key, &offset)) {
    // dedup hit: make sure it's the same text, not a hash collision
    if (strncmp(strs + offset, str, len) != 0 || strs[offset + len] != 0) {
      fprintf(stderr, "String hash collision: \"%.*s\" vs \"%s\"\n",
              (int)len, str, strs + offset);
      exit(99);
    }
    return offset;
  }
  offset = strLen;
  HashMapSet(&strMap, key, strLen);

  strs = realloc(strs, strLen + len + 1);
  memcpy(strs + strLen, str, len);
  strs[strLen+len] = 0;
  strLen += len + 1;
  return offset;
}

u32 GetStrings(char **strings)
{
  *strings = strs;
  return strLen;
}

u32 NumDigits(i32 num, i32 base)
{
  u32 digits = 0;
  if (num == 0) return 1;
  if (num < 0) {
    digits = 1;
    num = -num;
  }
  while (num > 0) {
    num /= base;
    digits++;
  }
  return digits;
}

char *NumToString(i32 num, char *str)
{
  if (num == 0) {
    *str = '0';
    return str+1;
  }
  if (num < 0) {
    *str = '-';
    str++;
    num = -num;
  }

  u32 numDigits = NumDigits(num, 10);

  for (u32 i = 0; i < numDigits; i++) {
    u32 digit = num % 10;
    str[numDigits-i-1] = digit + '0';
    num /= 10;
  }
  return str+numDigits;
}
