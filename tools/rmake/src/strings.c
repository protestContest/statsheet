#include "strings.h"
#include "hashmap.h"
#include "util.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *strs = 0;
static u32 strLen = 0;
static HashMap strMap = EmptyHashMap;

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
