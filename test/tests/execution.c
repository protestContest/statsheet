#include "harness.h"
#include "card.h"
#include "hooks.h"
#include "feature.h"
#include "effect.h"
#include "spells.h"
#include "stats.h"

/*
The execution rules (support/model.md "Execution rules"): code runs as its
own instance (Self), and removal is two-phase, so code that removes other
instances, or itself, can't corrupt the lists or run a removed instance.
*/

static Card *Need(u8 kind, char *name)
{
  Card *card = FindCard(kind, HashStr(name));
  if (!card) Fail(__FILE__, __LINE__, "no %c card %s", kind, name);
  return card;
}

static void CheckNoEffects(void)
{
  if (NumActiveEffects() == 0) return;
  char names[200] = "";
  for (u32 i = 0; i < NumActiveEffects(); i++) {
    StrCat(names + StrLen(names), " ");
    StrCat(names + StrLen(names), ActiveEffectAt(i)->label);
  }
  Fail(__FILE__, __LINE__, "effects left:%s", names);
}

// a hook fired from another card's code runs as its own instance: Arcane
// Ward's damage hook reads its own state while a spell's code is running
TEST(hooks_run_as_their_owner)
{
  Lenient(true);
  GrantFeature(Need('F', "Arcane Ward"));
  void *prev = SetCurrentEntity(Need('S', "Fireball"));
  EvalCode("5 \"Fire\" ^Damage");
  SetCurrentEntity(prev);
}

TEST(arcane_ward_on_abjuration_cast)
{
  Lenient(true);
  GrantFeature(Need('F', "Spellcasting"));
  GrantFeature(Need('F', "Arcane Ward"));
  LearnSpell(Need('S', "Shield")->id);
  Answer(0);  // the slot menu: level 1
  Answer(1);  // cast it though it isn't prepared
  EvalCode("\"Shield\" ^Cast");
}

// Enlarge's onremove ends Concentration, whose cleanup removes Enlarge again
TEST(remove_enlarge)
{
  Lenient(true);
  Answer(1);  // cast it though it isn't prepared
  Answer(1);  // on yourself
  Answer(0);  // Enlarge
  EvalCode("\"Enlarge/Reduce\" 2 ^ExpendCast");
  CHECK(NumActiveEffects() > 0);
  for (u32 i = 0; i < NumActiveEffects(); i++) {
    if (ActiveEffectAt(i)->def->id == HashStr("Enlarge")) {
      RemoveEffectAt(i);
      break;
    }
  }
  CheckNoEffects();
}

// Contact Backlash's onremove removes the Incapacitated it carries
TEST(onremove_removes_others)
{
  Lenient(true);
  AddEffect(Need('E', "Contact Backlash")->id, 0);
  CHECK(NumActiveEffects() >= 1);
  RemoveEffectNamed(Need('E', "Contact Backlash")->id);
  CheckNoEffects();
}

// removing an effect removes its dependents, and theirs
TEST(cascade)
{
  Lenient(true);
  AddEffect(Need('E', "Petrified")->id, 0);
  CHECK(ActiveEffectNamed(HashStr("Incapacitated"), 0) || NumActiveEffects() > 1);
  RemoveEffectNamed(Need('E', "Petrified")->id);
  CheckNoEffects();
}

// a menu of nothing answers -1 (dismissed) instead of asserting
TEST(empty_menu)
{
  CHECK_EQ(EvalCode("{} ^Menu"), -1);
}

#include "hooks.h"
#include "traps.h"

// ^Self is the running instance's id
TEST(self_is_the_running_instance)
{
  Lenient(true);
  Card *lucky = FindCard('F', HashStr("Lucky"));
  CHECK(lucky);
  GrantFeature(lucky);
  Feature **g = GrantedFeatures();
  Feature *feat = g[VecCount(g) - 1];
  void *prev = SetCurrentEntity(feat);
  CHECK_EQ(EvalCode("^Self"), feat->id);
  SetCurrentEntity(prev);
  CHECK_EQ(EvalCode("^Self"), 0);
}

// callbacks fire in their owners' instance-id order, not registration order
TEST(hooks_fire_in_instance_order)
{
  Lenient(true);
  GrantFeature(FindCard('F', HashStr("Lucky")));
  GrantFeature(FindCard('F', HashStr("Tough")));
  Feature **g = GrantedFeatures();
  Feature *first = g[VecCount(g) - 2], *second = g[VecCount(g) - 1];
  CHECK(first->id < second->id);
  // each appends its digit to Gold: registered second-first
  RegisterOwnedHook("test.order", "Gold 10 * 2 + \"Gold\" ^SetStat", second);
  RegisterOwnedHook("test.order", "Gold 10 * 1 + \"Gold\" ^SetStat", first);
  UpdateStat(GetStat("Gold"), 0);
  FireHook("test.order");
  CHECK_EQ(StatOf("Gold"), 12);
}
