#include "harness.h"
#include "card.h"
#include "cast.h"
#include "damage.h"
#include "effect.h"
#include "feature.h"
#include "hooks.h"
#include "instance.h"
#include "roll.h"
#include "stats.h"

/*
Rules the docs settled from card authors' questions: ending a spell, removing
some instances, a roll a card cancels, pools after onadd, an offer running
its card's Use, temporary HP and unpreventable damage, HP under MaxHP, and
the cast gate's shared effects.
*/

static Effect *Named(char *name)
{
  for (u32 i = 0; i < NumActiveEffects(); i++) {
    if (ActiveEffectAt(i)->def->id == HashStr(name)) return ActiveEffectAt(i);
  }
  Fail(__FILE__, __LINE__, "no %s effect", name);
  return 0;
}

static i32 EvalAs(Instance *inst, char *code)
{
  void *prev = SetCurrentEntity(inst);
  i32 v = EvalCode(code);
  SetCurrentEntity(prev);
  return v;
}

static Feature *GrantNamed(char *name)
{
  GrantFeature(FindCard('F', HashStr(name)));
  return FeatureAt(NumFeatures() - 1);
}

TEST(remove_effect_takes_a_count)
{
  for (u32 i = 0; i < 3; i++) AddEffect(HashStr("Poisoned"), 0, 0);
  EvalCode("1 \"Poisoned\" ^RemoveEffect");
  CHECK_EQ(EffectCount(HashStr("Poisoned")), 2);
  EvalCode("\"Poisoned\" ^HasEffect \"Poisoned\" ^RemoveEffect");
  CHECK_EQ(EffectCount(HashStr("Poisoned")), 0);
}

// a child ends its spell with ^EndSpell; removing itself from code doesn't
TEST(end_spell_from_a_child)
{
  Answer(1); Answer(0);  // Bless: cast without a Holy Symbol, you're a target
  EvalCode("\"Bless\" 1 ^CastAt");
  EvalAs(Named("Bless"), "^RemoveSelf");
  CHECK(ConcentratingOn() == HashStr("Bless"));
  Answer(1); Answer(1); Answer(0);  // and replace the standing Concentration
  EvalCode("\"Bless\" 1 ^CastAt");
  EvalAs(Named("Bless"), "^EndSpell");
  CHECK(ConcentratingOn() == 0);
  CHECK_EQ(EffectCount(HashStr("Bless")), 0);
}

// hand-added, there's no Concentration: the effect ends itself
TEST(end_spell_by_hand_ends_the_effect)
{
  AddEffect(HashStr("Bless"), 0, 0);
  EvalAs(Named("Bless"), "^EndSpell");
  CHECK_EQ(EffectCount(HashStr("Bless")), 0);
}

TEST(prevent_in_roll_before_cancels_the_roll)
{
  LoadTestCard("veto-roll");
  AddEffect(HashStr("Veto Roll"), 0, 0);
  CHECK_EQ(EvalCode("1 6 0 0 ^DamageRoll"), -1);
}

// ^RollNote: rules to read join the info line after the DC, each once
TEST(roll_notes_join_the_info_line)
{
  Lenient(true);
  LoadTestCard("roll-noter");
  AddEffect(HashStr("Roll Noter"), 0, 0);
  CheckRoll(HashStr("Athletics"), 12, 0);
  CHECK(Transcript("info \"DC 12, Topple: DC 13, Push\""));
}

TEST(pools_fill_after_onadd)
{
  LoadTestCard("pool-after-add");
  Feature *f = GrantNamed("Pool After Add");
  CHECK_EQ(EvalAs(f, "\"uses\" ^Remaining"), 3);
}

TEST(use_self_runs_the_cards_use)
{
  LoadTestCard("use-twice");
  Feature *f = GrantNamed("Use Twice");
  EvalAs(f, "^UseSelf _ ^UseSelf _");
  CHECK_EQ(EvalAs(f, "\"uses\" ^GetState"), 2);
}

TEST(unpreventable_damage_skips_temporary_hp)
{
  UpdateStat(GetStat("HP"), 20);
  GainTempHP(5);
  EvalCode("4 0 1 ^Damage");
  CHECK_EQ(StatOf("TmpHP"), 5);
  CHECK_EQ(StatOf("HP"), 16);
}

TEST(hp_follows_max_hp_down)
{
  UpdateStat(GetStat("HP"), StatOf("MaxHP"));
  i32 max = StatOf("MaxHP");
  EvalCode("{\"MaxHPPerLevel\" 1} ^RevertStats");
  CHECK_EQ(StatOf("MaxHP"), max - StatOf("Level"));
  CHECK_EQ(StatOf("HP"), StatOf("MaxHP"));
}

TEST(spend_hit_die)
{
  Lenient(true);
  UpdateStat(GetStat("HitDieType"), 6);
  UpdateStat(GetStat("HP"), 1);
  i32 dice = StatOf("NumHitDie");
  CHECK(EvalCode("^SpendHitDie") >= 0);
  CHECK_EQ(StatOf("NumHitDie"), dice - 1);
  CHECK(Transcript("Hit Die: 1d6"));
}

// one confirm when both are present, and NoVerbal skips Can't Speak's
TEST(cast_gate_reads_cant_cast_first)
{
  Lenient(true);
  AddEffect(HashStr("Can't Speak"), 0, 0);
  AddEffect(HashStr("Can't Cast"), 0, 0);
  Answer(0);
  CHECK_EQ(EvalCode("\"Fireball\" 3 ^CastAt"), -1);
  CHECK(Transcript("Can't cast spells"));
  CHECK(!Transcript("Verbal component"));
}

TEST(no_verbal_mark_skips_cant_speak)
{
  Lenient(true);
  AddEffect(HashStr("Can't Speak"), 0, 0);
  CHECK_EQ(EvalCode("{} [ \"NoVerbal\" ^SetApplied \"Fireball\" 3 ^CastAt ] ^WithContext"), 3);
  CHECK(!Transcript("Verbal component"));
}

// a scroll's own numbers: the cast reads them from its context
TEST(scroll_numbers_from_the_context)
{
  Lenient(true);
  EvalCode("{\"SpellSaveDC\" 13} [ \"Fireball\" 3 ^CastAt _ ] ^WithContext");
  CHECK(Transcript("DEX save DC 13"));
}
