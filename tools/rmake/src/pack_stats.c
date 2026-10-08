#include "pack_stats.h"
#include "parse.h"
#include "vec.h"
#include "hashmap.h"
#include "util.h"
#include "../../../inc/calc.h"
#include <string.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "strings.h"
#include "symbols.h"
#include "../../../inc/cardkeys.h"

/*
A stat file has this format:

u32 numStats;
For each stat:
  u32 id;
  u32 codeLen;
  u8 code[codeLen]; (padded to 4 bytes)
  u32 numDeps;
  u32 depIDs[numDeps];
*/

static bool ValidOp(u8 op)
{
  switch (op) {
  case opAdd:
  case opSub:
  case opMul:
  case opDiv:
  case opRem:
  case opAnd:
  case opOr:
  case opNot:
  case opGuard:
  case opEq:
  case opLt:
  case opGt:
  case opQuote:
  case opReturn:
  case opCall:
  case opDup:
  case opDrop:
  case opSwap:
  case opRot:
  case opStr:
  case opFetch:
  case opStore:
  case opTrap:
  case opLen:
  case opList:
  case opListEnd:
    return true;
  default:
    return false;
  }
};

typedef struct StatDep {
  u32 id;
  char *name;
  struct StatDep *next;
} StatDep;

typedef struct {
  u32 id;
  char *name;
  char *calc;
  StatDep *deps;
  u32 numDeps;
  StatDep *reverseDeps;
} StatInfo;

void FreeStats(StatInfo *stats)
{
  for (u32 i = 0; i < VecCount(stats); i++) {
    free(stats[i].name);
    FreeVec(stats[i].calc);
    StatDep *dep = stats[i].deps;
    while (dep) {
      StatDep *next = dep->next;
      free(dep->name);
      free(dep);
      dep = next;
    }
  }
  FreeVec(stats);
}

static void AddDep(char *name, u32 len, StatDep **deps)
{
  StatDep *dep = *deps;
  u32 id = Hash(name, len);
  while (dep) {
    if (dep->id == id) {
      return;
    }
    dep = dep->next;
  }
  dep = malloc(sizeof(StatDep));
  dep->id = id;
  dep->name = malloc(len+1);
  memcpy(dep->name, name, len);
  dep->name[len] = 0;
  dep->next = *deps;
  *deps = dep;
}

char *ParseCalculation(Parser *p, StatDep **deps)
{
  char *code = 0;

  while (!AtEnd(p) && Peek(p) != '\n') {
    if (IsDigit(Peek(p))) {
      while (!AtEnd(p) && IsDigit(Peek(p))) {
        VecPush(code, Peek(p));
        Adv(p);
      }
      VecPush(code, opNoop);
      SkipExprSpaces(p);
    } else if (IsAlpha(Peek(p))) {
      char *start = p->cur;
      while (!AtEnd(p) && (IsAlpha(Peek(p)) || IsDigit(Peek(p)))) {
        VecPush(code, Peek(p));
        Adv(p);
      }
      AddDep(start, p->cur - start, deps);

      VecPush(code, opNoop);
      SkipExprSpaces(p);
    } else if (Peek(p) == opStr) {
      // a string literal compiles to its hash; the text is collected into the
      // Strings resource so the interned-string map can find it at runtime
      Adv(p);
      char *start = p->cur;
      while (!AtEnd(p) && Peek(p) != opStr) Adv(p);
      AddString(start, p->cur-start);
      char numStr[16] = {0};
      sprintf(numStr, "%u", Hash(start, p->cur-start));
      for (char *c = numStr; *c; c++) {
        VecPush(code, *c);
      }
      VecPush(code, opNoop);
      Expect(p, "\"");
      SkipExprSpaces(p);
    } else if (Peek(p) == opTrap) {
      VecPush(code, Peek(p));
      Adv(p);
      if (AtEnd(p) || !IsAlpha(Peek(p))) {
        fprintf(stderr, "Trap syntax error at %s:%d:%d\n", p->file, p->line+1, p->col+1);
        exit(99);
      }
      char *trap = p->cur;
      while (!AtEnd(p) && IsAlpha(Peek(p))) {
        VecPush(code, Peek(p));
        Adv(p);
      }
      // ^Prof reads the proficiency set: the formula depends on the
      // Proficiencies counter, which the engine bumps on every change
      if (p->cur - trap == 4 && strncmp(trap, "Prof", 4) == 0) {
        AddDep("Proficiencies", 13, deps);
      }
      VecPush(code, opNoop);
      SkipExprSpaces(p);
    } else {
      if (!ValidOp(Peek(p))) {
        fprintf(stderr, "Unknown op \"%c\" at %s:%d:%d\n", Peek(p), p->file, p->line+1, p->col+1);
        exit(99);
      }
      VecPush(code, Peek(p));
      Adv(p);
      SkipExprSpaces(p);
    }
  }
  if (code) VecPush(code, opHalt);

  return code;
}

StatInfo *ParseStatFile(char *path, u32 size)
{
  FILE *f = fopen(path, "rb");
  StatInfo *stats = 0;
  StatInfo stat;

  char *data = malloc(size);
  fread(data, size, 1, f);
  fclose(f);
  // the ROM font is MacRoman — same one-site transcode as ParseCardFile
  size = MacRomanize(data, data, size);

  Parser p = {data, data + size, path, 0, 0};
  SkipWhitespace(&p);

  while (!AtEnd(&p)) {
    if (Peek(&p) == '#') {
      SkipLine(&p);
      SkipWhitespace(&p);
      continue;
    }
    if (Match(&p, "---\n")) {
      while (!AtEnd(&p) && !Match(&p, "---\n")) Adv(&p);
      if (AtEnd(&p)) {
        break;
      }
      SkipWhitespace(&p);
    }

    stat.name = ParseName(&p);
    stat.id = Hash(stat.name, strlen(stat.name));
    SkipSpaces(&p);
    Expect(&p, "=");

    SkipExprSpaces(&p);

    stat.deps = 0;
    stat.reverseDeps = 0;
    stat.calc = ParseCalculation(&p, &stat.deps);
    if (!stat.calc) {
      fprintf(stderr, "Expected expression in stat definition \"%s\"\n", stat.name);
      exit(99);
    }
    for (u32 i = VecCount(stat.calc); i < Align(VecCount(stat.calc), 4); i++) {
      VecPush(stat.calc, opHalt);
    }

    VecPush(stats, stat);

    SkipWhitespace(&p);
  }

  free(data);
  return stats;
}

void ValidateStats(StatInfo *stats, HashMap *map)
{
  for (u32 i = 0; i < VecCount(stats); i++) {
    StatDep *deps = stats[i].deps;
    while (deps) {
      if (!HashMapContains(map, deps->id)) {
        fprintf(stderr, "Missing dependency \"%s\" for \"%s\"\n", deps->name, stats[i].name);
        exit(99);
      }
      deps = deps->next;
    }
  }
}

void CheckDeps(StatInfo *stat, HashMap *map, HashMap *valid, HashMap *pending, StatInfo *stats, StatInfo ***ordered)
{
  if (HashMapContains(valid, stat->id)) return;
  HashMapSet(pending, stat->id, 1);

  StatDep *dep = stat->deps;
  while (dep) {
    StatInfo *subStat = &stats[HashMapGet(map, dep->id)];

    if (HashMapContains(pending, dep->id)) {
      fprintf(stderr, "Circular dependency found between \"%s\" and \"%s\"\n", stat->name, subStat->name);
      exit(99);
    } else if (!HashMapContains(valid, dep->id)) {
      CheckDeps(subStat, map, valid, pending, stats, ordered);
    }
    StatDep *revDep = malloc(sizeof(StatDep));
    revDep->id = stat->id;
    revDep->next = subStat->reverseDeps;
    subStat->reverseDeps = revDep;

    dep = dep->next;
  }

  HashMapDelete(pending, stat->id);
  HashMapSet(valid, stat->id, 1);
  VecPush(*ordered, stat);
}

static HashMap knownStats = EmptyHashMap;

bool KnownStat(char *name, u32 len)
{
  return HashMapContains(&knownStats, Hash(name, len));
}

void PackStats(ResInfo *info)
{
  StatInfo *stats = ParseStatFile(info->path, info->size);
  HashMap map = EmptyHashMap;

  for (u32 i = 0; i < VecCount(stats); i++) {
    HashMapSet(&knownStats, Hash(stats[i].name, strlen(stats[i].name)), 1);
  }

  for (u32 i = 0; i < VecCount(stats); i++) {
    if (HashMapContains(&map, stats[i].id)) {
      fprintf(stderr, "Duplicate stat \"%s\"\n", stats[i].name);
      exit(99);
    }
    HashMapSet(&map, stats[i].id, i);
  }
  ValidateStats(stats, &map);

  HashMap valid = EmptyHashMap;
  HashMap pending = EmptyHashMap;
  StatInfo **ordered = 0;
  for (u32 i = 0; i < VecCount(stats); i++) {
    CheckDeps(&stats[i], &map, &valid, &pending, stats, &ordered);
  }

  info->size = sizeof(u32); // header
  info->size += sizeof(u32); // numStats
  for (u32 i = 0; i < VecCount(stats); i++) {
    StatDep *dep = stats[i].reverseDeps;
    stats[i].numDeps = 0;
    while (dep) {
      stats[i].numDeps++;
      dep = dep->next;
    }

    info->size += sizeof(u32); // id
    info->size += sizeof(u32); // codeLen
    info->size += VecCount(stats[i].calc); // code
    info->size += sizeof(u32); // numDeps
    info->size += sizeof(u32)*stats[i].numDeps; // deps
  }

  info->data = malloc(info->size);
  *((u32*)info->data) = (info->size - sizeof(u32)) << 8;
  u8 *cur = info->data + sizeof(u32);

  u32 numStats = VecCount(stats);
  memcpy(cur, &numStats, sizeof(numStats));
  cur += sizeof(numStats);

  for (u32 i = 0; i < numStats; i++) {
    memcpy(cur, &ordered[i]->id, sizeof(ordered[i]->id));
    cur += sizeof(ordered[i]->id);
    u32 codeLen = VecCount(ordered[i]->calc);
    memcpy(cur, &codeLen, sizeof(codeLen));
    cur += sizeof(codeLen);
    memcpy(cur, ordered[i]->calc, codeLen);
    cur += codeLen;
    memcpy(cur, &ordered[i]->numDeps, sizeof(ordered[i]->numDeps));
    cur += sizeof(ordered[i]->numDeps);
    StatDep *dep = ordered[i]->reverseDeps;
    for (u32 j = 0; j < ordered[i]->numDeps; j++) {
      memcpy(cur, &dep->id, sizeof(dep->id));
      cur += sizeof(dep->id);
      dep = dep->next;
    }
  }

  DestroyHashMap(&map);
  DestroyHashMap(&valid);
  DestroyHashMap(&pending);
  FreeStats(stats);
}
