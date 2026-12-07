#include "harness.h"
#include "card.h"
#include "effect.h"
#include "feature.h"
#include "hooks.h"
#include "instance.h"
#include "item.h"
#include "roll.h"
#include "stats.h"
#include <stdio.h>

/*
The roll traps (support/card authoring.md §H.8), each run directly as card
code. The builders run the whole roll flow, answered by the harness; the
verbs and readers act on a roll the test opens itself.
*/

static Feature *Grant(char *name)
{
  Card *card = FindCard('F', HashStr(name));
  if (!card) Fail(__FILE__, __LINE__, "no F card %s", name);
  GrantFeature(card);
  return FeatureAt(NumFeatures() - 1);
}

static i32 EvalAs(Instance *inst, char *code)
{
  void *prev = SetCurrentEntity(inst);
  i32 v = EvalCode(code);
  SetCurrentEntity(prev);
  return v;
}

// the transcript shows a d20 roll titled title with modifier mod
static bool ShowsD20(char *title, i32 mod)
{
  char line[64];
  if (mod) snprintf(line, sizeof line, "roll: %s: 1d20%+d |", title, (int)mod);
  else snprintf(line, sizeof line, "roll: %s: 1d20 |", title);
  return Transcript(line);
}

static Roll *Open(char *kind)
{
  return OpenRoll(HashStr(kind), "Test");
}

// builders ---------------------------------------------------------------

TEST(saveroll_pass_fail_dismissed)
{
  Lenient(true);
  RollAs(20);
  CHECK_EQ(EvalCode("\"CON\" 5 \"Poison\" ^SaveRoll"), 1);
  CHECK(ShowsD20("CON Save", StatOf("SaveCON")));
  CHECK(Transcript("| 20 | DC 5"));
  RollAs(1);
  CHECK_EQ(EvalCode("\"CON\" 30 0 ^SaveRoll"), 0);
  Answer(-1);
  CHECK_EQ(EvalCode("\"CON\" 10 0 ^SaveRoll"), -1);
}

// a save always ends Pass or Fail: with no DC nothing is suggested, and the
// player presses what the DM rules
TEST(saveroll_without_dc_asks)
{
  Lenient(true);
  RollAs(7);
  Answer(0);  // Roll
  Answer(1);  // Pass
  CHECK_EQ(EvalCode("\"DEX\" 0 0 ^SaveRoll"), 1);
  CHECK(Transcript("DEX Save buttons: [Fail] [Pass]"));
  RollAs(20);
  Answer(0);
  Answer(0);  // Fail
  CHECK_EQ(EvalCode("\"DEX\" 0 0 ^SaveRoll"), 0);
}

TEST(checkroll_skill_and_ability)
{
  Lenient(true);
  RollAs(20);
  CHECK_EQ(EvalCode("\"Arcana\" 10 0 ^CheckRoll"), 1);
  CHECK(ShowsD20("Arcana", StatOf("Arcana")));
  RollAs(1);
  CHECK_EQ(EvalCode("\"STR\" 25 0 ^CheckRoll"), 0);
  CHECK(ShowsD20("STR Check", StatOf("ModSTR")));
}

TEST(damageroll_total_and_title)
{
  Lenient(true);
  RollAs(4);
  CHECK_EQ(EvalCode("2 6 3 \"Fire\" ^DamageRoll"), 11);
  CHECK(Transcript("roll: Damage: 2d6+3 | 4 4 |"));
  Answer(-1);
  CHECK_EQ(EvalCode("1 6 0 \"Fire\" ^DamageRoll"), -1);
  // titled by Self's card
  Feature *lucky = Grant("Lucky");
  RollAs(2);
  CHECK_EQ(EvalAs(lucky, "1 8 0 0 ^DamageRoll"), 2);
  CHECK(Transcript("roll: Lucky: 1d8 | 2 |"));
}

TEST(damagerolls_one_roll_a_group_per_record)
{
  Lenient(true);
  RollAs(3);
  CHECK_EQ(EvalCode("{ {1 10 0 \"Cold\"} {2 6 1 \"Bludgeoning\"} } ^DamageRolls"), 10);
  CHECK(Transcript("roll: Damage: 1d10 2d6+1 | 3 3 3 |"));
  Answer(-1);
  CHECK_EQ(EvalCode("{ {1 10 0 \"Cold\"} } ^DamageRolls"), -1);
}

TEST(healroll_heals_you_not_others)
{
  Lenient(true);
  UpdateStat(GetStat("MaxHP"), 20);
  UpdateStat(GetStat("HP"), 5);
  RollAs(4);
  CHECK_EQ(EvalCode("1 8 2 \"You\" ^HealRoll"), 6);
  CHECK(Transcript("roll: Healing: 1d8+2 | 4 |"));
  CHECK_EQ(StatOf("HP"), 11);
  RollAs(4);
  CHECK_EQ(EvalCode("1 8 2 \"Other\" ^HealRoll"), 6);
  CHECK_EQ(StatOf("HP"), 11);
  Answer(-1);
  CHECK_EQ(EvalCode("1 8 2 \"Both\" ^HealRoll"), -1);
  CHECK_EQ(StatOf("HP"), 11);
}

// target 0 asks whether you're one
TEST(healroll_asks_the_target)
{
  Lenient(true);
  UpdateStat(GetStat("MaxHP"), 20);
  UpdateStat(GetStat("HP"), 5);
  Answer(0);  // Yes
  RollAs(3);
  CHECK_EQ(EvalCode("1 4 0 0 ^HealRoll"), 3);
  CHECK(Transcript("Are you a target?"));
  CHECK_EQ(StatOf("HP"), 8);
  Answer(1);  // No
  RollAs(2);
  CHECK_EQ(EvalCode("1 4 0 0 ^HealRoll"), 2);
  CHECK_EQ(StatOf("HP"), 8);
  Answer(-1);
  CHECK_EQ(EvalCode("1 4 0 0 ^HealRoll"), -1);
  CHECK_EQ(StatOf("HP"), 8);
}

/*
A target's save: Fail and Pass, after the cards' save.actions, which run and
leave the question standing. ^SaveNote puts the save on the next damage roll,
with the same offers; the roll after that has neither.
*/
TEST(target_saves)
{
  Lenient(true);
  LoadTestCard("save-probe");
  GrantFeature(FindCard('F', HashStr("Save Probe")));
  Answer(1);  // [Foretell] [Fail] [Pass]
  CHECK_EQ(EvalCode("\"WIS\" 15 ^TargetSave"), 0);
  CHECK(Transcript("Target: WIS save, DC 15"));
  Answer(0);  // Foretell, and asked again
  Answer(2);
  CHECK_EQ(EvalCode("\"WIS\" 15 ^TargetSave"), 1);
  CHECK_EQ(TranscriptCount("Their d20 becomes 14"), 1);
  Answer(-1);
  CHECK_EQ(EvalCode("\"WIS\" 15 ^TargetSave"), -1);

  RollAs(4);
  Answer(0);  // Foretell
  Answer(1);  // Roll
  Answer(1);  // OK
  CHECK_EQ(EvalCode("\"DEX\" 13 ^SaveNote 2 6 0 \"Fire\" ^DamageRoll"), 8);
  CHECK(Transcript("info \"Target: DEX save, DC 13\""));
  CHECK_EQ(TranscriptCount("Their d20 becomes 14"), 2);
  u32 before = TranscriptCount("[Foretell]");
  EvalCode("2 6 0 \"Fire\" ^DamageRoll");
  CHECK_EQ(TranscriptCount("[Foretell]"), before);
}

// "\n" in a card's text is a line break
TEST(card_texts_break_lines)
{
  EvalCode("7 3 \"DC Fail: %d damage\\n\\nDC Pass: %d damage\" ^Alert 0");
  CHECK(Transcript("DC Fail: 7 damage  DC Pass: 3 damage"));  // logged as spaces
}

// generic dice: Bless, a rider on saves and attacks, adds nothing
TEST(rollpool_sums_its_groups)
{
  Lenient(true);
  AddEffect(HashStr("Bless"), 0, 0);
  RollAs(2);
  CHECK_EQ(EvalCode("{ {2 4 1} {1 6 0} } \"Pool\" ^RollPool"), 7);
  CHECK(Transcript("roll: Pool: 2d4+1 1d6 | 2 2 2 |"));
  CHECK(!Transcript("1d4"));
  Answer(-1);
  CHECK_EQ(EvalCode("{ {1 6 0} } \"Pool\" ^RollPool"), -1);
}

// a natural 20 is a crit (2), and the damage roll it opens doubles its dice
TEST(spellattack_crit_rolls_doubled_damage)
{
  Lenient(true);
  RollAs(20);
  CHECK_EQ(EvalCode("\"Fire Bolt\" \"ranged\" 1 10 0 \"Fire\" ^SpellAttack"), 2);
  CHECK(ShowsD20("Fire Bolt", StatOf("SpellAttackMod")));
  CHECK(Transcript("roll: Fire Bolt: 1d10 | 0 0 | Crit"));
}

TEST(spellattack_miss_and_no_damage)
{
  Lenient(true);
  RollAs(1);
  CHECK_EQ(EvalCode("\"Fire Bolt\" \"ranged\" 1 10 0 \"Fire\" ^SpellAttack"), 0);
  RollAs(10);
  CHECK_EQ(EvalCode("\"Grasp\" \"melee\" 0 0 0 0 ^SpellAttack"), 1);
  CHECK(!Transcript("1d10"));
  CHECK(Transcript("roll: Grasp: 1d20"));
  Answer(-1);
  CHECK_EQ(EvalCode("\"Grasp\" \"melee\" 0 0 0 0 ^SpellAttack"), -1);
}

TEST(attack_runs_an_attack_record)
{
  Lenient(true);
  RollAs(10);
  CHECK_EQ(EvalCode("{\"attack\" \"Claw\" \"melee\" 5 {1 6 2 \"Slashing\"}} ^Attack"), 1);
  CHECK(Transcript("roll: Claw: 1d20+5 | 10 |"));
  CHECK(Transcript("roll: Claw: 1d6+2 |"));
  RollAs(1);
  CHECK_EQ(EvalCode("{\"attack\" \"Bite\" \"melee\" 5 {1 6 2 \"Piercing\"}} ^Attack"), 0);
  CHECK(!Transcript("roll: Bite: 1d6"));
}

// a Club has one entry, so it picks itself; the record runs as its attack
TEST(pickattack_returns_a_weapon_record)
{
  Lenient(true);
  CHECK_EQ(EvalCode("0 ^PickAttack"), 0);  // no weapon
  u32 club = AddItem(HashStr("Club"), 1, 0);
  CHECK_EQ(EvalCode("0 ^PickAttack 0 @"), HashStr("weapon"));
  CHECK_EQ(EvalCode("0 ^PickAttack 1 @"), club);
  CHECK_EQ(EvalCode("0 ^PickAttack 2 @"), HashStr("STR"));
  CHECK_EQ(EvalCode("0 ^PickAttack 3 @"), HashStr("melee"));
  CHECK_EQ(EvalCode("0 ^PickAttack 4 @ 1 @"), 4);
  CHECK_EQ(EvalCode("0 ^PickAttack 4 @ 2 @"), HashStr("Bludgeoning"));
  RollAs(10);
  CHECK_EQ(EvalCode("0 ^PickAttack ^Attack"), 1);
  CHECK(Transcript("roll: Club: 1d20"));
  CHECK(Transcript("roll: Club: 1d4"));
}

// a filter offers each weapon it keeps once (its first grip: the Dagger's
// thrown entry isn't offered again); ^WeaponAttack gives one's record
TEST(pickattack_filter_and_weaponattack)
{
  Lenient(true);
  AddItem(HashStr("Club"), 1, 0);
  u32 dagger = AddItem(HashStr("Dagger"), 1, 0);
  char code[96];
  snprintf(code, sizeof code, "[ %u = ] ^PickAttack 1 @", (unsigned)dagger);
  CHECK_EQ(EvalCode(code), dagger);  // the only one kept: no menu
  CHECK(!Transcript("[Dagger (thrown)]"));
  snprintf(code, sizeof code, "%u ^WeaponAttack 3 @", (unsigned)dagger);
  CHECK_EQ(EvalCode(code), HashStr("melee"));
  CHECK_EQ(EvalCode("0 ^WeaponAttack"), 0);
}

// verbs ------------------------------------------------------------------

// a flat modifier (num 0) and subtracted dice (negative num) too
TEST(adddice_adds_an_unrolled_group)
{
  Roll *roll = Open("Damage");
  EvalCode("2 6 1 \"Fire\" ^AddDice");
  CHECK_EQ(VecCount(roll->groups), 1);
  CHECK_EQ(roll->groups[0].die, 6);
  CHECK_EQ(roll->groups[0].mod, 1);
  CHECK_EQ(roll->groups[0].type, HashStr("Fire"));
  CHECK_EQ(VecCount(roll->dice), 2);
  CHECK_EQ(roll->dice[0].value, 0);
  CHECK_EQ(roll->dice[1].value, 0);
  EvalCode("0 0 2 0 ^AddDice  0 1 - 4 0 0 ^AddDice");
  CHECK_EQ(VecCount(roll->dice), 3);
  EvalCode("0 3 ^SetDie  1 3 ^SetDie  2 4 ^SetDie");
  CHECK_EQ(EvalCode("^RollValue"), 3 + 3 + 1 + 2 - 4);
  CloseRoll(roll);
}

// values are clamped to the die
TEST(setdie_sets_a_value)
{
  Roll *roll = Open("Damage");
  EvalCode("1 6 0 0 ^AddDice  0 4 ^SetDie");
  CHECK_EQ(EvalCode("0 \"value\" ^DieInfo"), 4);
  EvalCode("0 9 ^SetDie");
  CHECK_EQ(EvalCode("0 \"value\" ^DieInfo"), 6);
  CloseRoll(roll);
}

TEST(unrolldie_clears_a_die)
{
  Roll *roll = Open("Damage");
  EvalCode("1 6 0 0 ^AddDice  ^RollDice");
  CHECK_EQ(EvalCode("0 \"fresh\" ^DieInfo"), 1);
  EvalCode("0 ^UnrollDie");
  CHECK_EQ(EvalCode("0 \"value\" ^DieInfo"), 0);
  CHECK_EQ(EvalCode("0 \"fresh\" ^DieInfo"), 0);
  CloseRoll(roll);
}

// Advantage or Disadvantage alone adds a test d20 (both cancel); Crit
// doubles a damage roll's dice
TEST(setflag_reshapes_the_dice)
{
  Roll *check = Open("Check");
  EvalCode("1 20 0 0 ^AddDice  \"Advantage\" ^SetFlag");
  CHECK_EQ(EvalCode("^TestDice #"), 2);
  CHECK_EQ(EvalCode("\"Advantage\" ^HasFlag"), 1);
  EvalCode("\"Disadvantage\" ^SetFlag");
  CHECK_EQ(EvalCode("^TestDice #"), 1);
  CloseRoll(check);
  Roll *damage = Open("Damage");
  EvalCode("1 8 0 0 ^AddDice  \"Crit\" ^SetFlag");
  CHECK_EQ(EvalCode("^Dice #"), 2);
  CloseRoll(damage);
}

// only unrolled dice roll; they're fresh, the rest aren't
TEST(rolldice_rolls_the_unrolled)
{
  Roll *roll = Open("Damage");
  EvalCode("20 6 0 0 ^AddDice  0 5 ^SetDie  ^RollDice");
  CHECK_EQ(roll->dice[0].value, 5);
  CHECK_EQ(roll->dice[0].fresh, 0);
  for (u32 i = 1; i < VecCount(roll->dice); i++) {
    CHECK(roll->dice[i].value >= 1 && roll->dice[i].value <= 6);
    CHECK_EQ(roll->dice[i].fresh, 1);
  }
  EvalCode("^RollDice");
  CHECK_EQ(EvalCode("1 \"fresh\" ^DieInfo"), 0);
  CloseRoll(roll);
}

// ended before the dialog: the verdict stands and no dice roll
TEST(endroll_closes_with_a_verdict)
{
  Roll *roll = Open("Save");
  roll->judge = JUDGE_DC;
  SetRollField(roll, "DC", 10);
  AddRollGroup(roll, 1, 20, 0, 0);
  EvalCode("0 ^EndRoll");
  CHECK(roll->ended);
  CHECK_EQ(roll->verdict, 0);
  CHECK(RunRoll(roll) >= 0);
  CHECK_EQ(roll->verdict, 0);
  CHECK_EQ(roll->dice[0].value, 0);
  CHECK(!Transcript("buttons"));
  CloseRoll(roll);
}

// none rolled: -1; one rolled: it picks itself; the picker dismissed: -1
TEST(pickdie_picks_a_rolled_die)
{
  Roll *roll = Open("Damage");
  EvalCode("3 6 0 0 ^AddDice");
  CHECK_EQ(EvalCode("0 ^PickDie"), -1);
  EvalCode("1 5 ^SetDie");
  CHECK_EQ(EvalCode("0 ^PickDie"), 1);
  EvalCode("2 5 ^SetDie");
  CHECK_EQ(EvalCode("0 ^PickDie"), -1);
  CHECK(Transcript("view: dismissed"));
  CloseRoll(roll);
}

// a filter leaves one die: it picks itself; none: -1
TEST(pickdie_filter_dims_the_rest)
{
  Roll *roll = Open("Damage");
  EvalCode("3 6 0 0 ^AddDice");
  EvalCode("1 5 ^SetDie");
  EvalCode("2 4 ^SetDie");
  CHECK_EQ(EvalCode("[ \"value\" ^DieInfo 4 = ] ^PickDie"), 2);
  CHECK_EQ(EvalCode("[ _ 0 ] ^PickDie"), -1);
  CloseRoll(roll);
}

// readers ----------------------------------------------------------------

TEST(dice_lists_every_index)
{
  CHECK_EQ(EvalCode("^Dice #"), 0);  // no roll open
  Roll *roll = Open("Check");
  EvalCode("1 20 0 0 ^AddDice  2 6 0 0 ^AddDice");
  CHECK_EQ(EvalCode("^Dice #"), 3);
  CHECK_EQ(EvalCode("^Dice 0 @"), 0);
  CHECK_EQ(EvalCode("^Dice 2 @"), 2);
  CloseRoll(roll);
}

TEST(dieinfo_fields)
{
  Lenient(true);
  Feature *lucky = Grant("Lucky");
  Roll *roll = Open("Save");
  EvalCode("1 20 2 0 ^AddDice");
  EvalAs(lucky, "1 4 0 \"Radiant\" ^AddDice");
  EvalCode("1 3 ^SetDie");
  CHECK_EQ(EvalCode("1 \"value\" ^DieInfo"), 3);
  CHECK_EQ(EvalCode("1 \"size\" ^DieInfo"), 4);
  CHECK_EQ(EvalCode("1 \"fresh\" ^DieInfo"), 0);
  CHECK_EQ(EvalCode("1 \"group\" ^DieInfo"), 1);
  CHECK_EQ(EvalCode("1 \"source\" ^DieInfo"), lucky->id);
  CHECK_EQ(EvalCode("1 \"type\" ^DieInfo"), HashStr("Radiant"));
  CHECK_EQ(EvalCode("1 \"test\" ^DieInfo"), 0);
  CHECK_EQ(EvalCode("0 \"test\" ^DieInfo"), 1);
  CHECK_EQ(EvalCode("0 \"size\" ^DieInfo"), 20);
  CHECK_EQ(EvalCode("0 \"group\" ^DieInfo"), 0);
  CHECK_EQ(EvalCode("0 \"source\" ^DieInfo"), 0);
  CHECK_EQ(EvalCode("0 \"type\" ^DieInfo"), 0);
  CloseRoll(roll);
}

// a rider's d4 isn't a test die; a pool has none
TEST(testdice_lists_the_test_d20s)
{
  Roll *save = Open("Save");
  EvalCode("1 20 0 0 ^AddDice  1 4 0 0 ^AddDice  \"Advantage\" ^SetFlag");
  CHECK_EQ(EvalCode("^Dice #"), 3);
  CHECK_EQ(EvalCode("^TestDice #"), 2);
  CHECK_EQ(EvalCode("^TestDice 1 @"), 1);
  CloseRoll(save);
  Roll *pool = Open("Generic");
  EvalCode("1 20 0 0 ^AddDice");
  CHECK_EQ(EvalCode("^TestDice #"), 0);
  CloseRoll(pool);
}

TEST(hasflag_reads_the_flags)
{
  CHECK_EQ(EvalCode("\"Crit\" ^HasFlag"), 0);  // no roll open
  Roll *roll = Open("Damage");
  CHECK_EQ(EvalCode("\"Crit\" ^HasFlag"), 0);
  roll->flags |= ROLL_CRIT;
  CHECK_EQ(EvalCode("\"Crit\" ^HasFlag"), 1);
  CHECK_EQ(EvalCode("\"Advantage\" ^HasFlag"), 0);
  CloseRoll(roll);
}

// a test keeps the higher d20 with Advantage and adds the rest
TEST(rollvalue_interprets_the_dice)
{
  CHECK_EQ(EvalCode("^RollValue"), 0);  // no roll open
  Roll *roll = Open("Check");
  EvalCode("1 20 3 0 ^AddDice  \"Advantage\" ^SetFlag  0 5 ^SetDie  1 15 ^SetDie");
  EvalCode("1 4 0 0 ^AddDice  2 2 ^SetDie");
  CHECK_EQ(EvalCode("^RollValue"), 15 + 3 + 2);
  CloseRoll(roll);
}

TEST(rand_stays_in_range)
{
  CHECK_EQ(EvalCode("1 ^Rand"), 1);
  bool low = false, high = false;
  for (u32 i = 0; i < 200; i++) {
    i32 v = EvalCode("6 ^Rand");
    CHECK(v >= 1 && v <= 6);
    low = low || v == 1;
    high = high || v == 6;
  }
  CHECK(low && high);
}
