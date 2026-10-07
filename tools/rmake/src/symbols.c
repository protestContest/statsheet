#include "symbols.h"
#include "../../../inc/kit.h"
#include "../../../inc/cardkeys.h"
#include "strings.h"
#include "util.h"
#include "vec.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  u8 kind;
  char *text;  // MacRoman, NUL-terminated
  u32 len;
} Symbol;

static Symbol *symbols = 0;     // vec, in number order
static HashMap symbolIndex = EmptyHashMap;  // (kind, text) hash -> number

static u32 Key(u8 kind, char *text, u32 len)
{
  return Hash(text, len) * 31 + kind;
}

static void Add(u8 kind, char *text, u32 len)
{
  u32 key = Key(kind, text, len);
  u32 existing;
  if (HashMapFetch(&symbolIndex, key, &existing)) {
    Symbol *s = &symbols[existing];
    if (s->len == len && memcmp(s->text, text, len) == 0) return;
    fprintf(stderr, "symbols: hash collision between \"%s\" and \"%.*s\"\n",
            s->text, (int)len, text);
    exit(99);
  }
  if (VecCount(symbols) >= REF_MAX) {
    fprintf(stderr, "symbols: the table is full (%u entries)\n", REF_MAX);
    exit(99);
  }
  Symbol s = {kind, malloc(len + 1), len};
  memcpy(s.text, text, len);
  s.text[len] = 0;
  HashMapSet(&symbolIndex, key, VecCount(symbols));
  VecPush(symbols, s);
}

void LoadSymbols(char *path)
{
  FILE *f = fopen(path, "rb");
  if (!f) {
    fprintf(stderr, "symbols: can't read %s\n", path);
    exit(99);
  }
  char line[1024];
  u32 lineNum = 0;
  while (fgets(line, sizeof line, f)) {
    lineNum++;
    u32 len = strlen(line);
    while (len && (line[len-1] == '\n' || line[len-1] == '\r')) line[--len] = 0;
    if (len == 0 || line[0] == '#') continue;
    char *space = strchr(line, ' ');
    if (!space) {
      fprintf(stderr, "%s:%u: expected \"kind text\"\n", path, lineNum);
      exit(99);
    }
    *space = 0;
    char *text = space + 1;
    u8 kind = strcmp(line, "trap") == 0 ? SYMBOL_TRAP
            : strcmp(line, "stat") == 0 ? SYMBOL_STAT
            : strcmp(line, "string") == 0 ? SYMBOL_STRING : 0;
    if (!kind) {
      fprintf(stderr, "%s:%u: unknown kind \"%s\"\n", path, lineNum, line);
      exit(99);
    }
    u32 tlen = MacRomanize(text, text, strlen(text));
    Add(kind, text, tlen);
  }
  fclose(f);
}

i32 SymbolIndex(u8 kind, char *text, u32 len)
{
  u32 n;
  return HashMapFetch(&symbolIndex, Key(kind, text, len), &n) ? (i32)n : -1;
}

/*
The ROM resource: u32 count, then 8 bytes per entry (u8 kind, u8 pad, u16
text offset, u32 hash), then the NUL-terminated texts of the strings and
stats (offsets from the start of the texts; a stat's name reads by name).
*/
ResInfo SymbolsResource(void)
{
  u32 n = VecCount(symbols);
  u8 *texts = 0;
  u32 *offsets = malloc(n * sizeof(u32) + 1);
  for (u32 i = 0; i < n; i++) {
    offsets[i] = 0;
    if (symbols[i].kind == SYMBOL_TRAP) continue;
    offsets[i] = VecCount(texts);
    for (u32 c = 0; c <= symbols[i].len; c++) VecPush(texts, (u8)symbols[i].text[c]);
  }
  if (VecCount(texts) > 0xFFFF) {
    fprintf(stderr, "symbols: string texts exceed 64KB\n");
    exit(99);
  }
  u32 size = 4 + n * 8 + VecCount(texts);
  ResInfo info = {0};
  info.name = "Symbols";
  info.id = Hash(info.name, strlen(info.name));
  info.size = 4 + size;
  info.data = calloc(1, info.size);
  WriteHeader(info.data, ResHeader(size, Uncompressed, 0));
  u8 *out = info.data + 4;
  memcpy(out, &n, 4);
  for (u32 i = 0; i < n; i++) {
    u8 *e = out + 4 + i * 8;
    e[0] = symbols[i].kind;
    e[1] = 0;
    e[2] = offsets[i] & 0xFF;
    e[3] = (offsets[i] >> 8) & 0xFF;
    u32 h = Hash(symbols[i].text, symbols[i].len);
    memcpy(e + 4, &h, 4);
  }
  if (VecCount(texts)) memcpy(out + 4 + n * 8, texts, VecCount(texts));
  free(offsets);
  FreeVec(texts);
  return info;
}
