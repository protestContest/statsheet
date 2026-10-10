#include "harness.h"
#include "card.h"
#include "stats.h"
#include "instance.h"
#include "feature.h"
#include "effect.h"
#include "combat.h"
#include "item.h"
#include "spells.h"
#include "save.h"
#include "hooks.h"

/*
One instance store, the unique/many policy, and the save's one
instance list (support/model.md "Instances", "The save").
*/

static Card *Need(u8 kind, char *name)
{
  Card *card = FindCard(kind, HashStr(name));
  if (!card) Fail(__FILE__, __LINE__, "no %c card %s", kind, name);
  return card;
}

static i32 EvalAs(Instance *inst, char *code)
{
  void *prev = SetCurrentEntity(inst);
  i32 v = EvalCode(code);
  SetCurrentEntity(prev);
  return v;
}

static Effect *Newest(u32 nameHash)
{
  Effect *found = 0;
  for (u32 i = 0; i < NumActiveEffects(); i++) {
    Effect *e = ActiveEffectAt(i);
    if (e->def->id == nameHash && !e->removing) found = e;
  }
  return found;
}

// Exhaustion is one unique instance holding its level: adding it again
// raises the level (its effect.before), Speed -5 a level; removing it ends it
TEST(exhaustion_raises_its_level)
{
  Lenient(true);
  u32 exhaustion = HashStr("Exhaustion");
  i32 speed = StatOf("Speed");
  for (u32 i = 0; i < 3; i++) AddEffect(exhaustion, 0, 0);
  CHECK_EQ(EffectCount(exhaustion), 1);
  CHECK_EQ(EvalAs(Newest(exhaustion), "\"lvl\" ^GetState"), 3);
  CHECK_EQ(StatOf("Speed"), speed - 15);
  RemoveEffectInstance(Newest(exhaustion));
  CHECK_EQ(EffectCount(exhaustion), 0);
  CHECK_EQ(StatOf("Speed"), speed);
}

// a long rest lowers the level by one
TEST(long_rest_removes_one_exhaustion_level)
{
  Lenient(true);
  u32 exhaustion = HashStr("Exhaustion");
  for (u32 i = 0; i < 3; i++) AddEffect(exhaustion, 0, 0);
  FireHook("longrest.end");
  CHECK_EQ(EvalAs(Newest(exhaustion), "\"lvl\" ^GetState"), 2);
}

// time-based hooks run for every instance of a group: two Poisoned that
// remove themselves at turn.start both go (rules hooks reach the oldest)
TEST(time_hooks_run_per_instance)
{
  Lenient(true);
  LoadTestCard("turn-ender");
  AddEffect(HashStr("Turn Ender"), 0, 0);
  AddEffect(HashStr("Turn Ender"), 0, 0);
  FireHook("turn.start");
  CHECK_EQ(EffectCount(HashStr("Turn Ender")), 0);
  CHECK_EQ(TranscriptCount("alert: Turn Ender ends"), 1);  // ^Remind: once
}

// Paralyzed and Stunned each add their own Incapacitated; removing
// Paralyzed takes only its own
TEST(dependents_from_two_sources)
{
  Lenient(true);
  u32 incapacitated = HashStr("Incapacitated");
  AddEffect(HashStr("Paralyzed"), 0, 0);
  AddEffect(HashStr("Stunned"), 0, 0);
  CHECK_EQ(EffectCount(incapacitated), 2);
  RemoveEffectNamed(HashStr("Paralyzed"));
  CHECK_EQ(EffectCount(incapacitated), 1);
  CHECK_EQ(Newest(incapacitated)->source, Newest(HashStr("Stunned"))->id);
}

// Cover is unique: Half replaces Three-Quarters, and the AC follows
TEST(cover_variant_replaces)
{
  Lenient(true);
  u32 cover = HashStr("Cover");
  i32 ac = StatOf("AC");
  AddEffect(cover, HashStr("Three-Quarters"), 0);
  CHECK_EQ(StatOf("AC"), ac + 5);
  AddEffect(cover, HashStr("Half"), 0);
  CHECK_EQ(EffectCount(cover), 1);
  CHECK_EQ(Newest(cover)->variant, HashStr("Half"));
  CHECK(StrEq(InstanceLabel(Newest(cover)), "Cover (Half)"));
  CHECK_EQ(StatOf("AC"), ac + 2);
}

// granting is idempotent for one parent; a unique feature granted by another
// replaces its instance
TEST(unique_feature_regrant_replaces)
{
  Lenient(true);
  Card *lucky = Need('F', "Lucky");
  GrantFeature(lucky);
  u32 n = NumFeatures();
  u32 first = FeatureAt(n - 1)->id;
  GrantFeature(lucky);
  CHECK_EQ(NumFeatures(), n);
  CHECK_EQ(FeatureAt(n - 1)->id, first);
  GrantFeatureFrom(lucky, 0, 9999);  // another parent's grant
  CHECK_EQ(NumFeatures(), n);
  CHECK(FeatureAt(n - 1)->id != first);
}

// a stateless item stacks with a count; one with state gets an entry each;
// a variant stacks apart
TEST(stateless_items_stack)
{
  Lenient(true);
  u32 before = NumItems();
  AddItem(Need('I', "Dart")->id, 3, 0);
  AddItem(Need('I', "Dart")->id, 2, 0);
  CHECK_EQ(NumItems(), before + 1);
  CHECK_EQ(ItemCount(ItemAt(NumItems() - 1)), 5);
  AddItem(Need('I', "Dagger")->id, 2, 0);
  CHECK_EQ(NumItems(), before + 2);
  AddItem(Need('I', "Dagger")->id, 1, HashStr("+1"));
  CHECK_EQ(NumItems(), before + 3);
  AddItem(Need('I', "Wand of Magic Missiles")->id, 2, 0);
  CHECK_EQ(NumItems(), before + 5);
}

// one concentration at a time: the new one replaces the old
TEST(concentration_is_unique)
{
  Lenient(true);
  u32 conc = HashStr("Concentration");
  AddEffect(HashStr("Concentration"), HashStr("Bless"), 0);
  AddEffect(HashStr("Concentration"), HashStr("Fly"), 0);
  CHECK_EQ(EffectCount(conc), 1);
  CHECK_EQ(ConcentratingOn(), HashStr("Fly"));
}

// an effect.before that adds the same effect can't recurse forever
TEST(effect_before_cant_recurse)
{
  Lenient(true);
  RegisterOwnedHook("effect.before", "_ \"Blinded\" = [0 \"Blinded\" ^AddEffect] ?", 0);
  AddEffect(HashStr("Blinded"), 0, 0);
  CHECK_EQ(EffectCount(HashStr("Blinded")), 1);
}

/*
A save naming a card the ROM no longer has: the instance is skipped with
everything under it, and the rest loads. The save side renames two saved
definitions in SRAM (a learned, prepared spell and a species with its
Darkvision) and fixes the record's checksum.
*/
#define RECORD_AT 8              // the magic, then an empty card pool
#define RECORD_HEAD (2 + 1 + 16 + 4)

static void Rename(u8 kind, u32 from, u32 to)
{
  u32 len = SAVE_DATA[RECORD_AT] | (SAVE_DATA[RECORD_AT + 1] << 8);
  for (u32 at = RECORD_AT + RECORD_HEAD; at + 5 <= RECORD_AT + len; at++) {
    u32 v = SAVE_DATA[at + 1] | (SAVE_DATA[at + 2] << 8)
          | ((u32)SAVE_DATA[at + 3] << 16) | ((u32)SAVE_DATA[at + 4] << 24);
    if (SAVE_DATA[at] != kind || v != from) continue;
    for (u32 b = 0; b < 4; b++) SAVE_DATA[at + 1 + b] = (u8)(to >> (8 * b));
    u32 sum = Hash((void*)(SAVE_DATA + RECORD_AT + RECORD_HEAD), len - RECORD_HEAD);
    for (u32 b = 0; b < 4; b++) SAVE_DATA[RECORD_AT + RECORD_HEAD - 4 + b] = (u8)(sum >> (8 * b));
    return;
  }
  Fail(__FILE__, __LINE__, "no saved %c %08x", kind, (unsigned)from);
}

static void SaveWithMissingCards(void *arg)
{
  Lenient(true);
  GrantFeature(Need('F', "Spellcasting"));
  GrantFeature(Need('F', "Elf"));
  LearnSpell(HashStr("Fireball"), 0);
  PrepareSpell(HashStr("Fireball"));
  LearnSpell(HashStr("Shield"), 0);
  AddEffect(HashStr("Blinded"), 0, 0);
  CreateSave("Test");
  Rename('S', HashStr("Fireball"), HashStr("No Such Spell"));
  Rename('F', HashStr("Elf"), HashStr("No Such Species"));
}

static void LoadWithMissingCards(void *arg)
{
  Lenient(true);
  InitSaves();
  CHECK(LoadSaveAt(0));
  EnsurePrepared();
  CHECK(!SpellKnown(HashStr("Fireball")));
  CHECK(SpellKnown(HashStr("Shield")));
  CHECK(FeatureGranted(Need('F', "Spellcasting")));
  CHECK(!FeatureGranted(Need('F', "Elf")));
  CHECK_EQ(EffectCount(HashStr("Darkvision")), 0);  // Elf's, skipped with it
  CHECK_EQ(EffectCount(HashStr("Blinded")), 1);
  NumPreparedOfKind(false);
}

TEST(save_with_missing_cards_loads)
{
  EraseSaveMemory();
  char *msg = Isolated(SaveWithMissingCards, 0);
  if (msg) Fail(__FILE__, __LINE__, "saving: %s", msg);
  msg = Isolated(LoadWithMissingCards, 0);
  if (msg) Fail(__FILE__, __LINE__, "loading: %s", msg);
}

// loading a character first clears what an abandoned creation left
static void SaveGold(void *arg)
{
  Lenient(true);
  UpdateStat(GetStat("Gold"), 7);
  CreateSave("Test");
}

static void LoadOverLeftovers(void *arg)
{
  Lenient(true);
  InitSaves();
  UpdateStat(GetStat("Gold"), 100);       // an abandoned creation's leftovers
  UpdateStat(GetStat("SpellSaveDC"), 30);
  AddEffect(HashStr("Blinded"), 0, 0);
  CHECK(LoadSaveAt(0));
  CHECK_EQ(StatOf("Gold"), 7);
  CHECK_EQ(GetStat("SpellSaveDC")->adj, 0);
  CHECK_EQ(EffectCount(HashStr("Blinded")), 0);
}

TEST(load_resets_the_character)
{
  EraseSaveMemory();
  char *msg = Isolated(SaveGold, 0);
  if (msg) Fail(__FILE__, __LINE__, "saving: %s", msg);
  msg = Isolated(LoadOverLeftovers, 0);
  if (msg) Fail(__FILE__, __LINE__, "loading: %s", msg);
}

static u32 IndexOf(u32 id)
{
  for (u32 i = 0; i < NumItems(); i++) if (ItemAt(i)->id == id) return i;
  return 0;
}

// equipping one unit splits it off; unequipping merges it back
TEST(equip_splits_one_off_a_stack)
{
  Lenient(true);
  u32 before = NumItems();
  u32 stack = AddItem(Need('I', "Robe")->id, 2, 0);
  SetItemEquipped(IndexOf(stack), true);
  CHECK_EQ(NumItems(), before + 2);
  CHECK_EQ(ItemCount(ItemById(stack)), 1);
  Item *held = ItemAt(NumItems() - 1);
  CHECK(held->flags & INST_EQUIPPED);
  SetItemEquipped(IndexOf(held->id), false);
  CHECK_EQ(NumItems(), before + 1);
  CHECK_EQ(ItemCount(ItemById(stack)), 2);
}

// empty containers stack; filling one splits it off; emptying it merges back
TEST(empty_containers_stack)
{
  Lenient(true);
  u32 before = NumItems();
  u32 sacks = AddItem(Need('I', "Sack")->id, 1, 0);
  AddItem(Need('I', "Sack")->id, 1, 0);
  CHECK_EQ(NumItems(), before + 1);
  CHECK_EQ(ItemCount(ItemById(sacks)), 2);
  u32 dart = AddItem(Need('I', "Dart")->id, 1, 0);
  PutItemIn(dart, sacks);
  CHECK_EQ(ItemCount(ItemById(sacks)), 1);
  u32 full = ItemById(dart)->source;
  CHECK(full != sacks);
  TakeItemOut(IndexOf(dart));
  CHECK(ItemById(full) == 0);
  CHECK_EQ(ItemCount(ItemById(sacks)), 2);
}

// an effect's `duration` is its row's right side when it has no viewdef
TEST(effect_duration_shows_on_its_row)
{
  LoadTestCard("timed-effect");
  Effect *e = AddEffect(HashStr("Timed Effect"), 0, 0);
  CHECK(e && e->view != nil);
}

// an effect's ttl: its card's duration in rounds; time passing ends it at 0
TEST(effect_ttl_counts_down)
{
  LoadTestCard("timed-effect");
  Effect *e = AddEffect(HashStr("Timed Effect"), 0, 0);
  CHECK_EQ(e->ttl, 600);  // 1 hr
  char buf[16];
  FormatTTL(e->ttl, buf);
  CHECK(StrEq(buf, "1 hr"));
  PassTime(545);
  FormatTTL(e->ttl, buf);
  CHECK(StrEq(buf, "6 min"));  // 55 rounds, rounded up
  PassTime(50);
  FormatTTL(e->ttl, buf);
  CHECK(StrEq(buf, "5 rnd"));
  PassTime(5);
  CHECK_EQ(EffectCount(HashStr("Timed Effect")), 0);
}

// a spell's effects take its duration (the generic Spell row)
TEST(spell_effect_ttl_from_its_spell)
{
  Effect *e = AddEffect(HashStr("Spell"), HashStr("Light"), 0);
  CHECK_EQ(e->ttl, 600);
  EvalAs(e, "\"10 min\" ^SetDuration");
  CHECK_EQ(e->ttl, 100);
  EvalAs(e, "\"Inf\" ^SetDuration");
  CHECK_EQ(e->ttl, 0);
}

// combat's end ends what has under a minute left, nothing longer
TEST(combat_end_ends_short_effects)
{
  Lenient(true);
  LoadTestCard("timed-effect");
  AddEffect(HashStr("Timed Effect"), 0, 0);       // 1 hr
  AddEffect(HashStr("Spell"), HashStr("Shield"), 0);  // 1 rnd
  BeginCombat();
  EndCombat();
  CHECK_EQ(EffectCount(HashStr("Timed Effect")), 1);
  CHECK_EQ(EffectCount(HashStr("Spell")), 0);
}
