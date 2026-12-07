#include "harness.h"
#include "card.h"
#include "cast.h"
#include "effect.h"
#include "feature.h"
#include "instance.h"
#include "item.h"
#include "combat.h"
#include "roll.h"
#include "spells.h"
#include "stats.h"
#include "views.h"
#include <stdio.h>

/*
The cast pipeline and the spellbook (support/model.md "Spellcasting"). A
cast's method menu lists the built-in slot rows (each level you have slots
of, dimmed when spent), then Ritual, then the cards' cast.methods offers.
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
  CHECK(Transcript("Magic Missile: 1d4+1 1d4+1 1d4+1 1d4+1 |"));
}

// Ritual Adept offers an unprepared ritual from the book; it spends no slot
TEST(ritual_cast_spends_no_slot)
{
  Lenient(true);
  Slots(2, 0, 0);
  GrantFeature(Need('F', "Ritual Adept"));
  LearnSpell(HashStr("Detect Magic"), 0);
  Answer(1);  // after Level 1: Ritual
  CHECK_EQ(EvalCode("\"Detect Magic\" ^Cast"), 1);
  CHECK_EQ(StatOf("L1SlotsUsed"), 0);
  CHECK(ConcentratingOn() == HashStr("Detect Magic"));
}

// a second concentration spell confirms, then its Concentration replaces the
// first, taking the first spell's effects with it
TEST(second_concentration_replaces_the_first)
{
  Answer(1);  // Bless: cast without a Holy Symbol
  Answer(0);  // you're one of the targets (Yes)
  EvalCode("\"Bless\" 1 ^CastAt");
  CHECK_EQ(EffectCount(HashStr("Bless")), 1);
  Answer(1);  // breaks concentration on Bless
  Answer(0);  // Fly: you're one of them (Yes)
  EvalCode("\"Fly\" 3 ^CastAt");
  CHECK(Transcript("Breaks concentration on Bless"));
  CHECK(ConcentratingOn() == HashStr("Fly"));
  CHECK_EQ(EffectCount(HashStr("Bless")), 0);
}

// declining the replacement cancels the cast and spends nothing
TEST(declining_the_concentration_confirm_cancels)
{
  Slots(0, 0, 1);
  Answer(1); Answer(0);
  EvalCode("\"Bless\" 1 ^CastAt");
  Answer(0);  // keep Bless
  CHECK_EQ(EvalCode("\"Fly\" ^Cast"), -1);
  CHECK_EQ(StatOf("L3SlotsUsed"), 0);
  CHECK(ConcentratingOn() == HashStr("Bless"));
}

// removing the spell's effect by hand ends its Concentration
TEST(removing_a_concentration_child_ends_it)
{
  Answer(1); Answer(0);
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

// pay now, resolve later (Contingency, Glyph of Warding): ^Prepay spends the
// slot and casts nothing; ^Resolve casts at the stored level
TEST(prepay_then_resolve)
{
  Lenient(true);
  Slots(2, 0, 0);
  LearnSpell(HashStr("Magic Missile"), 0);
  Answer(1);  // cast it though it isn't prepared (one slot level: no menu)
  CHECK_EQ(EvalCode("\"Magic Missile\" 5 ^Prepay"), 1);
  CHECK_EQ(StatOf("L1SlotsUsed"), 1);
  CHECK(!Transcript("Magic Missile: 1d4+1"));
  EvalCode("\"Magic Missile\" 1 ^Resolve");
  CHECK(Transcript("Magic Missile: 1d4+1 1d4+1 1d4+1 |"));
  CHECK_EQ(StatOf("L1SlotsUsed"), 1);
}

// a stored spell resolved with the NoConcentration mark (a glyph's) takes
// no Concentration
TEST(resolve_without_concentration)
{
  Answer(1);  // Fly on yourself
  EvalCode("{} [ \"NoConcentration\" ^SetApplied \"Fly\" 3 ^Resolve ] ^WithContext");
  CHECK(ConcentratingOn() == 0);
  CHECK_EQ(EffectCount(HashStr("Fly")), 1);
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

// a spell learned with no ability casts with the class's (model.md
// "Spellcasting ability"); one learned with an ability, with that
TEST(cast_ability_defaults_to_the_class)
{
  Lenient(true);
  LoadTestCard("context-probe");
  UpdateStat(GetStat("SpellAbility"), (i32)HashStr("INT"));
  EvalCode("\"Ability Probe\" 0 ^CastAt _");
  CHECK_EQ(StatOf("Gold"), (i32)HashStr("INT"));
  LearnSpell(HashStr("Ability Probe"), HashStr("CHA"));
  EvalCode("\"Ability Probe\" 0 ^CastAt _");
  CHECK_EQ(StatOf("Gold"), (i32)HashStr("CHA"));
}

// a priced material (model.md "Spellcasting", the gate): missing, one confirm
// for every part; consumed, a menu of the qualifying items (their own
// prices), and the pick goes once the cast is paid
TEST(material_gate_checks_and_consumes)
{
  Lenient(true);
  Answer(0);  // Don't Cast
  CHECK_EQ(EvalCode("\"Revivify\" 3 ^CastAt"), -1);
  CHECK(Transcript("No Diamond worth 300+ GP (consumed)"));
  AddItem(HashStr("Diamond"), 1, HashStr("50 GP"));  // too cheap
  u32 big = AddItem(HashStr("Diamond"), 1, HashStr("300 GP"));
  Answer(0);  // the 300 GP Diamond (the 50 GP one doesn't qualify)
  CHECK_EQ(EvalCode("\"Revivify\" 3 ^CastAt"), 3);
  CHECK(Transcript("menu: Diamond worth 300+ GP (consumed): [Diamond (300 GP)] [Skip]"));
  CHECK(!ItemById(big));
  CHECK_EQ(EvalCode("\"Diamond\" ^HasItem"), 1);
}

// parts separated by commas each need their own item; "or" gives a part
// alternatives; an unpriced material isn't checked
TEST(material_parts_and_alternatives)
{
  Lenient(true);
  LoadTestCard("materials");
  AddItem(HashStr("Diamond"), 1, HashStr("1,000 GP"));
  Answer(0);  // Don't Cast: the second part has no item left
  CHECK_EQ(EvalCode("\"Two Gems\" 1 ^CastAt"), -1);
  CHECK(Transcript("No Diamond or Ruby worth 1000+ GP"));
  AddItem(HashStr("Diamond"), 1, HashStr("1,000 GP"));
  CHECK_EQ(EvalCode("\"Two Gems\" 1 ^CastAt"), 1);  // carried, not consumed: no prompt
}

// a 1-minute concentration spell ends after 10 of your turns in combat
// (Bless), and End Combat doesn't end it
TEST(one_minute_is_ten_turns)
{
  Lenient(true);
  AddItem(HashStr("Amulet"), 1, 0);  // a Holy Symbol: no material confirm
  Answer(0);  // you're one of the targets (Yes)
  EvalCode("\"Bless\" 1 ^CastAt");
  CHECK(ConcentratingOn() == HashStr("Bless"));
  BeginCombat();
  for (u32 t = 0; t < 9; t++) { StartTurnIfFresh(); EndTurn(); }
  CHECK(ConcentratingOn() == HashStr("Bless"));
  StartTurnIfFresh();
  CHECK(ConcentratingOn() == 0);
  CHECK_EQ(EffectCount(HashStr("Bless")), 0);
  EndCombat();
}

// a readied spell (Readied Action): cast now, paying its slot, held with
// Concentration; React's entry resolves it, ending the hold
TEST(readied_spell_pays_now_and_resolves_on_react)
{
  Lenient(true);
  Slots(4, 3, 2);
  LearnSpell(HashStr("Fireball"), 0);
  PrepareSpell(HashStr("Fireball"));
  Effect *ready = AddEffect(HashStr("Readied Action"), 0, 0);
  Answer(1);  // A spell
  Answer(1);  // Fireball, the only castable Action spell
  Answer(2);  // Level 3
  CHECK(RunEffectUse(ready));
  CHECK_EQ(StatOf("L3SlotsUsed"), 1);
  CHECK(!Transcript("DEX save"));
  CHECK_EQ(EffectCount(HashStr("Concentration")), 1);
  CHECK(Named("Concentration")->variant == HashStr("Fireball"));
  BeginCombat();
  CombatList l;
  BuildCombatList(&l, LIST_REACT, 0);
  CHECK(StrEq(l.items[0].label, "Fireball"));
  CHECK(!l.items[0].disabled);
  CHECK(PickCombatList(&l, 0, false));
  FreeCombatList(&l);
  CHECK(Transcript("DEX save"));
  CHECK_EQ(EffectCount(HashStr("Readied Action")), 0);
  CHECK_EQ(EffectCount(HashStr("Concentration")), 0);
  CHECK_EQ(StatOf("L3SlotsUsed"), 1);
  EndCombat();
}

// spells.show and spells.hide each list spells, every card's together
TEST(shown_and_hidden_spells)
{
  Lenient(true);
  u32 *none = HookSpells("spells.show");
  CHECK_EQ(VecCount(none), 0);
  LoadTestCard("save-probe");
  GrantFeature(FindCard('F', HashStr("Save Probe")));
  LearnSpell(HashStr("Alarm"), 0);
  LearnSpell(HashStr("Magic Missile"), 0);
  u32 *show = HookSpells("spells.show");  // the known rituals
  CHECK_EQ(VecCount(show), 1);
  CHECK_EQ(show[0], HashStr("Alarm"));
  u32 *hide = HookSpells("spells.hide");
  CHECK_EQ(VecCount(hide), 1);
  CHECK_EQ(hide[0], HashStr("Alarm"));
  FreeVec(show);
  FreeVec(hide);
}
