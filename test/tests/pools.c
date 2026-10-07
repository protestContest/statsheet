#include "harness.h"
#include "card.h"
#include "stats.h"
#include "instance.h"
#include "effect.h"
#include "feature.h"
#include "item.h"
#include "save.h"
#include "hooks.h"
#include "views.h"
#include <stdio.h>

/*
Pools (state that counts uses and recharges on rests), the rests
that refill them, and list slots (support/model.md "Resting", "State type:
pool").
*/

static Card *Need(u8 kind, char *name)
{
  Card *card = FindCard(kind, HashStr(name));
  if (!card) Fail(__FILE__, __LINE__, "no %c card %s", kind, name);
  return card;
}

// code run as the instance
static i32 EvalAs(Instance *inst, char *code)
{
  void *prev = SetCurrentEntity(inst);
  i32 v = EvalCode(code);
  SetCurrentEntity(prev);
  return v;
}

static Feature *Grant(char *name)
{
  GrantFeature(Need('F', name));
  return FeatureAt(NumFeatures() - 1);
}

static Feature *Granted(char *name)
{
  for (u32 i = 0; i < NumFeatures(); i++) {
    if (StrEq(CardTitle(FeatureAt(i)->def), name)) return FeatureAt(i);
  }
  Fail(__FILE__, __LINE__, "%s isn't granted", name);
  return 0;
}

// a finished rest is a save checkpoint, so these need a saved character
static void SavedCharacter(void)
{
  EraseSaveMemory();
  InitSaves();
  CreateSave("Test");
}

// a pool starts full, spends, and refuses with an alert when empty
TEST(pool_spends_and_refuses)
{
  Lenient(true);
  Feature *lucky = Grant("Lucky");
  i32 pb = StatOf("PB");
  CHECK_EQ(EvalAs(lucky, "\"luck\" ^Remaining"), pb);
  CHECK_EQ(EvalAs(lucky, "1 \"luck\" ^Spend"), 1);
  CHECK_EQ(EvalAs(lucky, "\"luck\" ^Remaining"), pb - 1);
  CHECK_EQ(EvalAs(lucky, "1 \"luck\" ^Restore \"luck\" ^Remaining"), pb);
  CHECK_EQ(EvalAs(lucky, "9 \"luck\" ^Restore \"luck\" ^Remaining"), pb);  // capped
  CHECK_EQ(EvalAs(lucky, "99 \"luck\" ^Spend"), 0);
  CHECK(Transcript("Not enough uses left"));
  CHECK_EQ(EvalAs(lucky, "\"luck\" ^Remaining"), pb);
}

// a short rest refills short pools only; a long rest refills both
TEST(rests_refill_by_reset)
{
  Lenient(true);
  SavedCharacter();
  Feature *orc = Grant("Orc");
  EvalAs(orc, "1 \"rush\" ^Spend _ 1 \"endure\" ^Spend _");
  i32 full = StatOf("PB");
  CHECK_EQ(EvalAs(orc, "\"rush\" ^Remaining"), full - 1);
  RunShortRest();
  CHECK_EQ(EvalAs(orc, "\"rush\" ^Remaining"), full);
  CHECK_EQ(EvalAs(orc, "\"endure\" ^Remaining"), 0);
  Answer(1);  // Take a Long Rest? Rest
  RunLongRest();
  CHECK_EQ(EvalAs(orc, "\"endure\" ^Remaining"), 1);
}

// backing out of a rest's checklist interrupts it: nothing recharges
TEST(interrupted_rest_recharges_nothing)
{
  Lenient(true);
  SavedCharacter();
  Feature *orc = Grant("Orc");
  EvalAs(orc, "1 \"rush\" ^Spend _");
  Answer(-1);  // [B] out of the Short Rest checklist
  RunShortRest();
  CHECK_EQ(EvalAs(orc, "\"rush\" ^Remaining"), StatOf("PB") - 1);
}

// a long rest resets spent spell slots
TEST(long_rest_resets_slots)
{
  Lenient(true);
  SavedCharacter();
  UpdateStat(GetStat("L1SlotsUsed"), 2);
  Answer(1);
  RunLongRest();
  CHECK_EQ(StatOf("L1SlotsUsed"), 0);
}

// the wand regains 1d6+1 at dawn, never past its 7 charges
TEST(wand_regains_at_dawn)
{
  Lenient(true);
  SavedCharacter();
  AddItem(Need('I', "Wand of Magic Missiles")->id, 1, 0);
  Item *wand = ItemAt(NumItems() - 1);
  CHECK_EQ(EvalAs(wand, "\"charges\" ^Remaining"), 7);
  EvalAs(wand, "7 \"charges\" ^Spend _");
  Answer(1);
  RunLongRest();
  i32 left = EvalAs(wand, "\"charges\" ^Remaining");
  CHECK(left >= 2 && left <= 7);
}

// a pool puts itself in the card's Edit menu: set the uses left
TEST(pool_in_edit_menu)
{
  Lenient(true);
  Feature *lucky = Grant("Lucky");
  CHECK(InstanceHasEdit(lucky->def));
  Answer(1);  // the only entry runs directly: the number prompt
  RunInstanceEdit(lucky);
  CHECK_EQ(EvalAs(lucky, "\"luck\" ^Remaining"), 1);
}

/*
List slots: ^GetState gives a copy, ^SetState stores a copy, and the save
keeps every element. The test card (test/cards/list-state.txt) arrives as a
scan, so it also rides the save's card pool.
*/
static Feature *GrantListCard(void)
{
  FILE *f = fopen("build/test/tag-list-state.bin", "rb");
  if (!f) Fail(__FILE__, __LINE__, "no tag-list-state.bin");
  static u8 payload[4096];
  u32 len = (u32)fread(payload, 1, sizeof payload, f);
  fclose(f);
  u8 *wrapped = Alloc(len + 4);
  *(u32*)wrapped = len << 8;
  Copy(payload, wrapped + 4, len);
  CardPreview p = PreviewCardPayload(wrapped, len + 4);
  CommitPreview(&p);
  return Grant("List State");
}

static void SaveLists(void *arg)
{
  Lenient(true);
  Feature *feat = GrantListCard();
  CHECK_EQ(EvalAs(feat, "\"picks\" ^GetState #"), 2);
  CHECK_EQ(EvalAs(feat, "\"picks\" ^GetState 1 @"), 3);
  EvalAs(feat, "{\"Fire\" \"Cold\" 7} \"picks\" ^SetState");
  EvalAs(feat, "1 \"uses\" ^Spend _");
  CreateSave("Test");
}

static void LoadLists(void *arg)
{
  Lenient(true);
  InitSaves();
  CHECK(LoadSaveAt(0));
  Feature *feat = Granted("List State");
  CHECK_EQ(EvalAs(feat, "\"picks\" ^GetState #"), 3);
  CHECK_EQ((u32)EvalAs(feat, "\"picks\" ^GetState 1 @"), HashStr("Cold"));
  CHECK_EQ(EvalAs(feat, "\"picks\" ^GetState 2 @"), 7);
  CHECK_EQ(EvalAs(feat, "\"uses\" ^Remaining"), 1);
}

TEST(list_slots_save)
{
  EraseSaveMemory();
  char *msg = Isolated(SaveLists, 0);
  if (msg) Fail(__FILE__, __LINE__, "saving: %s", msg);
  msg = Isolated(LoadLists, 0);
  if (msg) Fail(__FILE__, __LINE__, "loading: %s", msg);
}

// a rest's hooks see its Rest field ("Rest" ^Context)
TEST(rests_set_the_rest_field)
{
  Lenient(true);
  LoadTestCard("context-probe");
  AddEffect(HashStr("Rest Probe"), 0, 0);
  CreateSave("Test");  // a rest ends in a save
  Answer(1);  // Take a Long Rest?
  RunLongRest();
  CHECK_EQ(StatOf("Gold"), (i32)HashStr("Long"));
  RunShortRest();
  CHECK_EQ(StatOf("Gold"), (i32)HashStr("Short"));
}

// a max that rises brings its uses at once: Lucky gains a point with PB
TEST(pool_max_rising_brings_its_uses)
{
  Lenient(true);
  UpdateStat(GetStat("Level"), 4);
  GrantFeature(FindCard('F', HashStr("Lucky")));
  Feature *lucky = FeatureAt(NumFeatures() - 1);
  void *prev = SetCurrentEntity(lucky);
  EvalCode("1 \"luck\" ^Spend _");
  CHECK_EQ(EvalCode("\"luck\" ^Remaining"), 1);  // PB 2, one spent
  UpdateStat(GetStat("Level"), 5);
  CHECK_EQ(EvalCode("\"luck\" ^Remaining"), 2);  // PB 3, still one spent
  SetCurrentEntity(prev);
}
