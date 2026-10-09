#include "harness.h"
#include "prof.h"
#include "stats.h"
#include <stdio.h>

/*
Proficiencies (model.md "Proficiencies"): rows of a kind, a name and their
grants; ^Prof reads a row or its fixed parent; ^ItemQuery lists item names.
*/

// grants count: two sources of one skill survive losing one; expertise is 2
TEST(prof_grants_count)
{
  u32 rows = NumProfRows();  // the fixture's skills
  EvalCode("\"Skill\" \"Nature\" 1 ^GainProf \"Skill\" \"Nature\" 1 ^GainProf");
  CHECK_EQ(EvalCode("\"Skill\" \"Nature\" ^Prof"), 1);
  EvalCode("\"Skill\" \"Nature\" 1 ^LoseProf");
  CHECK_EQ(EvalCode("\"Skill\" \"Nature\" ^Prof"), 1);
  EvalCode("\"Skill\" \"Nature\" 2 ^GainProf");
  CHECK_EQ(EvalCode("\"Skill\" \"Nature\" ^Prof"), 2);
  EvalCode("\"Skill\" \"Nature\" 2 ^LoseProf");
  EvalCode("\"Skill\" \"Nature\" 1 ^LoseProf");
  CHECK_EQ(EvalCode("\"Skill\" \"Nature\" ^Prof"), 0);
  CHECK_EQ(NumProfRows(), rows);  // an empty row goes
}

// kinds are separate: a Dagger mastery isn't a Dagger proficiency
TEST(prof_kinds_are_separate)
{
  EvalCode("\"Mastery\" \"Dagger\" 1 ^GainProf");
  CHECK_EQ(EvalCode("\"Weapon\" \"Dagger\" ^Prof"), 0);
  CHECK_EQ(EvalCode("\"Mastery\" \"Dagger\" ^Prof"), 1);
}

// the fixed parents: a weapon's category, an armor's type, a tool variant's card
TEST(prof_reads_the_parent)
{
  CHECK_EQ(EvalCode("\"Weapon\" \"Longsword\" ^Prof"), 0);
  EvalCode("\"Weapon\" \"Martial Weapons\" 1 ^GainProf");
  CHECK_EQ(EvalCode("\"Weapon\" \"Longsword\" ^Prof"), 1);
  CHECK_EQ(EvalCode("\"Weapon\" \"Dagger\" ^Prof"), 0);  // simple
  EvalCode("\"Armor\" \"Heavy Armor\" 1 ^GainProf");
  CHECK_EQ(EvalCode("\"Armor\" \"Chain Mail\" ^Prof"), 1);
  EvalCode("\"Tool\" \"Gaming Set\" 1 ^GainProf");
  CHECK_EQ(EvalCode("\"Tool\" \"Dice\" ^Prof"), 1);
  CHECK_EQ(EvalCode("\"Tool\" \"Lute\" ^Prof"), 0);
  // a name with no card has no parent: only its own row
  EvalCode("\"Weapon\" \"Exotic Whip\" 1 ^GainProf");
  CHECK_EQ(EvalCode("\"Weapon\" \"Exotic Whip\" ^Prof"), 1);
}

// a hand edit sets the tier as an offset, so later grants still count
TEST(prof_hand_edit_is_an_offset)
{
  SetProfTier(PROF_SKILL, HashStr("Stealth"), 1);
  CHECK_EQ(EvalCode("\"Skill\" \"Stealth\" ^Prof"), 1);
  EvalCode("\"Skill\" \"Stealth\" 2 ^GainProf");
  CHECK_EQ(EvalCode("\"Skill\" \"Stealth\" ^Prof"), 2);
  SetProfTier(PROF_SKILL, HashStr("Stealth"), 0);
  CHECK_EQ(EvalCode("\"Skill\" \"Stealth\" ^Prof"), 0);
  EvalCode("\"Skill\" \"Stealth\" 2 ^LoseProf");
  CHECK_EQ(EvalCode("\"Skill\" \"Stealth\" ^Prof"), 0);  // clamped
}

// whether a name is among a query's results
static bool Has(char *query, char *name)
{
  char code[160];
  snprintf(code, sizeof code, "\"%s\" %s ^ItemQuery ^Contains", name, query);
  return EvalCode(code) != 0;
}

// ^ItemQuery: names of matching items, a tool's variants in its place
TEST(itemquery_lists_item_names)
{
  char *martial = "{\"type\" \"weapon\" \"category\" \"martial\"}";
  CHECK(Has(martial, "Longsword"));
  CHECK(!Has(martial, "Dagger"));
  CHECK_EQ(EvalCode("{\"parent\" \"Gaming Set\"} ^ItemQuery #"), 4);
  CHECK(Has("{\"parent\" \"Gaming Set\"}", "Dice"));
  char *tools = "{\"type\" \"tool\"}";
  CHECK(Has(tools, "Lute"));
  CHECK(!Has(tools, "Musical Instrument"));
  CHECK(Has(tools, "Thieves' Tools"));
  CHECK(Has("{\"tag\" \"Arcane Focus\"}", "Staff"));
  char *armor = "{\"category\" \"heavy\" \"category\" \"shield\"}";
  CHECK(Has(armor, "Chain Mail"));
  CHECK(Has(armor, "Shield"));
  CHECK(!Has(armor, "Leather Armor"));
  CHECK(Has("{\"mastery\" \"Nick\"}", "Dagger"));
  CHECK(!Has("{\"mastery\" \"Nick\"}", "Longsword"));
}

// the skill and save formulas read the set, and a change recalculates them
TEST(formulas_follow_the_set)
{
  i32 nature = StatOf("Nature"), pb = StatOf("PB");
  GiveProf("Skill", "Nature");
  CHECK_EQ(StatOf("Nature"), nature + pb);
  EvalCode("\"Skill\" \"Nature\" 2 ^GainProf");
  CHECK_EQ(StatOf("Nature"), nature + 2*pb);
  i32 save = StatOf("SaveDEX");
  GiveProf("Save", "DEX");
  CHECK_EQ(StatOf("SaveDEX"), save + pb);
  ClearProfs();
  CHECK_EQ(StatOf("Nature"), nature);
}
