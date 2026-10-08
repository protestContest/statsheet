#include "harness.h"
#include "card.h"
#include "damage.h"
#include "effect.h"
#include "feature.h"
#include "hooks.h"
#include "instance.h"
#include "stats.h"
#include <stdio.h>

/*
Damage and healing to you (support/model.md "Damage and healing").
The death-save screen is a modal view, so the harness dismisses it at once;
the tests read the dying state from the stats.
*/

static Card *Need(u8 kind, char *name)
{
  Card *card = FindCard(kind, HashStr(name));
  if (!card) Fail(__FILE__, __LINE__, "no %c card %s", kind, name);
  return card;
}

static Feature *Grant(char *name)
{
  GrantFeature(Need('F', name));
  return FeatureAt(NumFeatures() - 1);
}

static i32 EvalAs(Instance *inst, char *code)
{
  void *prev = SetCurrentEntity(inst);
  i32 v = EvalCode(code);
  SetCurrentEntity(prev);
  return v;
}

// max HP 20, at full
static void Healthy(void)
{
  UpdateStat(GetStat("MaxHP"), 20);
  UpdateStat(GetStat("HP"), 20);
}

static u32 Count(char *name) { return EffectCount(HashStr(name)); }

TEST(resistance_halves_immunity_zeroes)
{
  Lenient(true);
  Healthy();
  AddEffect(HashStr("Resistance"), HashStr("Fire"), 0);
  TakeDamage(9, HashStr("Fire"), 0);
  CHECK_EQ(StatOf("HP"), 16);  // 9 halved, rounded down
  TakeDamage(4, HashStr("Cold"), 0);
  CHECK_EQ(StatOf("HP"), 12);  // another type: whole
  AddEffect(HashStr("Immunity"), HashStr("Fire"), 0);
  TakeDamage(9, HashStr("Fire"), 0);
  CHECK_EQ(StatOf("HP"), 12);  // Resistance and Immunity together: zero
}

// two Resistances halve once; Vulnerability doubles after the halving
TEST(marks_count_once)
{
  Lenient(true);
  Healthy();
  AddEffect(HashStr("Resistance"), HashStr("Fire"), 0);
  AddEffect(HashStr("Resistance"), 0, 0);  // all damage
  TakeDamage(8, HashStr("Fire"), 0);
  CHECK_EQ(StatOf("HP"), 16);
  AddEffect(HashStr("Vulnerability"), HashStr("Fire"), 0);
  TakeDamage(7, HashStr("Fire"), 0);
  CHECK_EQ(StatOf("HP"), 10);  // 7 / 2 * 2
}

TEST(damage_flags_skip_stages)
{
  Lenient(true);
  Healthy();
  AddEffect(HashStr("Immunity"), HashStr("Necrotic"), 0);
  TakeDamage(5, HashStr("Necrotic"), DAMAGE_IGNORES_RESISTANCE);
  CHECK_EQ(StatOf("HP"), 15);
  Effect *ward = AddEffect(HashStr("Arcane Ward"), 0, 0);
  EvalAs(ward, "10 \"hp\" ^SetState");
  TakeDamage(4, HashStr("Necrotic"), DAMAGE_UNPREVENTABLE);
  CHECK_EQ(StatOf("HP"), 11);
  CHECK_EQ(EvalAs(ward, "\"hp\" ^GetState"), 10);
}

// the ward takes damage before temporary HP, after Resistance
TEST(arcane_ward_absorbs_before_temp_hp)
{
  Lenient(true);
  Healthy();
  Effect *ward = AddEffect(HashStr("Arcane Ward"), 0, 0);  // the ward itself
  EvalAs(ward, "5 \"hp\" ^SetState");
  GainTempHP(4);
  TakeDamage(8, HashStr("Fire"), 0);
  CHECK_EQ(EvalAs(ward, "\"hp\" ^GetState"), 0);
  CHECK_EQ(StatOf("TmpHP"), 1);
  CHECK_EQ(StatOf("HP"), 20);
  AddEffect(HashStr("Resistance"), HashStr("Fire"), 0);
  EvalAs(ward, "5 \"hp\" ^SetState");
  TakeDamage(8, HashStr("Fire"), 0);  // 4 after Resistance
  CHECK_EQ(EvalAs(ward, "\"hp\" ^GetState"), 1);
  CHECK_EQ(StatOf("TmpHP"), 1);
}

TEST(temp_hp_keeps_the_larger)
{
  Healthy();
  GainTempHP(5);
  GainTempHP(3);
  CHECK_EQ(StatOf("TmpHP"), 5);
  GainTempHP(7);
  CHECK_EQ(StatOf("TmpHP"), 7);
  CHECK_EQ(StatOf("HP"), 20);
}

// damage.after: a CON save, DC max(10, half the damage)
TEST(concentration_save_on_damage)
{
  Lenient(true);
  UpdateStat(GetStat("MaxHP"), 40);
  UpdateStat(GetStat("HP"), 40);
  AddEffect(HashStr("Concentration"), HashStr("Bless"), 0);
  CHECK(ConcentratingOn() != 0);
  RollAs(1);
  TakeDamage(30, HashStr("Fire"), 0);
  CHECK(Transcript("CON Save: 1d20") && Transcript("| 1 | DC 15"));
  CHECK(ConcentratingOn() == 0);
}

// dropping to 0 ends Concentration and starts the death saves (the
// death-save screen stands in for Unconscious)
TEST(drop_to_zero_and_heal)
{
  Lenient(true);
  Healthy();
  AddEffect(HashStr("Concentration"), HashStr("Bless"), 0);
  TakeDamage(25, 0, 0);
  CHECK_EQ(StatOf("HP"), 0);
  CHECK_EQ(StatOf("Dying"), 1);
  CHECK(ConcentratingOn() == 0);
  CHECK_EQ(Count("Unconscious"), 0);
  Answer(1);  // a critical hit: two failures
  TakeDamage(3, 0, 0);
  CHECK_EQ(StatOf("DeathFails"), 2);
  Heal(4);
  CHECK_EQ(StatOf("HP"), 4);
  CHECK_EQ(StatOf("Dying"), 0);
  CHECK_EQ(StatOf("DeathFails"), 0);
}

// leftover damage of at least max HP kills outright
TEST(instant_death)
{
  Lenient(true);
  Healthy();
  TakeDamage(40, 0, 0);
  CHECK_EQ(StatOf("DeathFails"), 3);
  CHECK_EQ(StatOf("Dying"), 1);
}

TEST(relentless_endurance)
{
  Lenient(true);
  Healthy();
  Feature *orc = Grant("Orc");
  Answer(0);  // "1 HP", the right button
  TakeDamage(25, 0, 0);
  CHECK_EQ(StatOf("HP"), 1);
  CHECK_EQ(StatOf("Dying"), 0);
  CHECK_EQ(EvalAs(orc, "\"endure\" ^Remaining"), 0);
  TakeDamage(5, 0, 0);  // spent: down
  CHECK_EQ(StatOf("Dying"), 1);
}

TEST(relentless_endurance_not_when_killed_outright)
{
  Lenient(false);
  Healthy();
  Grant("Orc");
  TakeDamage(45, 0, 0);  // no question asked
  CHECK_EQ(StatOf("DeathFails"), 3);
}

TEST(death_saves)
{
  Lenient(true);
  Healthy();
  TakeDamage(20, 0, 0);
  RollAs(1);
  CHECK_EQ(RollDeathSave(), 1);
  CHECK_EQ(StatOf("DeathFails"), 2);
  RollAs(12);
  RollDeathSave();
  CHECK_EQ(StatOf("DeathPasses"), 1);
  CHECK(Transcript("Death Save: 1d20 | 12"));
  RollAs(20);
  RollDeathSave();
  CHECK_EQ(StatOf("HP"), 1);
  CHECK_EQ(StatOf("Dying"), 0);
}

// Durable's Advantage rides the death save
TEST(death_save_riders)
{
  Lenient(true);
  Healthy();
  Grant("Durable");
  TakeDamage(20, 0, 0);
  RollDeathSave();
  CHECK(Transcript("Death Save: 1d20 | 0 0 | Adv"));
}

TEST(heal_caps_at_max)
{
  Healthy();
  GainTempHP(3);
  UpdateStat(GetStat("HP"), 10);
  Heal(50);
  CHECK_EQ(StatOf("HP"), 20);
  CHECK_EQ(StatOf("TmpHP"), 3);
}

// the player confirms what the cards changed, by the card that changed it;
// the changed amount is pre-selected, and Take 14 overrules it
TEST(damage_confirm_lists_the_changes)
{
  Lenient(true);
  Healthy();
  UpdateStat(GetStat("MaxHP"), 40);
  UpdateStat(GetStat("HP"), 40);
  AddEffect(HashStr("Resistance"), HashStr("Fire"), 0);
  TakeDamage(14, HashStr("Fire"), 0);  // the safe answer: Take 7
  CHECK(Transcript("Resistance (Fire): damage halved"));
  CHECK_EQ(StatOf("HP"), 33);
  Answer(1);  // Take 14: "this one is special"
  TakeDamage(14, HashStr("Fire"), 0);
  CHECK_EQ(StatOf("HP"), 19);
  CHECK_EQ(TranscriptCount("damage halved"), 2);
  TakeDamage(5, HashStr("Cold"), 0);  // nothing changed: no confirm
  CHECK_EQ(TranscriptCount("damage halved"), 2);
  CHECK_EQ(StatOf("HP"), 14);
}
