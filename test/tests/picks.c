#include "harness.h"
#include "card.h"
#include "feature.h"
#include "instance.h"
#include "stats.h"
#include "spells.h"
#include "views.h"

/*
Choices (support/model.md "Choices and variants"): ^Choose and
^AbilityBumps return picks, ^ApplyStats / ^RevertStats apply them, and a
setup row stores them in its slots. A `level` list grants one instance per
listed level.
*/

static Card *Need(u8 kind, char *name)
{
  Card *card = FindCard(kind, HashStr(name));
  if (!card) Fail(__FILE__, __LINE__, "no %c card %s", kind, name);
  return card;
}

// the instance granted, not one its onadd granted in turn
static Feature *Grant(char *name)
{
  GrantFeature(Need('F', name));
  for (u32 i = NumFeatures(); i-- > 0; ) {
    if (FeatureAt(i)->def->id == HashStr(name)) return FeatureAt(i);
  }
  return 0;
}

static u32 Instances(char *name)
{
  u32 n = 0;
  for (u32 i = 0; i < NumFeatures(); i++) n += FeatureAt(i)->def->id == HashStr(name);
  return n;
}

static bool HasVariant(char *name, char *variant)
{
  for (u32 i = 0; i < NumFeatures(); i++) {
    Feature *f = FeatureAt(i);
    if (f->def->id == HashStr(name) && f->variant == HashStr(variant)) return true;
  }
  return false;
}

// Done returns the checked values
TEST(choose_returns_the_checked_values)
{
  Answer(5);  // One and Three
  i32 v = EvalCode("\"Pick\" {{1 \"One\"} {2 \"Two\"} {3 \"Three\"}} 2 0 ^Choose"
      " : # 10 * \\ 1 @ +");
  CHECK_EQ(v, 23);
}

TEST(choose_cancel_returns_current)
{
  Answer(-1);
  PrintTranscript();
  CHECK_EQ(EvalCode("\"Pick\" {{1 \"One\"} {2 \"Two\"}} 1 {2} ^Choose 0 @"), 2);
}

TEST(ability_bumps_go_on_the_base)
{
  UpdateStat(GetStat("INTBase"), 15);
  UpdateStat(GetStat("WISBase"), 12);
  Answer(2); Answer(1); Answer(0);
  EvalCode("{\"INT\" \"WIS\" \"CHA\"} 3 2 20 0 ^AbilityBumps ^ApplyStats");
  CHECK_EQ(StatOf("INTBase"), 17);
  CHECK_EQ(StatOf("INT"), 17);
  CHECK_EQ(StatOf("WIS"), 13);
}

// the background's row reverts the old bumps before applying the new, and
// revoking the background takes back the bumps and its proficiencies
TEST(background_row_repicks_and_revokes)
{
  Lenient(true);  // the checklist closes on its default (Done)
  UpdateStat(GetStat("INTBase"), 15);
  UpdateStat(GetStat("WISBase"), 12);
  UpdateStat(GetStat("CHABase"), 10);
  Feature *acolyte = Grant("Acolyte");
  CHECK_EQ(StatOf("InsightProf"), 1);
  Answer(0);                     // Ability Scores
  Answer(2); Answer(1); Answer(0);
  RunFeatureSetup(acolyte, "Acolyte");
  CHECK_EQ(StatOf("INT"), 17);
  CHECK_EQ(StatOf("WIS"), 13);
  Answer(0);
  Answer(0); Answer(1); Answer(2);
  RunFeatureSetup(acolyte, "Acolyte");
  CHECK_EQ(StatOf("INT"), 15);
  CHECK_EQ(StatOf("WIS"), 13);
  CHECK_EQ(StatOf("CHA"), 12);
  RevokeFeature(acolyte->def);
  CHECK_EQ(StatOf("WIS"), 12);
  CHECK_EQ(StatOf("CHA"), 10);
  CHECK_EQ(StatOf("InsightProf"), 0);
}

// proficiency counts its sources: losing one keeps the other's
TEST(proficiency_counts_its_sources)
{
  Lenient(true);
  UpdateStat(GetStat("InsightProf"), 0);
  i32 plain = StatOf("Insight");
  Feature *acolyte = Grant("Acolyte");
  EvalCode("{\"InsightProf\" 1} ^ApplyStats");
  CHECK_EQ(StatOf("Insight"), plain + StatOf("PB"));
  RevokeFeature(acolyte->def);
  CHECK_EQ(StatOf("Insight"), plain + StatOf("PB"));
}

TEST(level_list_grants_one_instance_per_level)
{
  UpdateStat(GetStat("Level"), 8);
  UpdateStat(GetStat("Class"), (i32)HashStr("Wizard"));
  RunGrantSweep();
  RunGrantSweep();  // idempotent
  CHECK_EQ(Instances("Feat"), 2);
  CHECK(HasVariant("Feat", "Level 4"));
  CHECK(HasVariant("Feat", "Level 8"));
  CHECK_EQ(Instances("Spellcasting Spells"), 7);
  CHECK_EQ(Instances("Heroic Inspiration"), 1);  // a level and no class: everyone's
}

// each level is an instance, and what it brings has it as its Source, so
// lowering the level takes those back
TEST(lowering_the_level_takes_its_grants)
{
  UpdateStat(GetStat("Level"), 8);
  UpdateStat(GetStat("Class"), (i32)HashStr("Wizard"));
  RunGrantSweep();
  Feature *feat8 = nil;
  for (u32 i = 0; i < NumFeatures(); i++) {
    Feature *f = FeatureAt(i);
    if (f->def->id == HashStr("Feat") && f->variant == HashStr("Level 8")) feat8 = f;
  }
  CHECK(feat8 && LevelInstance(8) && feat8->source == LevelInstance(8)->id);
  UpdateStat(GetStat("Level"), 4);
  RunPendingSweep();
  CHECK(!LevelInstance(5));
  CHECK_EQ(Instances("Feat"), 1);
  CHECK_EQ(Instances("Spellcasting Spells"), 3);
}

// a species' sub-option is a variant picked in a setup row, which applies
// what the lineage brings
TEST(elf_lineage_is_a_variant)
{
  Lenient(true);
  Feature *elf = Grant("Elf");
  i32 speed = StatOf("Speed");
  Answer(0);  // Elven Lineage
  Answer(2);  // Wood Elf
  Answer(0);  // INT for its spells
  RunFeatureSetup(elf, "Elf");
  CHECK(elf->variant == HashStr("Wood Elf"));
  CHECK_EQ(StatOf("Speed"), speed + 5);
  CHECK(SpellPrepared(HashStr("Druidcraft")));
  RevokeFeature(elf->def);
  CHECK_EQ(StatOf("Speed"), speed);
}

// re-picking the subclass replaces its features (model.md: "re-picking
// replaces the subtree in place"): the sweep drops the old subclass's
TEST(subclass_repick_replaces_its_features)
{
  Lenient(true);
  UpdateStat(GetStat("Class"), (i32)HashStr("Wizard"));
  UpdateStat(GetStat("Level"), 3);
  UpdateStat(GetStat("Subclass"), (i32)HashStr("Abjurer"));
  RunGrantSweep();
  CHECK_EQ(Instances("Arcane Ward"), 1);
  CHECK_EQ(Instances("Wizard Subclass"), 1);
  UpdateStat(GetStat("Subclass"), (i32)HashStr("Diviner"));
  RunGrantSweep();
  CHECK_EQ(Instances("Arcane Ward"), 0);
  CHECK_EQ(Instances("Portent"), 1);
  CHECK_EQ(Instances("Wizard Subclass"), 1);
  CHECK_EQ(Instances("Spellcasting"), 1);
}
