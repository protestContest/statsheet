#include "harness.h"
#include "card.h"
#include "stats.h"
#include "feature.h"
#include "effect.h"
#include "item.h"
#include "spells.h"
#include "save.h"
#include "instance.h"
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
    out = Append(out, end, "%c %s id %u v %u src %u flags %u count %u state",
        inst->def->type, InstanceLabel(inst), inst->id, inst->variant,
        inst->source, inst->flags, inst->count);
    for (u32 n = 0; n < inst->def->numSlots; n++) out = Append(out, end, " %d", inst->state[n]);
    if (inst->def->type == 'S') out = Append(out, end, " prepared %d", SpellPrepared(inst->def->id));
    out = Append(out, end, "\n");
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
  RunGrantSweep();  // what creation does: the universal features (Heroic Inspiration)
  GrantFeature(Need('F', "Lucky"));
  GrantFeature(Need('F', "Tough"));
  AddEffect(Need('E', "Blinded")->id, 0, 0);
  AddEffect(Need('E', "Paralyzed")->id, 0, 0);
  AddEffect(Need('E', "Exhaustion")->id, 0, 0);
  AddEffect(Need('E', "Exhaustion")->id, 0, 0);
  AddEffect(Need('E', "Cover")->id, HashStr("Half"), 0);
  AddItem(Need('I', "Dagger")->id, 2, 0);
  AddItem(Need('I', "Wand of Magic Missiles")->id, 1, 0);
  AddItem(Need('I', "Dart")->id, 5, 0);
  LearnSpell(Need('S', "Fireball")->id, 0);
  LearnSpell(Need('S', "Shield")->id, 0);
  UpdateStat(GetStat("HP"), StatEffective(GetStat("HP")) - 3);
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
