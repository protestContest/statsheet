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
static char *symbolPath = 0;
static u32 loaded = 0;          // entries the file held
static bool frozen = false;

static char *KindWord(u8 kind)
{
  return kind == SYMBOL_TRAP ? "trap" : kind == SYMBOL_STAT ? "stat" : "string";
}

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
  symbolPath = strdup(path);
  FILE *f = fopen(path, "rb");
  if (!f) return;  // a first build starts the table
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
  loaded = VecCount(symbols);
}

void FreezeSymbols(bool on) { frozen = on; }

i32 SymbolIndex(u8 kind, char *text, u32 len, bool add)
{
  u32 n;
  if (HashMapFetch(&symbolIndex, Key(kind, text, len), &n)) return (i32)n;
  if (!add || frozen || memchr(text, '\n', len)) return -1;
  Add(kind, text, len);
  return (i32)VecCount(symbols) - 1;
}

// MacRoman back to UTF-8 for the file (the table in strings.c, inverted)
extern const u16 macHigh[128];

static void WriteUTF8(FILE *f, char *text)
{
  for (u8 *c = (u8*)text; *c; c++) {
    if (*c < 0x80) {
      fputc(*c, f);
      continue;
    }
    u32 cp = macHigh[*c - 0x80];
    if (cp < 0x800) {
      fputc(0xC0 | (cp >> 6), f);
      fputc(0x80 | (cp & 0x3F), f);
    } else {
      fputc(0xE0 | (cp >> 12), f);
      fputc(0x80 | ((cp >> 6) & 0x3F), f);
      fputc(0x80 | (cp & 0x3F), f);
    }
  }
}

void SaveSymbols(void)
{
  if (!symbolPath || VecCount(symbols) == loaded) return;
  FILE *f = fopen(symbolPath, "wb");
  if (!f) {
    fprintf(stderr, "symbols: can't write %s\n", symbolPath);
    exit(99);
  }
  fprintf(f, "# The symbol table (support/card format.md, \"The symbol table\"): every\n"
             "# trap, stat and string known at build time. An entry's number is its\n"
             "# position among the entries, from 0. The packer appends new entries;\n"
             "# entries are never reordered or removed.\n");
  for (u32 i = 0; i < VecCount(symbols); i++) {
    fprintf(f, "%s ", KindWord(symbols[i].kind));
    WriteUTF8(f, symbols[i].text);
    fputc('\n', f);
  }
  fclose(f);
  loaded = VecCount(symbols);
}

/*
The ROM resource: u32 count, then 8 bytes per entry (u8 kind, u8 pad, u16
text offset, u32 hash), then the NUL-terminated texts (strings only; offsets
from the start of the texts).
*/
ResInfo SymbolsResource(void)
{
  u32 n = VecCount(symbols);
  u8 *texts = 0;
  u32 *offsets = malloc(n * sizeof(u32) + 1);
  for (u32 i = 0; i < n; i++) {
    offsets[i] = 0;
    if (symbols[i].kind != SYMBOL_STRING) continue;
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
