#include "harness.h"
#include "views.h"
#include "card.h"
#include "context.h"
#include "effect.h"
#include "feature.h"
#include "hooks.h"
#include "instance.h"
#include "roll.h"
#include "stats.h"
#include <stdio.h>

/*
The roll flow (support/model.md "The roll flow"). The harness
answers the dialog: by default it rolls, then takes the suggested verdict;
each state goes to the transcript as "roll <title>: <groups> | <dice> |
<flags>", and each button row as "<title> buttons: [..] [..]".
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

// formerly a known failure: ^AddGroup outside a roll (BUGS.md)
TEST(magic_missile_casts)
{
  Lenient(true);
  EvalCode("\"Magic Missile\" 1 ^CastAt");
  CHECK(Transcript("Magic Missile: 1d4+1 1d4+1 1d4+1 |"));
}

// two Bless instances: only the oldest reacts, so one d4
TEST(bless_adds_one_d4)
{
  Lenient(true);
  AddEffect(HashStr("Bless"), 0, 0);
  AddEffect(HashStr("Bless"), 0, 0);
  SaveRoll(HashStr("CON"), 0, 0);
  CHECK(Transcript(" 1d4 |"));
  CHECK(!Transcript("1d4 1d4"));
}

// Exhaustion: -2 per level, a flat group on every d20 test
TEST(exhaustion_on_tests)
{
  Lenient(true);
  AddEffect(HashStr("Exhaustion"), 0, 0);
  AddEffect(HashStr("Exhaustion"), 0, 0);
  CheckRoll(HashStr("Stealth"), 0, 0);
  CHECK(Transcript(" -4 |"));
}

// Paralyzed: STR saves fail at the reminder, before any dialog
TEST(paralyzed_fails_str_saves)
{
  Lenient(true);
  AddEffect(HashStr("Paralyzed"), 0, 0);
  Answer(0);  // Fail
  CHECK_EQ(SaveRoll(HashStr("STR"), 12, 0), 0);
  CHECK(!Transcript("STR Save buttons"));
}

// Portent before the d20 is rolled, Lucky after: one button each
TEST(lucky_and_portent_one_button_each)
{
  Lenient(true);
  Grant("Lucky");
  Feature *portent = Grant("Portent");
  EvalAs(portent, "15 \"d1\" ^SetState 7 \"d2\" ^SetState");  // a long rest's roll
  SaveRoll(HashStr("WIS"), 0, 0);
  CHECK(Transcript("WIS Save buttons: [Portent] [Roll]"));
  CHECK(Transcript("WIS Save buttons: [Lucky] [Fail] [Pass]"));
}

// Portent sets the d20; Heroic Inspiration unrolls it, and Portent is offered
// again for the other foretold die
TEST(portent_then_inspiration)
{
  Lenient(true);
  Feature *portent = Grant("Portent");
  Grant("Heroic Inspiration");
  EvalAs(portent, "15 \"d1\" ^SetState 7 \"d2\" ^SetState");  // a long rest's roll
  i32 d1 = EvalAs(portent, "\"d1\" ^GetState");
  CHECK_EQ(EvalCode("\"Heroic Inspiration\" \"gain\" {} ^Send"), 1);
  Answer(0);  // Portent
  Answer(0);  // the first foretold die
  Answer(0);  // Heroic Inspiration (picks the only die)
  Answer(1);  // Roll
  Answer(0);  // OK
  CheckRoll(HashStr("Arcana"), 0, 0);
  char seen[24];
  snprintf(seen, sizeof seen, "| %d |", (int)d1);
  CHECK(Transcript(seen));
  CHECK(Transcript("Arcana buttons: [Portent] [Roll]"));
  CHECK_EQ(EvalCode("\"Heroic Inspiration\" \"has\" {} ^Send"), 0);
  CHECK_EQ(EvalAs(portent, "\"d1\" ^GetState"), d1);  // remembered,
  CHECK_EQ(EvalAs(portent, "\"u1\" ^GetState"), 1);   // and marked used
}

// a guard's body in a host-called offer action returns from the action
TEST(guard_in_offer_returns)
{
  Lenient(true);
  LoadTestCard("guard-offer");
  Grant("Guard Offer");
  Answer(0);  // Guarded
  Answer(1);  // Roll
  Answer(0);  // OK
  CheckRoll(HashStr("Arcana"), 0, 0);
  CHECK(Transcript("Guarded"));
  CHECK(!Transcript("unreached"));
}

// Elemental Adept: fresh 1s of its type on spell damage become 2s; a die that
// wasn't rolled this step keeps its 1, and so does a die of another type
TEST(elemental_adept_fixes_fresh_ones)
{
  Lenient(true);
  Feature *adept = Grant("Elemental Adept");
  EvalAs(adept, "\"Fire\" ^SetVariant");
  Frame *cast = OpenFrame(true);
  SetField(cast, HashStr("Spell"), (i32)HashStr("Fireball"));
  Roll *roll = OpenRoll(HashStr("Damage"), "Fireball");
  AddRollGroup(roll, 2, 6, 0, HashStr("Fire"));
  AddRollGroup(roll, 1, 6, 0, HashStr("Cold"));
  ReconcileDice(roll);
  roll->dice[0].value = 1;
  roll->dice[1].value = 1;
  roll->dice[1].fresh = true;
  roll->dice[2].value = 1;
  roll->dice[2].fresh = true;
  roll->inAfter = true;
  FireHook("roll.after");
  roll->inAfter = false;
  CHECK_EQ(roll->dice[0].value, 1);
  CHECK_EQ(roll->dice[1].value, 2);
  CHECK_EQ(roll->dice[2].value, 1);
  VecDelete(roll->groups, 1);  // the Cold group
  // a reroll step: every die it rolls is fresh, so none ends on a 1
  roll->dice[1].value = 0;
  for (u32 i = 0; i < 40; i++) AddRollGroup(roll, 1, 6, 0, HashStr("Fire"));
  ReconcileDice(roll);
  RollDiceNow(roll);
  CHECK_EQ(roll->dice[0].value, 1);
  for (u32 i = 1; i < VecCount(roll->dice); i++) CHECK(roll->dice[i].value != 1);
  CloseRoll(roll);
  CloseFrame(cast);
}

// a crit doubles every damage group with dice, riders included
TEST(crit_doubles_rider_dice)
{
  Lenient(true);
  Roll *roll = OpenRoll(HashStr("Damage"), "Test");
  roll->flags |= ROLL_CRIT;
  AddRollGroup(roll, 1, 8, 3, 0);
  EvalCode("1 4 0 0 ^AddDice");
  CHECK_EQ(VecCount(roll->dice), 4);
  CloseRoll(roll);
}

// a shared question is asked once per roll, however many riders need it
TEST(shared_question_asked_once)
{
  Lenient(true);
  AddEffect(HashStr("Blinded"), 0, 0);
  AddEffect(HashStr("Deafened"), 0, 0);
  Answer(3);  // relies on: Neither
  CheckRoll(HashStr("Perception"), 0, 0);
  CHECK(!Transcript("fail automatically"));
}

// the loops: ^Each, ^Times, ^Filter
TEST(loops)
{
  CHECK_EQ(EvalCode("0 {1 2 3} [ + ] ^Each"), 6);
  CHECK_EQ(EvalCode("0 4 [ + ] ^Times"), 6);
  CHECK_EQ(EvalCode("{1 5 2 7} [ 3 > ] ^Filter #"), 2);
  CHECK_EQ(EvalCode("{ {1 2 3} [ : 2 = [ _ ] ? 10 * ] ^Each } #"), 2);
}

// a damage roll's types are its groups': each die reports its own
TEST(dice_report_their_type)
{
  Roll *roll = OpenRoll(HashStr("Damage"), "Dagger");
  AddRollGroup(roll, 1, 4, 0, HashStr("Piercing"));
  AddRollGroup(roll, 1, 6, 0, HashStr("Radiant"));
  ReconcileDice(roll);
  CHECK_EQ(EvalCode("0 \"type\" ^DieInfo"), HashStr("Piercing"));
  CHECK_EQ(EvalCode("1 \"type\" ^DieInfo"), HashStr("Radiant"));
  CHECK_EQ(EvalCode("^Dice [ \"type\" ^DieInfo \"Radiant\" = ] ^Filter #"), 1);
  CHECK_EQ(ContextField(HashStr("DamageType")), 0);
  CloseRoll(roll);
}

// a spell of several damage types opens one roll, a group per type
TEST(ice_storm_is_one_roll)
{
  Lenient(true);
  EvalCode("\"Ice Storm\" 5 ^CastAt");
  CHECK(Transcript("Ice Storm: 3d10 4d6 |"));
}

// roll.verdict runs once a verdict is picked (not for OK, not when dismissed)
TEST(roll_verdict_runs_on_the_verdict)
{
  Lenient(true);
  LoadTestCard("verdict-probe");
  GrantFeature(FindCard('F', HashStr("Verdict Probe")));
  Answer(0);  // Roll
  Answer(1);  // Pass
  SaveRoll(HashStr("WIS"), 0, 0);
  CHECK(Transcript("alert: verdict 1"));
  Answer(0);
  Answer(-1);  // dismissed
  SaveRoll(HashStr("WIS"), 0, 0);
  CHECK_EQ(TranscriptCount("alert: verdict"), 1);
  CheckRoll(HashStr("Initiative"), 0, 0);  // OK: no verdict
  CHECK_EQ(TranscriptCount("alert: verdict"), 1);
}

// Portent's Edit: picking a roll toggles its used flag, the number kept
TEST(portent_edit_toggles_used)
{
  Lenient(true);
  Feature *portent = Grant("Portent");
  EvalAs(portent, "15 \"d1\" ^SetState 0 \"u1\" ^SetState");
  Answer(0);  // the first roll
  RunInstanceEdit(portent);
  CHECK_EQ(EvalAs(portent, "\"u1\" ^GetState"), 1);
  CHECK_EQ(EvalAs(portent, "\"d1\" ^GetState"), 15);
  Answer(0);
  RunInstanceEdit(portent);
  CHECK_EQ(EvalAs(portent, "\"u1\" ^GetState"), 0);
}
