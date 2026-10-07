#include "harness.h"
#include "card.h"
#include "cast.h"
#include "effect.h"
#include "feature.h"
#include "instance.h"
#include "roll.h"
#include "spells.h"
#include "stats.h"
#include <stdio.h>

/*
The cast pipeline and the spellbook (support/model.md "Spellcasting"). A
cast's method menu lists the built-in slot rows (Level 1 to Level 9, dimmed
when empty), then Ritual, then the cards' cast.methods offers.
*/

static Card *Need(u8 kind, char *name)
{
  Card *card = FindCard(kind, HashStr(name));
  if (!card) Fail(__FILE__, __LINE__, "no %c card %s", kind, name);
  return card;
}

static void Slots(i32 l1, i32 l2, i32 l3)
{
  UpdateStat(GetStat("L1Slots"), l1);
  UpdateStat(GetStat("L2Slots"), l2);
  UpdateStat(GetStat("L3Slots"), l3);
}

static Effect *Named(char *name)
{
  for (u32 i = 0; i < NumActiveEffects(); i++) {
    if (ActiveEffectAt(i)->def->id == HashStr(name)) return ActiveEffectAt(i);
  }
  Fail(__FILE__, __LINE__, "no %s effect", name);
  return 0;
}

TEST(upcast_from_the_slot_menu)
{
  Lenient(true);
  Slots(2, 1, 0);
  Answer(1);  // Level 2
  Answer(1);  // cast it though it isn't prepared
  CHECK_EQ(EvalCode("\"Magic Missile\" ^Cast"), 2);
  CHECK_EQ(StatOf("L2SlotsUsed"), 1);
  CHECK_EQ(StatOf("L1SlotsUsed"), 0);
  CHECK(Transcript("Magic Missile: 4d4+4"));
}

// Ritual Adept offers an unprepared ritual from the book; it spends no slot
TEST(ritual_cast_spends_no_slot)
{
  Lenient(true);
  Slots(2, 0, 0);
  GrantFeature(Need('F', "Ritual Adept"));
  LearnSpell(HashStr("Detect Magic"), 0);
  Answer(9);  // after Level 1…9: Ritual
  CHECK_EQ(EvalCode("\"Detect Magic\" ^Cast"), 1);
  CHECK_EQ(StatOf("L1SlotsUsed"), 0);
  CHECK(ConcentratingOn() == HashStr("Detect Magic"));
}

// a second concentration spell confirms, then its Concentration replaces the
// first, taking the first spell's effects with it
TEST(second_concentration_replaces_the_first)
{
  Answer(1);  // Bless: the Holy Symbol
  Answer(1);  // you're one of the targets
  EvalCode("\"Bless\" 1 ^CastAt");
  CHECK_EQ(EffectCount(HashStr("Bless")), 1);
  Answer(1);  // breaks concentration on Bless
  Answer(1);  // Fly on yourself
  EvalCode("\"Fly\" 3 ^CastAt");
  CHECK(Transcript("Breaks concentration on Bless"));
  CHECK(ConcentratingOn() == HashStr("Fly"));
  CHECK_EQ(EffectCount(HashStr("Bless")), 0);
}

// declining the replacement cancels the cast and spends nothing
TEST(declining_the_concentration_confirm_cancels)
{
  Slots(0, 0, 1);
  Answer(1); Answer(1);
  EvalCode("\"Bless\" 1 ^CastAt");
  Answer(0);  // Level 3
  Answer(0);  // keep Bless
  CHECK_EQ(EvalCode("\"Fly\" ^Cast"), -1);
  CHECK_EQ(StatOf("L3SlotsUsed"), 0);
  CHECK(ConcentratingOn() == HashStr("Bless"));
}

// removing the spell's effect by hand ends its Concentration
TEST(removing_a_concentration_child_ends_it)
{
  Answer(1); Answer(1);
  EvalCode("\"Bless\" 1 ^CastAt");
  RemoveEffectByHand(Named("Bless"));
  CHECK(ConcentratingOn() == 0);
}

// the effect replays the cast it captured: its later damage is the spell's,
// at the cast level
TEST(cloudkill_replays_its_cast)
{
  Lenient(true);
  EvalCode("\"Cloudkill\" 6 ^CastAt");
  CHECK(Transcript("Cloudkill: 6d8"));
  RunEffectUse(Named("Cloudkill"));
  CHECK(Transcript("alert: CON save DC"));
  CHECK(!Transcript("Cloudkill: 5d8"));  // outside the replay it would be 5
}

TEST(contingency_pays_now_and_resolves_later)
{
  Slots(2, 0, 0);
  LearnSpell(HashStr("Shield"), 0);
  Answer(1);  // the statuette
  Answer(0);  // store Shield
  Answer(0);  // Level 1
  Answer(1);  // cast it though it isn't prepared
  EvalCode("\"Contingency\" 6 ^CastAt");
  CHECK_EQ(StatOf("L1SlotsUsed"), 1);
  CHECK_EQ(EffectCount(HashStr("Shield")), 0);
  RunEffectUse(Named("Contingency"));
  CHECK_EQ(EffectCount(HashStr("Shield")), 1);
  CHECK_EQ(EffectCount(HashStr("Contingency")), 0);
}

TEST(glyph_resolves_without_concentration)
{
  Slots(0, 0, 1);
  LearnSpell(HashStr("Fly"), 0);
  Answer(1);  // the diamond
  Answer(1);  // Spell Glyph
  Answer(0);  // store Fly
  Answer(1);  // cast it though it isn't prepared
  EvalCode("\"Glyph of Warding\" 3 ^CastAt");
  CHECK_EQ(StatOf("L3SlotsUsed"), 1);
  Answer(1);  // Fly on yourself
  RunEffectUse(Named("Glyph of Warding"));
  CHECK(ConcentratingOn() == 0);
  CHECK_EQ(EffectCount(HashStr("Glyph of Warding")), 0);
}

// Searing Smite, offered on a melee damage roll, adds its dice to that roll
TEST(smite_on_a_damage_roll)
{
  Lenient(true);
  GrantFeature(Need('F', "Spellcasting"));
  Lenient(false);
  Slots(2, 0, 0);
  LearnSpell(HashStr("Searing Smite"), 0);
  PrepareSpell(HashStr("Searing Smite"));
  CHECK(SpellPrepared(HashStr("Searing Smite")));
  Answer(0);  // attack: Roll
  Answer(1);  // Hit
  Answer(0);  // damage: Searing Smite
  Answer(0);  // Level 1
  Answer(1);  // Roll
  Answer(1);  // OK
  RunAttack("Dagger", 5, 1, 4, 3, HashStr("Piercing"), HashStr("weapon"), HashStr("melee"));
  CHECK(Transcript("Dagger: 1d4+3 1d6 |"));
  CHECK_EQ(StatOf("L1SlotsUsed"), 1);
}

// a spell learned with its own ability uses it for the spell stats
TEST(spell_ability_inside_its_cast)
{
  Lenient(true);
  UpdateStat(GetStat("INT"), 10);
  UpdateStat(GetStat("WIS"), 18);
  LearnSpell(HashStr("Fireball"), HashStr("WIS"));
  i32 base = StatOf("SpellSaveDC");
  EvalCode("\"Fireball\" 3 ^CastAt");
  char text[48];
  snprintf(text, sizeof text, "DEX save DC %d", base + 4);
  CHECK(Transcript(text));
  CHECK_EQ(StatOf("SpellSaveDC"), base);
}

TEST(cant_speak_gates_a_verbal_spell)
{
  AddEffect(HashStr("Can't Speak"), 0, 0);
  Answer(0);  // don't cast
  CHECK_EQ(EvalCode("\"Fireball\" 3 ^CastAt"), -1);
  CHECK(Transcript("Verbal component"));
}

TEST(cant_move_stops_speed)
{
  AddEffect(HashStr("Grappled"), 0, 0);
  CHECK_EQ(StatOf("Speed"), 0);
  RemoveEffectNamed(HashStr("Grappled"));
  CHECK(StatOf("Speed") > 0);
}

TEST(contains)
{
  CHECK_EQ(EvalCode("2 {1 2 3} ^Contains"), 1);
  CHECK_EQ(EvalCode("4 {1 2 3} ^Contains"), 0);
}
