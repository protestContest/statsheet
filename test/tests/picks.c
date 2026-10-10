#include "harness.h"
#include "card.h"
#include "feature.h"
#include "instance.h"
#include "stats.h"
#include "spells.h"
#include "views.h"
#include "save.h"
#include "hooks.h"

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

static bool AtLevel(char *name, i32 level)
{
  for (u32 i = 0; i < NumFeatures(); i++) {
    Feature *f = FeatureAt(i);
    if (f->def->id == HashStr(name) && f->level == level) return true;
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
  CHECK_EQ(ProfOf("Skill", "Insight"), 1);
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
  CHECK_EQ(ProfOf("Skill", "Insight"), 0);
}

// proficiency counts its sources: losing one keeps the other's
TEST(proficiency_counts_its_sources)
{
  Lenient(true);
  i32 plain = StatOf("Insight");
  Feature *acolyte = Grant("Acolyte");
  GiveProf("Skill", "Insight");
  CHECK_EQ(StatOf("Insight"), plain + StatOf("PB"));
  RevokeFeature(acolyte->def);
  CHECK_EQ(StatOf("Insight"), plain + StatOf("PB"));
}

// the class card grants its features; a `levels` list gives one instance
// per level reached, each recording its level, and granting is idempotent
TEST(levels_grant_one_instance_per_level)
{
  UpdateStat(GetStat("Level"), 8);
  GrantCharacter();
  Feature *wizard = Grant("Wizard");
  void *prev = SetCurrentEntity(wizard);
  EvalCode("0 \"Feat\" ^GrantFeature");  // again: nothing new
  SetCurrentEntity(prev);
  CHECK_EQ(Instances("Feat"), 2);
  CHECK(AtLevel("Feat", 4) && AtLevel("Feat", 8));
  CHECK(AtLevel("Scholar", 2));
  CHECK_EQ(Instances("Heroic Inspiration"), 1);  // the Character root's
  CHECK(AtLevel("Heroic Inspiration", 1));
}

static Feature *Held(char *name)
{
  for (u32 i = 0; i < NumFeatures(); i++) {
    if (FeatureAt(i)->def->id == HashStr(name)) return FeatureAt(i);
  }
  return nil;
}

static i32 EvalOn(Feature *f, char *code)
{
  void *prev = SetCurrentEntity(f);
  i32 v = EvalCode(code);
  SetCurrentEntity(prev);
  return v;
}

// lowering the level removes the features granted above it, and the cards
// undo the levels' picks (leveldown)
TEST(lowering_the_level_takes_its_grants)
{
  UpdateStat(GetStat("Level"), 8);
  RunPendingLevelChange();
  Grant("Wizard");
  Feature *casting = Held("Spellcasting");
  EvalOn(casting, "{\"Shield\"} : \"spells6\" ^SetState \"INT\" \\ ^LearnSpells");
  CHECK(SpellKnown(HashStr("Shield")));
  UpdateStat(GetStat("Level"), 4);
  RunPendingLevelChange();
  CHECK_EQ(Instances("Feat"), 1);
  CHECK(!Instances("Memorize Spell"));
  CHECK_EQ(EvalOn(casting, "\"spells6\" ^GetState #"), 0);  // level 6's picks undone
  CHECK(!SpellKnown(HashStr("Shield")));
}

// a level-up: the parents grant the new level's features in levelup.after
TEST(level_up_grants_the_new_level)
{
  Lenient(true);
  UpdateStat(GetStat("Level"), 3);
  Grant("Wizard");
  CHECK(!Instances("Feat"));
  CreateSave("Test");  // a level-up starts from a checkpoint
  CHECK(RunLevelUp());
  CHECK(AtLevel("Feat", 4));
  CHECK(Transcript("New Spells"));  // Spellcasting's row for level 4
}

// played through: a level-up's "New Spells" row learns two spells into that
// level's slot (the card's per-level picks, "Level" ^Context)
TEST(level_up_new_spells_fill_the_levels_slot)
{
  AutoPlay(true);
  UpdateStat(GetStat("Level"), 4);
  RunPendingLevelChange();
  Grant("Wizard");
  CreateSave("Test");
  CHECK(RunLevelUp());
  CHECK_EQ(EvalOn(Held("Spellcasting"), "\"spells5\" ^GetState #"), 2);
}

// a `levels` card with no parent (Add Feature, a scan) gets its new levels
// from the engine
TEST(a_parentless_levels_card_grows)
{
  Lenient(true);
  UpdateStat(GetStat("Level"), 4);
  GrantFeatureFrom(Need('F', "Feat"), 0, 0);
  CHECK_EQ(Instances("Feat"), 1);
  CreateSave("Test");
  for (i32 n = 5; n <= 8; n++) CHECK(RunLevelUp());
  CHECK(AtLevel("Feat", 8));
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
// replaces the subtree in place"): Wizard Subclass revokes the old pick's
TEST(subclass_repick_replaces_its_features)
{
  Lenient(true);
  UpdateStat(GetStat("Level"), 3);
  Grant("Wizard");
  Feature *sub = nil;
  for (u32 i = 0; i < NumFeatures(); i++) {
    if (FeatureAt(i)->def->id == HashStr("Wizard Subclass")) sub = FeatureAt(i);
  }
  CHECK(sub);
  Answer(0); Answer(0);  // the row, then Abjurer
  RunFeatureSetup(sub, "Wizard Subclass");
  CHECK_EQ(Instances("Arcane Ward"), 1);
  CHECK(AtLevel("Abjuration Savant", 3));
  Answer(0); Answer(1);  // the row, then Diviner
  RunFeatureSetup(sub, "Wizard Subclass");
  CHECK_EQ(Instances("Arcane Ward"), 0);
  CHECK_EQ(Instances("Abjuration Savant"), 0);
  CHECK_EQ(Instances("Portent"), 1);
  CHECK_EQ(Instances("Wizard Subclass"), 1);
  CHECK_EQ(Instances("Spellcasting"), 1);
}

// Ritual Caster's extra picks: a levelup.rows row at levels 5, 9, 13, 17,
// only after the level it was taken at
TEST(ritual_caster_picks_grow_with_level)
{
  Lenient(true);
  UpdateStat(GetStat("Level"), 12);
  RunPendingLevelChange();
  Grant("Ritual Caster");
  CreateSave("Test");
  CHECK(RunLevelUp());  // to 13
  CHECK(Transcript("Ritual Caster"));
}

// a held card's levelup.rows join a level checklist under its heading, with
// the checklist's level as "Level" ^Context
TEST(levelup_rows_from_held_cards)
{
  Lenient(true);
  UpdateStat(GetStat("Level"), 3);
  Grant("Wizard");
  LoadTestCard("level-rower");
  Feature *rower = Grant("Level Rower");
  CreateSave("Test");
  CHECK(RunLevelUp());
  CHECK(Transcript("Level Rower"));
  CHECK(Transcript("L4"));  // the row's detail read its level
  CHECK_EQ(TranscriptCount("Bump"), 1);
  RunLevelChecklist(3);  // gained at 3: no row for 3 or before
  CHECK_EQ(TranscriptCount("Bump"), 1);
  void *prev = SetCurrentEntity(rower);
  CHECK_EQ(EvalCode("\"n\" ^GetState"), 0);  // shown, not run
  SetCurrentEntity(prev);
}

// lowering the Level fires leveldown once per level lost, highest first
TEST(leveldown_per_level_lost)
{
  Lenient(true);
  UpdateStat(GetStat("Level"), 1);
  RunPendingLevelChange();
  LoadTestCard("level-rower");
  Feature *rower = Grant("Level Rower");  // at level 1: it stays
  UpdateStat(GetStat("Level"), 5);
  RunPendingLevelChange();
  UpdateStat(GetStat("Level"), 2);
  RunPendingLevelChange();
  void *prev = SetCurrentEntity(rower);
  CHECK_EQ(EvalCode("\"down\" ^GetState"), 3);  // 5, 4, then 3: the last
  SetCurrentEntity(prev);
}

// played through: one "Replace a cantrip" long-rest row swaps a cantrip in
// whichever level's slot holds it, the count unchanged
TEST(long_rest_replaces_a_cantrip)
{
  AutoPlay(true);
  UpdateStat(GetStat("Level"), 4);
  RunPendingLevelChange();
  Grant("Wizard");
  Feature *casting = Held("Spellcasting");
  EvalOn(casting, "{\"Light\" \"Mage Hand\" \"Ray of Frost\"} : \"cantrips1\" ^SetState \"INT\" \\ ^LearnSpells");
  CreateSave("Test");  // a rest ends at a checkpoint
  RunLongRest();
  CHECK(Transcript("Replace a cantrip"));
  CHECK(!Transcript("Replace Light"));  // no second row (the old level-4 card's)
  CHECK(Transcript("New cantrip"));  // the row ran: old, then new
  CHECK_EQ(EvalOn(casting, "\"cantrips1\" ^GetState #"), 3);
  CHECK_EQ(EvalOn(casting, "\"Light\" \"cantrips1\" ^GetState ^Contains"
      " \"Mage Hand\" \"cantrips1\" ^GetState ^Contains +"
      " \"Ray of Frost\" \"cantrips1\" ^GetState ^Contains +"), 2);  // one swapped
}
