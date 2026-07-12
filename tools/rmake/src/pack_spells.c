#include "pack_spells.h"
#include "descriptions.h"
#include "strings.h"
#include "hashmap.h"
#include "util.h"
#include "vec.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
Parses the spell database — one file per spell in the res/Spells folder (see
any of them for the format) — into a packed resource of fixed records,
sorted by level then name. Display strings are interned into the Strings
resource; each description becomes its own compressed resource named
"<Name>.desc", referenced by hash.

Spells are cards: a record may carry lifecycle expressions (onadd,
onremove, onprepare, onunprepare, onunconcentrate, onuse), authored as
single-line statlang field values. Expressions are stored as raw source in
a blob after the records — the interpreter executes source directly and
interns inline strings as it goes — deduplicated exactly (every attack
spell's onunprepare is the same unhook), and referenced by offset from the
resource data start (0 = none).

u32 numSpells;
For each spell (52 bytes):
  u32 id;        // hash of the name (also the interned name string)
  u32 school;    // string hashes
  u32 time;
  u32 range;
  u32 duration;
  u32 descId;    // description resource id
  u32 onAdd, onRemove, onPrepare, onUnprepare, onUnconcentrate, onUse;
  u16 level;
  u16 attrs;     // 1=V 2=S 4=Concentration 8=Ritual
Then the expression blob: NUL-terminated statlang source.
*/

typedef struct {
  char *name;
  char *school, *time, *range, *duration;
  char *onAdd, *onRemove, *onPrepare, *onUnprepare, *onUnconcentrate, *onUse;
  u16 level;
  u16 attrs;
  char *desc;  // vec of chars
} SpellInfo;

static char *DupRange(char *start, char *end)
{
  char *s = malloc(end - start + 1);
  memcpy(s, start, end - start);
  s[end - start] = 0;
  return s;
}

static char *TrimDup(char *start, char *end)
{
  while (start < end && (*start == ' ' || *start == '\t')) start++;
  while (end > start && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r')) end--;
  return DupRange(start, end);
}

static u16 ParseAttrs(char *s, char *file)
{
  u16 attrs = 0;
  for (; *s; s++) {
    switch (*s) {
    case 'V': attrs |= 1; break;
    case 'S': attrs |= 2; break;
    case 'C': attrs |= 4; break;
    case 'R': attrs |= 8; break;
    default:
      fprintf(stderr, "%s: unknown spell attr '%c'\n", file, *s);
      exit(99);
    }
  }
  return attrs;
}

static int CompareSpells(const void *a, const void *b)
{
  const SpellInfo *sa = a, *sb = b;
  if (sa->level != sb->level) return sa->level - sb->level;
  return strcmp(sa->name, sb->name);
}

static u32 InternField(char *value, char *field, char *spell, char *file)
{
  if (!value) {
    fprintf(stderr, "%s: spell \"%s\" is missing \"%s\"\n", file, spell, field);
    exit(99);
  }
  u32 len = strlen(value);
  AddString(value, len);
  return Hash(value, len);
}

static SpellInfo *ParseSpellFile(char *path, SpellInfo *spells)
{
  u32 size = FileSize(path);
  FILE *f = fopen(path, "rb");
  char *data = malloc(size + 1);
  fread(data, size, 1, f);
  fclose(f);
  data[size] = 0;

  SpellInfo cur = {0};
  bool inSpell = false, inDesc = false;
  char **lastSlot = 0;  // continuation target: the previous field's value

  char *line = data;
  while (line && *line) {
    char *nl = strchr(line, '\n');
    char *end = nl ? nl : line + strlen(line);

    if (line[0] == '=') {
      // "=<kind> <name>": kind letter in column two (card authoring.md)
      if (line[1] != 'S') {
        fprintf(stderr, "%s: res/Spells defines spells only (=S), got \"=%c\"\n",
                path, line[1]);
        exit(99);
      }
      if (inSpell) VecPush(spells, cur);
      memset(&cur, 0, sizeof(cur));
      cur.name = TrimDup(line + 2, end);
      inSpell = true;
      inDesc = false;
      lastSlot = 0;
    } else if (inSpell && !inDesc && line[0] == '#') {
      // comment
    } else if (inSpell && !inDesc && line == end) {
      inDesc = true;  // blank line ends the fields
      lastSlot = 0;
    } else if (inSpell && !inDesc && (line[0] == ' ' || line[0] == '\t')) {
      // indented continuation of the previous field's value
      if (!lastSlot || !*lastSlot) {
        fprintf(stderr, "%s: continuation line with no field in \"%s\"\n",
                path, cur.name);
        exit(99);
      }
      char *add = TrimDup(line, end);
      char *joined = malloc(strlen(*lastSlot) + 1 + strlen(add) + 1);
      sprintf(joined, "%s\n%s", *lastSlot, add);
      free(*lastSlot);
      free(add);
      *lastSlot = joined;
    } else if (inSpell && !inDesc) {
      char *colon = memchr(line, ':', end - line);
      if (!colon) {
        fprintf(stderr, "%s: bad field line in \"%s\"\n", path, cur.name);
        exit(99);
      }
      char *key = TrimDup(line, colon);
      char *value = TrimDup(colon + 1, end);
      lastSlot = 0;
      if (strcmp(key, "level") == 0) { cur.level = atoi(value); free(value); }
      else if (strcmp(key, "attrs") == 0) { cur.attrs = ParseAttrs(value, path); free(value); }
      else if (strcmp(key, "school") == 0) lastSlot = &cur.school;
      else if (strcmp(key, "time") == 0) lastSlot = &cur.time;
      else if (strcmp(key, "range") == 0) lastSlot = &cur.range;
      else if (strcmp(key, "duration") == 0) lastSlot = &cur.duration;
      else if (strcmp(key, "onadd") == 0) lastSlot = &cur.onAdd;
      else if (strcmp(key, "onremove") == 0) lastSlot = &cur.onRemove;
      else if (strcmp(key, "onprepare") == 0) lastSlot = &cur.onPrepare;
      else if (strcmp(key, "onunprepare") == 0) lastSlot = &cur.onUnprepare;
      else if (strcmp(key, "onunconcentrate") == 0) lastSlot = &cur.onUnconcentrate;
      else if (strcmp(key, "onuse") == 0) lastSlot = &cur.onUse;
      else {
        fprintf(stderr, "%s: unknown field \"%s\" in \"%s\"\n", path, key, cur.name);
        exit(99);
      }
      if (lastSlot) {
        if (*lastSlot) {
          fprintf(stderr, "%s: duplicate field \"%s\" in \"%s\"\n", path, key, cur.name);
          exit(99);
        }
        *lastSlot = value;
      }
      free(key);
    } else if (inDesc) {
      for (char *c = line; c < end; c++) {
        if (*c != '\r') VecPush(cur.desc, *c);
      }
      VecPush(cur.desc, '\n');
    }

    line = nl ? nl + 1 : 0;
  }
  if (inSpell) VecPush(spells, cur);
  free(data);
  return spells;
}

void PackSpells(ResInfo *info)
{
  DIR *dir = opendir(info->path);
  if (!dir) {
    fprintf(stderr, "PackSpells: can't open folder %s\n", info->path);
    exit(99);
  }

  SpellInfo *spells = 0;
  struct dirent *ent;
  while ((ent = readdir(dir))) {
    if (ent->d_name[0] == '.') continue;
    char path[512];
    snprintf(path, sizeof(path), "%s/%s", info->path, ent->d_name);
    spells = ParseSpellFile(path, spells);
  }
  closedir(dir);

  qsort(spells, VecCount(spells), sizeof(SpellInfo), CompareSpells);

  u32 count = VecCount(spells);
  u32 recordSize = 12 * sizeof(u32) + 2 * sizeof(u16);
  u32 recordsEnd = sizeof(u32) + count * recordSize;  // offsets from data start

  /*
  Assign expression blob offsets first (the total sizes the allocation).
  Identical expressions share one copy — every attack spell's onunprepare
  is the same unhook. Offset 0 means "no expression"; the blob starts past
  the records, so no real offset is 0.
  */
  char **exprs = 0;    // vec, in blob order
  u32 *exprOffs = 0;   // vec, parallel
  u32 blobSize = 0;
  u32 (*offs)[6] = malloc(count * sizeof(*offs));
  for (u32 i = 0; i < count; i++) {
    SpellInfo *sp = &spells[i];
    char *codes[6] = {sp->onAdd, sp->onRemove, sp->onPrepare,
                      sp->onUnprepare, sp->onUnconcentrate, sp->onUse};
    for (u32 f = 0; f < 6; f++) {
      offs[i][f] = 0;
      if (!codes[f] || !codes[f][0]) continue;
      u32 found = 0;
      for (u32 e = 0; e < VecCount(exprs) && !found; e++) {
        if (strcmp(exprs[e], codes[f]) == 0) found = exprOffs[e];
      }
      if (!found) {
        found = recordsEnd + blobSize;
        blobSize += strlen(codes[f]) + 1;
        VecPush(exprs, codes[f]);
        VecPush(exprOffs, found);
      }
      offs[i][f] = found;
    }
  }

  info->size = sizeof(u32) + recordsEnd + blobSize;
  info->data = malloc(info->size);
  *((u32*)info->data) = (info->size - sizeof(u32)) << 8;

  u8 *out = info->data + sizeof(u32);
  memcpy(out, &count, sizeof(u32));
  out += sizeof(u32);

  HashMap seen = EmptyHashMap;
  for (u32 i = 0; i < count; i++) {
    SpellInfo *sp = &spells[i];
    u32 id = InternField(sp->name, "name", sp->name, info->path);
    if (HashMapContains(&seen, id)) {
      fprintf(stderr, "%s: duplicate spell \"%s\"\n", info->path, sp->name);
      exit(99);
    }
    HashMapSet(&seen, id, 1);

    // trim surrounding blank lines, terminate, and emit the description
    u32 lead = 0;
    while (lead < VecCount(sp->desc) && sp->desc[lead] == '\n') lead++;
    if (lead) {
      memmove(sp->desc, sp->desc + lead, VecCount(sp->desc) - lead);
      RawVecCount(sp->desc) -= lead;
    }
    while (VecCount(sp->desc) > 0 && sp->desc[VecCount(sp->desc)-1] == '\n') {
      RawVecCount(sp->desc)--;
    }
    VecPush(sp->desc, 0);
    char descName[128];
    snprintf(descName, sizeof(descName), "%s.desc", sp->name);
    AddDescription(descName, sp->desc, VecCount(sp->desc));
    u32 descId = Hash(descName, strlen(descName));

    u32 fields[12];
    fields[0] = id;
    fields[1] = InternField(sp->school, "school", sp->name, info->path);
    fields[2] = InternField(sp->time, "time", sp->name, info->path);
    fields[3] = InternField(sp->range, "range", sp->name, info->path);
    fields[4] = InternField(sp->duration, "duration", sp->name, info->path);
    fields[5] = descId;
    for (u32 f = 0; f < 6; f++) fields[6 + f] = offs[i][f];
    memcpy(out, fields, sizeof(fields));
    out += sizeof(fields);
    memcpy(out, &sp->level, sizeof(u16));
    out += sizeof(u16);
    memcpy(out, &sp->attrs, sizeof(u16));
    out += sizeof(u16);
  }
  DestroyHashMap(&seen);

  // the expression blob, in assignment order
  for (u32 e = 0; e < VecCount(exprs); e++) {
    u32 len = strlen(exprs[e]) + 1;
    memcpy(out, exprs[e], len);
    out += len;
  }
  free(offs);
}
