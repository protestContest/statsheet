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

/* Every card loads */

TEST(cards_load)
{
  char kinds[] = "FESI";
  for (u32 k = 0; k < 4; k++) {
    u32 n = NumCardsOfType(kinds[k]);
    CHECK(n > 0);
    for (u32 i = 0; i < n; i++) {
      Card *card = CardOfTypeAt(kinds[k], i);
      CHECK(FindCard(kinds[k], card->id) != 0);
      char *desc = CardDescription(card);
      if (desc) Free(desc);
    }
  }
}

TEST(card_names_unique)
{
  char kinds[] = "FESI";
  for (u32 k = 0; k < 4; k++) {
    u32 n = NumCardsOfType(kinds[k]);
    for (u32 i = 0; i < n; i++) {
      for (u32 j = i + 1; j < n; j++) {
        Card *a = CardOfTypeAt(kinds[k], i), *b = CardOfTypeAt(kinds[k], j);
        if (a->id == b->id) {
          Fail(__FILE__, __LINE__, "two %c cards named %s", kinds[k], CardTitle(a));
        }
      }
    }
  }
}

/*
Add/remove round trip: adding a card and removing it again must leave every
stat as it was. Each card runs in its own process; prompts get their safe
defaults.
*/

typedef struct {
  u32 n;
  i32 *value;
  i32 *adj;
} Snapshot;

static Snapshot TakeSnapshot(void)
{
  Stat *stats = AllStats();
  Snapshot s;
  s.n = VecCount(stats);
  s.value = Alloc(s.n * sizeof(i32));
  s.adj = Alloc(s.n * sizeof(i32));
  for (u32 i = 0; i < s.n; i++) {
    s.value[i] = StatEffective(&stats[i]);
    s.adj[i] = stats[i].adj;
  }
  return s;
}

// resources a card may spend or give on purpose (healing on add, temporary
// HP, a spent reaction): not something removal takes back
static bool Resource(u32 id)
{
  static char *names[] = {"HP", "TmpHP", "ReactionUsed", "BonusActionUsed",
      "HeroicInspiration", "Gold"};
  for (u32 i = 0; i < ArrayCount(names); i++) {
    if (id == HashStr(names[i])) return true;
  }
  return false;
}

static void CheckSnapshot(Snapshot *s, char *what)
{
  Stat *stats = AllStats();
  CHECK_EQ(VecCount(stats), s->n);
  for (u32 i = 0; i < s->n; i++) {
    if (Resource(stats[i].id)) continue;
    if (StatEffective(&stats[i]) != s->value[i] || stats[i].adj != s->adj[i]) {
      Fail(__FILE__, __LINE__, "%s left %s at %d (was %d)", what,
          GetString(stats[i].id), StatEffective(&stats[i]), s->value[i]);
    }
  }
}

static void FeatureRoundTrip(void *arg)
{
  Card *def = arg;
  Lenient(true);
  u32 before = NumFeatures();
  Snapshot s = TakeSnapshot();
  GrantFeature(def);
  while (FeatureGranted(def)) RevokeFeature(def);  // a levels card: one per level
  CheckSnapshot(&s, "grant + revoke");
  CHECK_EQ(NumFeatures(), before);
}

// an effect may leave plain facts behind on purpose (Unconscious leaves you
// Prone; Haste ending leaves you Lethargic): those are removed too, and then
// everything must be as it was
static void EffectRoundTrip(void *arg)
{
  Card *def = arg;
  Lenient(true);
  u32 before = NumActiveEffects();
  u32 firstNew = PeekNextInstanceId();
  Snapshot s = TakeSnapshot();
  AddEffect(def->id, 0, 0);
  RemoveEffectNamed(def->id);
  for (bool more = true; more; ) {
    more = false;
    for (u32 i = 0; i < NumActiveEffects(); i++) {
      Effect *e = ActiveEffectAt(i);
      if (e->id >= firstNew && e->source == 0 && !e->removing) {
        RemoveEffectInstance(e);
        more = true;
        break;
      }
    }
  }
  CheckSnapshot(&s, "add + remove");
  CHECK_EQ(NumActiveEffects(), before);
}

static void ItemRoundTrip(void *arg)
{
  Card *def = arg;
  Lenient(true);
  u32 before = NumItems();
  Snapshot s = TakeSnapshot();
  u32 id = AddItem(def->id, 1, 0);
  CHECK(NumItems() > before);
  if (id) {  // 0 is a bundle (a pack), which adds its contents instead
    u32 n = 0;
    while (n < NumItems() && ItemAt(n)->id != id) n++;
    CHECK(n < NumItems());
    u32 flags = ItemFlags(def);
    if (flags & ITEM_WEARABLE) SetItemEquipped(n, true);
    if (flags & ITEM_ATTUNABLE) SetItemAttuned(n, true);
    if (flags & ITEM_ATTUNABLE) SetItemAttuned(n, false);
    if (flags & ITEM_WEARABLE) SetItemEquipped(n, false);
  }
  while (NumItems() > before) DropItemAt(NumItems() - 1);
  CheckSnapshot(&s, "add + equip + attune + reverse + drop");
  CHECK_EQ(NumItems(), before);
}

static void SpellRoundTrip(void *arg)
{
  Card *def = arg;
  Lenient(true);
  Snapshot s = TakeSnapshot();
  LearnSpell(def->id, 0);
  ForgetSpell(def->id);
  CheckSnapshot(&s, "learn + forget");
}

/*
Cards known to fail their round trip, with the bug. A known card that
passes is reported, so the list shrinks as stages fix them.
*/
static char *knownRoundTrip[][2] = {
  {0, 0},  // none known
};

static char *KnownRoundTrip(char *name)
{
  for (u32 i = 0; i < ArrayCount(knownRoundTrip); i++) {
    if (knownRoundTrip[i][0] && strcmp(knownRoundTrip[i][0], name) == 0) return knownRoundTrip[i][1];
  }
  return 0;
}

// runs each card of a kind through fn in its own process; fails listing
// every card that failed unexpectedly, or passed while listed as known
static void RoundTrip(u8 kind, void (*fn)(void *))
{
  u32 n = NumCardsOfType(kind), failed = 0, fixed = 0;
  for (u32 i = 0; i < n; i++) {
    Card *card = CardOfTypeAt(kind, i);
    if (kind != 'E' && CardCompanion(card)) continue;
    char *msg = Isolated(fn, card);
    char *known = KnownRoundTrip(CardTitle(card));
    if (msg && !known) {
      failed++;
      printf("         %c %s: %s\n", kind, CardTitle(card), msg);
    } else if (!msg && known) {
      fixed++;
      printf("         %c %s: passes now (was known: %s)\n", kind, CardTitle(card), known);
    }
  }
  if (failed || fixed) {
    Fail(__FILE__, __LINE__, "%u of %u cards failed, %u known failures fixed",
        failed, n, fixed);
  }
}

TEST(features_round_trip) { RoundTrip('F', FeatureRoundTrip); }
TEST(effects_round_trip) { RoundTrip('E', EffectRoundTrip); }
TEST(items_round_trip) { RoundTrip('I', ItemRoundTrip); }
TEST(spells_round_trip) { RoundTrip('S', SpellRoundTrip); }
