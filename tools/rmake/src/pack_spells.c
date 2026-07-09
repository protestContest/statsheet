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

u32 numSpells;
For each spell (28 bytes):
  u32 id;        // hash of the name (also the interned name string)
  u32 school;    // string hashes
  u32 time;
  u32 range;
  u32 duration;
  u32 descId;    // description resource id
  u16 level;
  u16 attrs;     // 1=V 2=S 4=Concentration 8=Ritual
*/

typedef struct {
  char *name;
  char *school, *time, *range, *duration;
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

  char *line = data;
  while (line && *line) {
    char *nl = strchr(line, '\n');
    char *end = nl ? nl : line + strlen(line);

    if (line[0] == '=' && line[1] == ' ') {
      if (inSpell) VecPush(spells, cur);
      memset(&cur, 0, sizeof(cur));
      cur.name = TrimDup(line + 2, end);
      inSpell = true;
      inDesc = false;
    } else if (inSpell && !inDesc && line[0] == '#') {
      // comment
    } else if (inSpell && !inDesc && line == end) {
      inDesc = true;  // blank line ends the fields
    } else if (inSpell && !inDesc) {
      char *colon = memchr(line, ':', end - line);
      if (!colon) {
        fprintf(stderr, "%s: bad field line in \"%s\"\n", path, cur.name);
        exit(99);
      }
      char *key = TrimDup(line, colon);
      char *value = TrimDup(colon + 1, end);
      if (strcmp(key, "level") == 0) cur.level = atoi(value);
      else if (strcmp(key, "school") == 0) cur.school = value;
      else if (strcmp(key, "time") == 0) cur.time = value;
      else if (strcmp(key, "range") == 0) cur.range = value;
      else if (strcmp(key, "duration") == 0) cur.duration = value;
      else if (strcmp(key, "attrs") == 0) cur.attrs = ParseAttrs(value, path);
      else {
        fprintf(stderr, "%s: unknown field \"%s\" in \"%s\"\n", path, key, cur.name);
        exit(99);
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
  info->size = sizeof(u32) * 2 + count * 28;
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

    // trim trailing blank lines, terminate, and emit the description
    while (VecCount(sp->desc) > 0 && sp->desc[VecCount(sp->desc)-1] == '\n') {
      RawVecCount(sp->desc)--;
    }
    VecPush(sp->desc, 0);
    char descName[128];
    snprintf(descName, sizeof(descName), "%s.desc", sp->name);
    AddDescription(descName, sp->desc, VecCount(sp->desc));
    u32 descId = Hash(descName, strlen(descName));

    u32 fields[6];
    fields[0] = id;
    fields[1] = InternField(sp->school, "school", sp->name, info->path);
    fields[2] = InternField(sp->time, "time", sp->name, info->path);
    fields[3] = InternField(sp->range, "range", sp->name, info->path);
    fields[4] = InternField(sp->duration, "duration", sp->name, info->path);
    fields[5] = descId;
    memcpy(out, fields, sizeof(fields));
    out += sizeof(fields);
    memcpy(out, &sp->level, sizeof(u16));
    out += sizeof(u16);
    memcpy(out, &sp->attrs, sizeof(u16));
    out += sizeof(u16);
  }
  DestroyHashMap(&seen);
}
