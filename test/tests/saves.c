#include "harness.h"
#include "card.h"
#include "stats.h"
#include "feature.h"
#include "effect.h"
#include "item.h"
#include "spells.h"
#include "save.h"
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
  Feature **feats = GrantedFeatures();
  for (u32 i = 0; i < VecCount(feats); i++) {
    Feature *f = feats[i];
    out = Append(out, end, "feature %s id %u v %u src %u state", CardTitle(f->def),
        f->id, f->version, f->source);
    for (u32 n = 0; n < f->def->numSlots; n++) out = Append(out, end, " %d", f->state[n]);
    out = Append(out, end, "\n");
  }
  for (u32 i = 0; i < NumActiveEffects(); i++) {
    Effect *e = ActiveEffectAt(i);
    out = Append(out, end, "effect %s id %u v %u src %u state", CardTitle(e->def),
        e->id, e->version, e->source);
    for (u32 n = 0; n < e->def->numSlots; n++) out = Append(out, end, " %d", e->state[n]);
    out = Append(out, end, "\n");
  }
  for (u32 i = 0; i < NumItems(); i++) {
    Item *it = ItemAt(i);
    out = Append(out, end, "item %s id %u in %u eq %d att %d state", CardTitle(it->def),
        it->id, it->containedIn, it->equipped, it->attuned);
    for (u32 n = 0; n < it->def->numSlots; n++) out = Append(out, end, " %d", it->state[n]);
    out = Append(out, end, "\n");
  }
  for (u32 i = 0; i < NumKnown(); i++) {
    out = Append(out, end, "spell %s id %u src %u prepared %d\n",
        GetString(KnownSpellAt(i)), KnownInstanceAt(i), KnownSourceAt(i),
        SpellPrepared(KnownSpellAt(i)));
  }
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
  AddEffect(Need('E', "Blinded")->id, 0);
  AddEffect(Need('E', "Paralyzed")->id, 0);
  AddItem(Need('I', "Dagger")->id, 2);
  AddItem(Need('I', "Wand of Magic Missiles")->id, 1);
  LearnSpell(Need('S', "Fireball")->id);
  LearnSpell(Need('S', "Shield")->id);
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
