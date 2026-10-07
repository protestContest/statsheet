#include "harness.h"
#include "card.h"
#include "cast.h"
#include "combat.h"
#include "effect.h"
#include "feature.h"
#include "hooks.h"
#include "instance.h"
#include "stats.h"

/*
Combat mode and turns (model.md "Combat"): a fresh turn clears the used
stats, refills `turn` pools and fires turn.start; casts spend their casting
time; End Combat fires combat.end; the generic Spell row expires by its
spell's duration.
*/

static Feature *GrantNamed(char *name)
{
  GrantFeature(FindCard('F', HashStr(name)));
  return FeatureAt(NumFeatures() - 1);
}

static i32 EvalAs(Instance *inst, char *code)
{
  void *prev = SetCurrentEntity(inst);
  i32 v = EvalCode(code);
  SetCurrentEntity(prev);
  return v;
}

// Shield ends at the start of your next turn, which also clears the reaction
TEST(shield_ends_at_your_next_turn)
{
  Lenient(true);
  BeginCombat();
  StartTurnIfFresh();
  i32 ac = StatOf("AC");
  EvalCode("\"Shield\" 1 ^CastAt");
  CHECK_EQ(StatOf("AC"), ac + 5);
  CHECK_EQ(StatOf("ReactionUsed"), 1);
  EndTurn();
  StartTurnIfFresh();
  CHECK_EQ(StatOf("AC"), ac);
  CHECK_EQ(StatOf("ReactionUsed"), 0);
  EndCombat();
}

// a Bonus Action spell uses up the Bonus Action; a second warns
TEST(bonus_action_spell_spends_it)
{
  Lenient(true);
  BeginCombat();
  StartTurnIfFresh();
  EvalCode("\"Misty Step\" 2 ^CastAt");
  CHECK_EQ(StatOf("BonusActionUsed"), 1);
  EvalCode("\"Misty Step\" 2 ^CastAt");
  CHECK(Transcript("already used your Bonus Action"));
  EndCombat();
  CHECK_EQ(StatOf("BonusActionUsed"), 1);  // out of combat nothing changes
}

TEST(turn_pools_refill_each_turn)
{
  Lenient(true);  // the Initiative roll
  LoadTestCard("turn-pool");
  Feature *f = GrantNamed("Turn Pool");
  BeginCombat();
  StartTurnIfFresh();
  EvalAs(f, "1 \"used\" ^Spend _");
  CHECK_EQ(EvalAs(f, "\"used\" ^Remaining"), 0);
  EndTurn();
  StartTurnIfFresh();
  CHECK_EQ(EvalAs(f, "\"used\" ^Remaining"), 1);
  EndCombat();
}

TEST(combat_context_field)
{
  Lenient(true);
  CHECK_EQ(EvalCode("\"Combat\" ^Context"), 0);
  BeginCombat();
  CHECK_EQ(EvalCode("\"Combat\" ^Context"), 1);
  EndCombat();
  CHECK_EQ(EvalCode("\"Combat\" ^Context"), 0);
}

// the generic row of an 8-hour spell goes at the long rest's end, not a short rest's
TEST(spell_row_expires_by_duration)
{
  Lenient(true);
  EvalCode("\"Alarm\" 1 ^CastAt");
  CHECK_EQ(EffectCount(HashStr("Spell")), 1);
  FireHook("shortrest.end");
  CHECK_EQ(EffectCount(HashStr("Spell")), 1);
  FireHook("longrest.end");
  CHECK_EQ(EffectCount(HashStr("Spell")), 0);
}
