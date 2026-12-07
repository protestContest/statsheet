#include "harness.h"
#include "prof.h"
#include "card.h"
#include "stats.h"
#include "feature.h"
#include "effect.h"
#include "item.h"
#include "spells.h"
#include "save.h"
#include "instance.h"
#include "roll.h"
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>

/*
Save round trip: one process builds a character and saves it; a second,
booted fresh, loads it. Both describe the character as text (stats,
features, effects, items, spells), and the descriptions must match.
*/

#define DESC_SIZE 0x20000
static char *saved;  // shared between the two processes

static char *Append(char *out, char *end, char *fmt, ...)
  __attribute__((format(printf, 3, 4)));
#include <stdarg.h>
static char *Append(char *out, char *end, char *fmt, ...)
{
  va_list args;
  va_start(args, fmt);
  int n = vsnprintf(out, (size_t)(end - out), fmt, args);
  va_end(args);
  return n > 0 && out + n < end ? out + n : end;
}

static void Describe(char *out)
{
  char *end = out + DESC_SIZE - 1;
  Stat *stats = AllStats();
  for (u32 i = 0; i < VecCount(stats); i++) {
    out = Append(out, end, "stat %s %d %d\n", GetString(stats[i].id),
        StatEffective(&stats[i]), stats[i].adj);
  }
  for (u32 i = 0; i < NumInstances(); i++) {
    Instance *inst = InstanceAt(i);
    out = Append(out, end, "%c %s id %u v %u src %u flags %u count %u ttl %u state",
        inst->def->type, InstanceLabel(inst), inst->id, inst->variant,
        inst->source, inst->flags, inst->count, inst->ttl);
    for (u32 n = 0; n < inst->def->numSlots; n++) out = Append(out, end, " %d", inst->state[n]);
    if (inst->def->type == 'S') out = Append(out, end, " prepared %d", SpellPrepared(inst->def->id));
    out = Append(out, end, "\n");
  }
  for (u32 i = 0; i < NumProfRows(); i++) {
    ProfRow *row = ProfRowAt(i);
    out = Append(out, end, "prof %s %s %u %u %d\n", profKinds[row->kind],
        GetString(row->name), row->prof, row->exp, row->adj);
  }
  out = Append(out, end, "next id %u\n", PeekNextInstanceId());
  *out = 0;
}

static Card *Need(u8 kind, char *name)
{
  Card *card = FindCard(kind, HashStr(name));
  if (!card) Fail(__FILE__, __LINE__, "no %c card %s", kind, name);
  return card;
}

static void SaveSide(void *arg)
{
  Lenient(true);
  GrantCharacter();  // what creation does: the root (Heroic Inspiration)
  GrantFeature(Need('F', "Lucky"));
  GrantFeature(Need('F', "Tough"));
  AddEffect(Need('E', "Blinded")->id, 0, 0);
  AddEffect(Need('E', "Paralyzed")->id, 0, 0);
  AddEffect(Need('E', "Exhaustion")->id, 0, 0);
  AddEffect(Need('E', "Exhaustion")->id, 0, 0);
  AddEffect(Need('E', "Cover")->id, HashStr("Half"), 0);
  AddEffect(Need('E', "Spell")->id, HashStr("Light"), 0);  // a ttl of 600
  PassTime(7);
  AddItem(Need('I', "Dagger")->id, 2, 0);
  AddItem(Need('I', "Wand of Magic Missiles")->id, 1, 0);
  AddItem(Need('I', "Dart")->id, 5, 0);
  LearnSpell(Need('S', "Fireball")->id, 0);
  LearnSpell(Need('S', "Shield")->id, 0);
  UpdateStat(GetStat("HP"), StatEffective(GetStat("HP")) - 3);
  GainProf(PROF_SKILL, HashStr("Arcana"), 1, 1);
  GainProf(PROF_SKILL, HashStr("Arcana"), 1, 1);
  GainProf(PROF_SKILL, HashStr("Stealth"), 2, 1);
  GainProf(PROF_WEAPON, InternString("Exotic Whip", 11), 1, 1);  // homebrew: text survives
  SetProfTier(PROF_LANGUAGE, InternString("Draconic", 8), 1);
  CreateSave("Test");
  Describe(saved);
}

static void LoadSide(void *arg)
{
  Lenient(true);
  InitSaves();
  CHECK_EQ(NumSaves(), 1);
  CHECK(LoadSaveAt(0));
  static char now[DESC_SIZE];
  Describe(now);
  char *a = saved, *b = now;
  while (*a && *b) {
    char *ea = strchr(a, '\n'), *eb = strchr(b, '\n');
    if (!ea || !eb || ea - a != eb - b || strncmp(a, b, (size_t)(ea - a)) != 0) {
      Fail(__FILE__, __LINE__, "saved \"%.*s\", loaded \"%.*s\"",
          ea ? (int)(ea - a) : 60, a, eb ? (int)(eb - b) : 60, b);
    }
    a = ea + 1;
    b = eb + 1;
  }
  if (*a) Fail(__FILE__, __LINE__, "missing after load: \"%.80s\"", a);
  if (*b) Fail(__FILE__, __LINE__, "extra after load: \"%.80s\"", b);
}

TEST(save_round_trip)
{
  saved = mmap(0, DESC_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  EraseSaveMemory();
  char *msg = Isolated(SaveSide, 0);
  if (msg) Fail(__FILE__, __LINE__, "saving: %s", msg);
  msg = Isolated(LoadSide, 0);
  if (msg) Fail(__FILE__, __LINE__, "loading: %s", msg);
}

/*
A record with no instances is built on its first load (save format.md "A
record built on load"): its Class, Background and Species stats name the
cards granted, and their grants fill in everything up to its Level.
*/
static void SaveUnbuilt(void *arg)
{
  Lenient(true);
  ClearInstances();
  UpdateStat(GetStat("Level"), 5);
  UpdateStat(GetStat("Class"), (i32)HashStr("Wizard"));
  UpdateStat(GetStat("Background"), (i32)HashStr("Sage"));
  UpdateStat(GetStat("Species"), (i32)HashStr("Human"));
  CreateSave("Built");
  CHECK_EQ(NumInstances(), 0);
}

static u32 Count(char *name)
{
  u32 n = 0;
  for (u32 i = 0; i < NumFeatures(); i++) n += FeatureAt(i)->def->id == HashStr(name);
  return n;
}

static void LoadBuilt(void *arg)
{
  Lenient(true);
  InitSaves();
  CHECK(LoadSaveAt(0));
  CHECK_EQ(Count("Wizard"), 1);
  CHECK_EQ(Count("Sage"), 1);
  CHECK_EQ(Count("Human"), 1);
  CHECK_EQ(Count("Heroic Inspiration"), 1);
  CHECK_EQ(StatOf("HitDieType"), 6);           // the Wizard card's onadd
  CHECK(StatOf("HP") > 0 && StatOf("HP") == StatOf("MaxHP"));
}

TEST(an_empty_record_is_built_on_load)
{
  EraseSaveMemory();
  char *msg = Isolated(SaveUnbuilt, 0);
  if (msg) Fail(__FILE__, __LINE__, "saving: %s", msg);
  msg = Isolated(LoadBuilt, 0);
  if (msg) Fail(__FILE__, __LINE__, "loading: %s", msg);
}

/*
Saves from each record version still load whole (save format.md
"Compatibility"). test/saves/v1.sav is a played level 20 Wizard with a
scanned card in the pool (test/cards/roll-noter.txt), as version 1 first wrote
it; never regenerate it.
*/
static void LoadV1(void *arg)
{
  Lenient(true);
  InitSaves();
  CHECK_EQ(NumSaves(), 1);
  CHECK(LoadSaveAt(0));
  CHECK_EQ(NumInstances(), 118);
  CHECK_EQ(StatOf("Level"), 20);
  CHECK_EQ(StatOf("HP"), 125);
  CHECK_EQ(StatOf("Gold"), 2750);
  CHECK_EQ(NumKnown(), 54);
  CHECK_EQ(NumProfRows(), 12);
  // the scanned card's packed code still names the same traps
  CheckRoll(HashStr("Athletics"), 12, 0);
  CHECK(Transcript("Topple: DC 13, Push"));
}

TEST(version_1_saves_load)
{
  EraseSaveMemory();
  FILE *f = fopen("test/saves/v1.sav", "rb");
  if (!f) Fail(__FILE__, __LINE__, "no test/saves/v1.sav");
  for (int b, i = 0; (b = fgetc(f)) != EOF; i++) SAVE_DATA[i] = (u8)b;
  fclose(f);
  char *msg = Isolated(LoadV1, 0);
  if (msg) Fail(__FILE__, __LINE__, "loading: %s", msg);
}
