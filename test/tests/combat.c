#include "harness.h"
#include "card.h"
#include "cast.h"
#include "combat.h"
#include "effect.h"
#include "feature.h"
#include "hooks.h"
#include "instance.h"
#include "spells.h"
#include "stats.h"
#include "views.h"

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

static i32 AllSlotsUsed(void)
{
  i32 n = 0;
  char name[] = "L0SlotsUsed";
  for (char l = '1'; l <= '9'; l++) { name[1] = l; n += StatOf(name); }
  return n;
}

// Shield ends at the start of your next turn, which also clears the reaction
TEST(shield_ends_at_your_next_turn)
{
  Lenient(true);
  BeginCombat();
  StartTurnIfFresh();
  i32 ac = StatOf("AC");
  Answer(0);  // a level 1 slot
  Answer(1);  // cast it unprepared
  EvalCode("\"Shield\" ^Cast");
  CHECK_EQ(StatOf("AC"), ac + 5);
  CHECK_EQ(StatOf("ReactionUsed"), 1);
  EndTurn();
  StartTurnIfFresh();
  CHECK_EQ(StatOf("AC"), ac);
  CHECK_EQ(StatOf("ReactionUsed"), 0);
  EndCombat();
}

// a Bonus Action spell uses up the Bonus Action; a second asks first. ^CastAt
// spends no time: its caller pays
TEST(bonus_action_spell_spends_it)
{
  Lenient(true);
  BeginCombat();
  StartTurnIfFresh();
  EvalCode("\"Misty Step\" 2 ^CastAt");
  CHECK_EQ(StatOf("BonusActionUsed"), 0);
  Answer(0);  // a level 2 slot
  Answer(1);  // cast it unprepared
  EvalCode("\"Misty Step\" ^Cast");
  CHECK_EQ(StatOf("BonusActionUsed"), 1);
  i32 used = AllSlotsUsed();
  Answer(0);  // Cancel: nothing is paid
  EvalCode("\"Misty Step\" ^Cast");
  CHECK(Transcript("already used your Bonus Action"));
  CHECK_EQ(AllSlotsUsed(), used);
  Answer(1);  // Perform anyway
  Answer(0);
  Answer(1);  // a second slot this turn
  Answer(1);
  EvalCode("\"Misty Step\" ^Cast");
  CHECK_EQ(AllSlotsUsed(), used + 1);
  EndCombat();
  CHECK_EQ(StatOf("BonusActionUsed"), 0);  // End Combat clears the turn state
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

// the generic row of an 8-hour spell outlasts a short rest (an hour) and
// ends with the long rest's eight
TEST(spell_row_expires_by_duration)
{
  Lenient(true);
  EvalCode("\"Alarm\" 1 ^CastAt");
  CHECK_EQ(EffectCount(HashStr("Spell")), 1);
  PassTime(600);
  CHECK_EQ(EffectCount(HashStr("Spell")), 1);
  PassTime(4800);
  CHECK_EQ(EffectCount(HashStr("Spell")), 0);
}

// one spell slot per turn: a second slot cast on the same turn asks first
TEST(second_slot_in_a_turn_confirms)
{
  Lenient(true);
  LearnSpell(HashStr("Magic Missile"), 0);
  PrepareSpell(HashStr("Magic Missile"));
  BeginCombat();
  StartTurnIfFresh();
  EvalCode("\"Magic Missile\" 1 ^Prepay _");
  CHECK(!Transcript("already spent a spell slot"));
  EvalCode("\"Magic Missile\" 1 ^Prepay _");
  CHECK(Transcript("already spent a spell slot"));
  EndTurn();
  EndCombat();
}

// a spell paid for inside another cast (Contingency's stored spell) is part
// of that cast: the second slot doesn't confirm
TEST(a_nested_pay_is_one_cast)
{
  Lenient(true);
  LoadTestCard("context-probe");
  char *spells[] = {"Nested Probe", "Magic Missile"};
  for (u32 i = 0; i < 2; i++) {
    LearnSpell(HashStr(spells[i]), 0);
    PrepareSpell(HashStr(spells[i]));
  }
  BeginCombat();
  StartTurnIfFresh();
  i32 used = AllSlotsUsed();
  EvalCode("\"Nested Probe\" ^Cast _");
  CHECK_EQ(AllSlotsUsed(), used + 2);
  CHECK(!Transcript("already spent a spell slot"));
  EndTurn();
  EndCombat();
}

// a length of time in rounds; a keyword is 0
TEST(rounds_reads_a_length)
{
  CHECK_EQ(EvalCode("\"7 min\" ^Rounds"), 70);
  CHECK_EQ(EvalCode("\"3 hr\" ^Rounds"), 1800);
  CHECK_EQ(EvalCode("\"6 rnd\" ^Rounds"), 6);
  CHECK_EQ(EvalCode("\"30 sec\" ^Rounds"), 5);
  CHECK_EQ(EvalCode("\"10 day\" ^Rounds"), 144000);
  CHECK_EQ(EvalCode("\"Inst\" ^Rounds"), 0);
}

// the Attack action holds Attacks attacks; ^UseAttack counts one, and the
// first spends the Action
TEST(attack_action_counts_attacks)
{
  Lenient(true);
  UpdateStat(GetStat("Attacks"), 2);
  BeginCombat();
  StartTurnIfFresh();
  EvalCode("^UseAttack");
  CHECK(ActionUsed());
  CHECK_EQ(AttacksInAction(), 1);
  EvalCode("^UseAttack");
  CHECK(!Transcript("already used your Action"));
  CHECK_EQ(AttacksInAction(), 2);
  EvalCode("^UseAttack");  // a third: a new Attack action, whose Action is spent
  CHECK(Transcript("already used your Action"));
  EndCombat();
}

/*
Between turns an action asks "Start turn?": Yes starts it and calls the action
off, No performs it untracked (a reaction still counts), [B] calls it off.
*/
TEST(action_between_turns_asks_to_start)
{
  Lenient(true);
  LearnSpell(HashStr("Mage Armor"), 0);
  PrepareSpell(HashStr("Mage Armor"));
  LearnSpell(HashStr("Shield"), 0);
  PrepareSpell(HashStr("Shield"));
  BeginCombat();
  i32 used = AllSlotsUsed();
  Answer(-1);
  CHECK_EQ(Cast(FindSpell(HashStr("Mage Armor"))), -1);
  CHECK(!TurnOpen());
  Answer(0);  // Yes
  CHECK_EQ(Cast(FindSpell(HashStr("Mage Armor"))), -1);
  CHECK(TurnOpen());
  CHECK_EQ(AllSlotsUsed(), used);
  EndTurn();
  Answer(1);  // No
  Answer(0);  // a level 1 slot
  CHECK_EQ(Cast(FindSpell(HashStr("Mage Armor"))), 1);
  CHECK(!ActionUsed());
  CHECK(!TurnOpen());
  Answer(1);  // No
  Answer(0);
  CHECK_EQ(Cast(FindSpell(HashStr("Shield"))), 1);
  CHECK_EQ(StatOf("ReactionUsed"), 1);
  CHECK_EQ(TranscriptCount("Start turn?"), 4);
  EndCombat();
}

// inside another action (a hook's, an entry's) nothing asks to start a turn
TEST(reaction_list_does_not_ask_to_start)
{
  Lenient(true);
  LearnSpell(HashStr("Shield"), 0);
  PrepareSpell(HashStr("Shield"));
  BeginCombat();
  CombatList l;
  BuildCombatList(&l, LIST_REACT, 0);
  u32 row = 0;
  while (row < VecCount(l.items) && !StrEq(l.items[row].label, "Shield")) row++;
  CHECK(row < VecCount(l.items));
  Answer(0);  // a level 1 slot
  CHECK(PickCombatList(&l, row, false));
  FreeCombatList(&l);
  CHECK(!Transcript("Start turn?"));
  CHECK_EQ(StatOf("ReactionUsed"), 1);
  EndCombat();
}

// Defend ends with Take Damage, straight into the damage flow
TEST(defend_offers_take_damage)
{
  UpdateStat(GetStat("MaxHP"), 20);
  UpdateStat(GetStat("HP"), 20);
  Answer(2);  // Combat menu: Defend
  RunCombatMenu();
  void (*leaf)(void) = TakePendingMenuLeaf();
  CHECK(leaf);
  Answer(0);  // no defend.list entries: Take Damage is first
  Answer(5);
  leaf();
  CHECK(Transcript("Take Damage"));
  CHECK_EQ(StatOf("HP"), 15);
}

// the Combat page's rail and lists: Start Turn opens the turn's rows, the
// Action row's list picks Dodge, which checks Action; End Turn clears it
TEST(turn_rows_and_their_lists)
{
  Lenient(true);
  BeginCombat();
  StartTurn();
  CHECK_EQ(NumTurnRows(), 4);
  CHECK(StrEq(TurnRowLabel(1), "Action"));
  u32 extra;
  CHECK_EQ(TurnRowList(1, &extra), LIST_ACTION);
  CHECK_EQ(TurnRowList(0, &extra), LIST_NONE);
  CombatList l;
  BuildCombatList(&l, LIST_ACTION, 0);
  u32 dodge = 0;
  while (dodge < VecCount(l.items) && !StrEq(l.items[dodge].label, "Dodge")) dodge++;
  CHECK(dodge < VecCount(l.items));
  CHECK(PickCombatList(&l, dodge, false));
  FreeCombatList(&l);
  CHECK(TurnRowDone(1));
  CHECK(EffectCount(HashStr("Dodging")) == 1);
  SetTurnRowDone(1, false);
  CHECK(!TurnRowDone(1));
  EndTurn();
  CHECK(!TurnOpen());
  EndCombat();
}

// Ready adds Readied Action and asks what's readied; its React entry takes
// it, and the effect goes
TEST(ready_adds_readied_action)
{
  Lenient(true);
  BeginCombat();
  StartTurn();
  CombatList l;
  BuildCombatList(&l, LIST_ACTION, 0);
  u32 ready = 0;
  while (ready < VecCount(l.items) && !StrEq(l.items[ready].label, "Ready")) ready++;
  Answer(0);  // An action or a move
  CHECK(PickCombatList(&l, ready, false));
  FreeCombatList(&l);
  CHECK(TurnRowDone(1));
  CHECK_EQ(EffectCount(HashStr("Readied Action")), 1);
  BuildCombatList(&l, LIST_REACT, 0);
  CHECK(StrEq(l.items[0].label, "Readied Action"));
  CHECK(PickCombatList(&l, 0, false));
  FreeCombatList(&l);
  CHECK_EQ(EffectCount(HashStr("Readied Action")), 0);
  CHECK_EQ(StatOf("ReactionUsed"), 1);
  EndCombat();
}
