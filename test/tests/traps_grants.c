#include "harness.h"
#include "calc.h"
#include "card.h"
#include "effect.h"
#include "feature.h"
#include "hooks.h"
#include "instance.h"
#include "spells.h"
#include "stats.h"
#include <stdio.h>

/*
The traps that add and remove effects, grant features and manage the
spellbook (support/card authoring.md §H.5–H.7), plus ^Choose (§H.13), each
run directly as card code: with Self an instance of a real card when the
trap acts on Self.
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

static i32 EvalAs(Instance *inst, char *code)
{
  void *prev = SetCurrentEntity(inst);
  i32 v = EvalCode(code);
  SetCurrentEntity(prev);
  return v;
}

static Effect *Newest(char *name)
{
  Effect *found = 0;
  for (u32 i = 0; i < NumActiveEffects(); i++) {
    Effect *e = ActiveEffectAt(i);
    if (e->def->id == HashStr(name) && !e->removing) found = e;
  }
  return found;
}

static Feature *Granted(char *name)
{
  for (u32 i = 0; i < NumFeatures(); i++) {
    if (FeatureAt(i)->def->id == HashStr(name)) return FeatureAt(i);
  }
  return 0;
}

// the code's result list, copied out before its context goes
static u32 EvalList(char *code, i32 *out, u32 max)
{
  CalcState state;
  InitCalcState(&state);
  state.pc = (u8*)code;
  Eval(&state);
  CHECK(state.top >= 1);
  i32 *list = GetList(&state, state.stack[state.top - 1]);
  u32 n = VecCount(list);
  for (u32 i = 0; i < n && i < max; i++) out[i] = list[i];
  FreeContext(&state);
  return n;
}

// slots of level 2 only (the test character has others)
static void OnlyL2Slots(i32 n)
{
  for (i32 l = 1; l <= 9; l++) {
    char name[16];
    snprintf(name, sizeof name, "L%dSlots", (int)l);
    UpdateStat(GetStat(name), l == 2 ? n : 0);
  }
}

// a feat's row in ^ChooseFeat's menu over one category of feats with no prereq
static i32 FeatRow(char *category, char *name)
{
  i32 row = 0;
  for (u32 i = 0; i < NumCardsOfType('F'); i++) {
    Card *def = CardOfTypeAt('F', i);
    if (CardStringHash(def, HashStr("category")) != HashStr(category)) continue;
    if (CardCode(def, HashStr("prereq"))) Fail(__FILE__, __LINE__, "%s has a prereq", category);
    if (def->id == HashStr(name)) return row;
    row++;
  }
  Fail(__FILE__, __LINE__, "no %s in %s", name, category);
  return -1;
}

// H.5 Effects -------------------------------------------------------------

// a plain fact consumes both arguments, takes the variant and outlives Self
TEST(addeffect_is_a_plain_fact)
{
  Lenient(true);
  Feature *lucky = Grant("Lucky");
  CHECK_EQ(EvalAs(lucky, "7 \"Fire\" \"Resistance\" ^AddEffect"), 7);
  Effect *e = Newest("Resistance");
  CHECK(e);
  CHECK_EQ(e->variant, HashStr("Fire"));
  CHECK_EQ(e->source, 0);
  RevokeFeature(lucky->def);
  CHECK_EQ(EffectCount(HashStr("Resistance")), 1);
}

TEST(adddependent_goes_with_self)
{
  Lenient(true);
  Feature *lucky = Grant("Lucky");
  u32 id = lucky->id;
  CHECK_EQ(EvalAs(lucky, "7 \"Fire\" \"Resistance\" ^AddDependent"), 7);
  Effect *e = Newest("Resistance");
  CHECK(e);
  CHECK_EQ(e->variant, HashStr("Fire"));
  CHECK_EQ(e->source, id);
  RevokeFeature(lucky->def);
  CHECK_EQ(EffectCount(HashStr("Resistance")), 0);
}

// up to n, newest first: the oldest level of Exhaustion is the one left
TEST(removeeffect_newest_first)
{
  Lenient(true);
  for (u32 i = 0; i < 3; i++) AddEffect(HashStr("Poisoned"), 0, 0);
  Effect *oldest = 0;
  for (u32 i = 0; i < NumActiveEffects() && !oldest; i++) {
    if (ActiveEffectAt(i)->def->id == HashStr("Poisoned")) oldest = ActiveEffectAt(i);
  }
  u32 oldestId = oldest->id;
  CHECK_EQ(EvalCode("7 2 \"Poisoned\" ^RemoveEffect"), 7);
  CHECK_EQ(EffectCount(HashStr("Poisoned")), 1);
  CHECK_EQ(Newest("Poisoned")->id, oldestId);
  EvalCode("5 \"Poisoned\" ^RemoveEffect");  // more than there are
  CHECK_EQ(EffectCount(HashStr("Poisoned")), 0);
}

// another source's instance, and a plain fact, stay
TEST(removedependent_takes_only_selfs)
{
  Lenient(true);
  Feature *lucky = Grant("Lucky");
  Feature *tough = Grant("Tough");
  EvalCode("0 \"Blinded\" ^AddEffect");
  EvalAs(tough, "0 \"Blinded\" ^AddDependent");
  EvalAs(lucky, "0 \"Blinded\" ^AddDependent");
  CHECK_EQ(EvalAs(lucky, "7 \"Blinded\" ^RemoveDependent"), 7);
  CHECK_EQ(EffectCount(HashStr("Blinded")), 2);
  for (u32 i = 0; i < NumActiveEffects(); i++) {
    CHECK(ActiveEffectAt(i)->source != lucky->id);
  }
}

TEST(haseffect_counts_instances)
{
  Lenient(true);
  CHECK_EQ(EvalCode("\"Blinded\" ^HasEffect"), 0);
  AddEffect(HashStr("Blinded"), 0, 0);
  AddEffect(HashStr("Blinded"), 0, 0);
  CHECK_EQ(EvalCode("10 \"Blinded\" ^HasEffect +"), 12);  // replaces the name
}

// the spell's effect ends its Concentration, which takes the spell's effects
TEST(endspell_ends_the_concentration)
{
  Lenient(true);
  EvalCode("\"Detect Magic\" 1 ^CastAt");
  CHECK(ConcentratingOn() == HashStr("Detect Magic"));
  AddEffect(HashStr("Blinded"), 0, 0);
  CHECK_EQ(EvalAs(Newest("Detect Magic"), "7 ^EndSpell"), 7);
  CHECK(ConcentratingOn() == 0);
  CHECK_EQ(EffectCount(HashStr("Detect Magic")), 0);
  CHECK_EQ(EffectCount(HashStr("Blinded")), 1);
}

// added by hand there's no Concentration: Self alone goes
TEST(endspell_hand_added_removes_self)
{
  Lenient(true);
  AddEffect(HashStr("Detect Magic"), 0, 0);
  AddEffect(HashStr("Blinded"), 0, 0);
  EvalAs(Newest("Detect Magic"), "^EndSpell");
  CHECK_EQ(EffectCount(HashStr("Detect Magic")), 0);
  CHECK_EQ(EffectCount(HashStr("Blinded")), 1);
}

// in the spell's own onuse, the cast's Concentration ends once onuse returns
TEST(endspell_in_onuse)
{
  Lenient(true);
  Answer(1);  // the target saved
  EvalCode("\"Ray of Enfeeblement\" 2 ^CastAt");
  CHECK(Transcript("Did it save?"));
  CHECK(ConcentratingOn() == 0);
  CHECK_EQ(EffectCount(HashStr("Concentration")), 0);
}

// an effect.before that prevents only Blinded: Blinded is vetoed, Prone lands
TEST(prevent_vetoes_the_proposed_effect)
{
  Lenient(true);
  RegisterOwnedHook("effect.before", "_ \"Blinded\" = [ ^Prevent ] ?", 0);
  EvalCode("0 \"Blinded\" ^AddEffect");
  EvalCode("0 \"Prone\" ^AddEffect");
  CHECK_EQ(EffectCount(HashStr("Blinded")), 0);
  CHECK_EQ(EffectCount(HashStr("Prone")), 1);
}

// H.6 Features ------------------------------------------------------------

TEST(grantfeature_owned_by_self)
{
  Lenient(true);
  Feature *lucky = Grant("Lucky");
  u32 id = lucky->id;
  CHECK_EQ(EvalAs(lucky, "7 0 \"Tough\" ^GrantFeature"), 7);
  CHECK_EQ(EvalAs(lucky, "\"Wizard\" \"Magic Initiate\" ^GrantFeature"), 0);
  Feature *tough = Granted("Tough"), *mi = Granted("Magic Initiate");
  CHECK(tough && mi);
  CHECK_EQ(tough->source, id);
  CHECK_EQ(tough->variant, 0);
  CHECK_EQ(mi->source, id);
  CHECK_EQ(mi->variant, HashStr("Wizard"));
}

TEST(grantfeature_unknown_alerts)
{
  Lenient(true);
  u32 n = NumFeatures();
  EvalCode("0 \"No Such Feat\" ^GrantFeature");
  CHECK(Transcript("alert: That feat isn't in the app yet"));
  CHECK_EQ(NumFeatures(), n);
}

// every feature Self granted goes; Self and others' grants stay
TEST(revokegrants_takes_selfs_grants)
{
  Lenient(true);
  Feature *lucky = Grant("Lucky");
  Feature *alert = Grant("Alert");
  EvalAs(lucky, "0 \"Tough\" ^GrantFeature 0 \"Skilled\" ^GrantFeature");
  EvalAs(alert, "\"Cleric\" \"Magic Initiate\" ^GrantFeature");
  CHECK_EQ(EvalAs(lucky, "7 ^RevokeGrants"), 7);
  CHECK(!Granted("Tough"));
  CHECK(!Granted("Skilled"));
  CHECK(Granted("Lucky"));
  CHECK(Granted("Magic Initiate"));
}

TEST(granted_by_name_and_variant)
{
  Lenient(true);
  CHECK_EQ(EvalCode("0 \"Lucky\" ^Granted"), 0);
  Grant("Lucky");
  GrantFeatureVersion(Need('F', "Magic Initiate"), HashStr("Wizard"));
  CHECK_EQ(EvalCode("0 \"Lucky\" ^Granted"), 1);
  CHECK_EQ(EvalCode("\"Wizard\" \"Magic Initiate\" ^Granted"), 1);
  CHECK_EQ(EvalCode("\"Cleric\" \"Magic Initiate\" ^Granted"), 0);
  CHECK_EQ(EvalCode("0 \"Magic Initiate\" ^Granted"), 0);
  CHECK_EQ(EvalCode("0 \"No Such Feat\" ^Granted"), 0);
}

TEST(choosefeat_returns_the_pick)
{
  Answer(FeatRow("Origin Feats", "Lucky"));
  CHECK_EQ(EvalCode("\"Pick a feat\" \"Origin Feats\" 0 ^ChooseFeat"), HashStr("Lucky"));
  CHECK(Transcript("menu: Pick a feat:"));
  Answer(-1);
  CHECK_EQ(EvalCode("\"Pick a feat\" \"Origin Feats\" 0 ^ChooseFeat"), 0);
}

// category 0: every feat category, and no other feature
TEST(choosefeat_category_zero_lists_feats)
{
  UpdateStat(GetStat("Level"), 4);
  Answer(-1);
  EvalCode("\"Pick\" 0 0 ^ChooseFeat");
  CHECK(Transcript("[Lucky]"));
  CHECK(Transcript("[Durable]"));
  CHECK(!Transcript("[Spellcasting]"));
}

// a held feat is dimmed, unless it's the current pick
TEST(choosefeat_dims_held_feats)
{
  Lenient(true);
  Grant("Lucky");
  i32 row = FeatRow("Origin Feats", "Lucky");
  Answer(row);
  CHECK_EQ(EvalCode("\"Pick\" \"Origin Feats\" 0 ^ChooseFeat"), 0);
  Answer(row);
  CHECK_EQ(EvalCode("\"Pick\" \"Origin Feats\" \"Lucky\" ^ChooseFeat"), HashStr("Lucky"));
}

// a repeatable feat (policy: many, §D.2) stays selectable while held
TEST(choosefeat_held_repeatable_feat_selectable)
{
  Lenient(true);
  Grant("Skilled");
  Answer(FeatRow("Origin Feats", "Skilled"));
  i32 pick = EvalCode("\"Pick\" \"Origin Feats\" 0 ^ChooseFeat");
  CHECK_EQ(pick, HashStr("Skilled"));
}

// a feat whose prereq fails is listed dimmed (Durable needs Level 4)
TEST(choosefeat_dims_failed_prereq)
{
  UpdateStat(GetStat("Level"), 1);
  Answer(-1);
  EvalCode("\"Pick\" \"General Feats\" 0 ^ChooseFeat");
  CHECK(Transcript("[Durable]"));
}

// H.7 Spells --------------------------------------------------------------

TEST(spells_by_level_then_name)
{
  static i32 ids[1024];
  u32 n = EvalList("^Spells", ids, 1024);
  CHECK_EQ(n, NumSpells());
  CHECK(n <= 1024);
  for (u32 i = 1; i < n; i++) {
    Card *a = FindSpell((u32)ids[i - 1]), *b = FindSpell((u32)ids[i]);
    CHECK(a && b);
    CHECK(SpellLevel(a) <= SpellLevel(b));
    if (SpellLevel(a) == SpellLevel(b)) CHECK(CompareStr(GetString(a->id), GetString(b->id)) < 0);
  }
}

TEST(spellinfo_card_fields)
{
  CHECK_EQ(EvalCode("\"Fireball\" \"level\" ^SpellInfo"), 3);
  CHECK_EQ(EvalCode("\"Fireball\" \"school\" ^SpellInfo"), HashStr("Evocation"));
  CHECK_EQ(EvalCode("\"Fireball\" \"time\" ^SpellInfo"), HashStr("Action"));
  CHECK_EQ(EvalCode("\"Fireball\" \"duration\" ^SpellInfo"), HashStr("Inst"));
  CHECK_EQ(EvalCode("\"Fireball\" \"flags\" ^SpellInfo"), 1 | 2);  // V S: no priced material, no M
  CHECK_EQ(EvalCode("\"Revivify\" \"flags\" ^SpellInfo") & 32, 32);  // a priced material sets M
  CHECK_EQ(EvalCode("\"Detect Magic\" \"flags\" ^SpellInfo"), 1 | 2 | 4 | 8);  // V S C R
  CHECK_EQ(EvalCode("\"Wizard\" \"Fireball\" \"classes\" ^SpellInfo ^Contains"), 1);
  CHECK_EQ(EvalCode("\"Cleric\" \"Fireball\" \"classes\" ^SpellInfo ^Contains"), 0);
  CHECK_EQ(EvalCode("\"Fire Bolt\" \"level\" ^SpellInfo"), 0);
  CHECK_EQ(EvalCode("7 \"No Such Spell\" \"level\" ^SpellInfo +"), 7);
}

TEST(spellinfo_known_and_prepared)
{
  Lenient(true);
  CHECK_EQ(EvalCode("\"Shield\" \"known\" ^SpellInfo"), 0);
  LearnSpell(HashStr("Shield"), 0);
  CHECK_EQ(EvalCode("\"Shield\" \"known\" ^SpellInfo"), 1);
  CHECK_EQ(EvalCode("\"Shield\" \"prepared\" ^SpellInfo"), 0);
  PrepareSpell(HashStr("Shield"));
  CHECK_EQ(EvalCode("\"Shield\" \"prepared\" ^SpellInfo"), 1);
}

// prepared with an unspent slot of its level or higher; cantrips always
TEST(spellinfo_castable)
{
  Lenient(true);
  OnlyL2Slots(1);
  LearnSpell(HashStr("Fire Bolt"), 0);
  LearnSpell(HashStr("Shield"), 0);
  PrepareSpell(HashStr("Shield"));
  CHECK_EQ(EvalCode("\"Fire Bolt\" \"castable\" ^SpellInfo"), 1);
  CHECK_EQ(EvalCode("\"Shield\" \"castable\" ^SpellInfo"), 1);  // a level-2 slot
  UpdateStat(GetStat("L2SlotsUsed"), 1);
  CHECK_EQ(EvalCode("\"Shield\" \"castable\" ^SpellInfo"), 0);
}

// an unprepared spell isn't castable, slots or not
TEST(spellinfo_castable_needs_prepared)
{
  Lenient(true);
  OnlyL2Slots(1);
  i32 castable = EvalCode("\"Magic Missile\" \"castable\" ^SpellInfo");
  CHECK_EQ(castable, 0);
}

// owned by Self, the ability as the variant; a known spell is a no-op
TEST(learnspells_owned_by_self)
{
  Lenient(true);
  Feature *lucky = Grant("Lucky");
  u32 id = lucky->id;
  LearnSpell(HashStr("Magic Missile"), 0);
  CHECK_EQ(EvalAs(lucky, "7 \"INT\" {\"Shield\" \"Fireball\" \"Magic Missile\"} ^LearnSpells"), 7);
  CHECK(SpellKnown(HashStr("Shield")) && SpellKnown(HashStr("Fireball")));
  CHECK_EQ(SpellLearnedBy(HashStr("Fireball")), id);
  CHECK_EQ(InstanceById(SpellInstance(HashStr("Fireball")))->variant, HashStr("INT"));
  CHECK_EQ(SpellLearnedBy(HashStr("Magic Missile")), 0);
  RevokeFeature(lucky->def);
  CHECK(!SpellKnown(HashStr("Shield")));
  CHECK(SpellKnown(HashStr("Magic Missile")));
}

// ability 0 is the class's: the variant stays 0
TEST(learnspells_ability_zero)
{
  Lenient(true);
  Feature *lucky = Grant("Lucky");
  EvalAs(lucky, "0 {\"Shield\"} ^LearnSpells");
  CHECK_EQ(InstanceById(SpellInstance(HashStr("Shield")))->variant, 0);
}

// only the ones Self learned; another source's copy stays
TEST(forgetspells_only_selfs)
{
  Lenient(true);
  Feature *lucky = Grant("Lucky");
  LearnSpell(HashStr("Magic Missile"), 0);
  EvalAs(lucky, "0 {\"Shield\" \"Fireball\"} ^LearnSpells");
  CHECK_EQ(EvalAs(lucky, "7 {\"Shield\" \"Magic Missile\"} ^ForgetSpells"), 7);
  CHECK(!SpellKnown(HashStr("Shield")));
  CHECK(SpellKnown(HashStr("Fireball")));
  CHECK(SpellKnown(HashStr("Magic Missile")));
}

TEST(preparespells_adds_to_the_list)
{
  Lenient(true);
  LearnSpell(HashStr("Shield"), 0);
  LearnSpell(HashStr("Fireball"), 0);
  CHECK_EQ(EvalCode("7 {\"Shield\" \"Fireball\"} ^PrepareSpells"), 7);
  CHECK(SpellPrepared(HashStr("Shield")));
  CHECK(SpellPrepared(HashStr("Fireball")));
  CHECK_EQ(EvalCode("\"Fireball\" \"prepared\" ^SpellInfo"), 1);
}

TEST(unpreparespells_removes_from_the_list)
{
  Lenient(true);
  LearnSpell(HashStr("Shield"), 0);
  LearnSpell(HashStr("Fireball"), 0);
  PrepareSpell(HashStr("Shield"));
  PrepareSpell(HashStr("Fireball"));
  CHECK_EQ(EvalCode("7 {\"Shield\"} ^UnprepareSpells"), 7);
  CHECK(!SpellPrepared(HashStr("Shield")));
  CHECK(SpellPrepared(HashStr("Fireball")));
  CHECK(SpellKnown(HashStr("Shield")));
}

// H.13 ^Choose -------------------------------------------------------------

// the checked values come back in option order
TEST(choose_returns_values_in_option_order)
{
  Answer(6);  // Two and Three
  i32 v = EvalCode("\"Pick\" {{1 \"One\"} {2 \"Two\"} {3 \"Three\"}} 3 {3} ^Choose"
      " : # 100 * \\ : 0 @ 10 * \\ 1 @ + +");
  CHECK_EQ(v, 223);
  CHECK(Transcript("choose: Pick"));
}

// with no current picks, cancel returns 0
TEST(choose_cancel_without_current)
{
  Answer(-1);
  CHECK_EQ(EvalCode("7 \"Pick\" {{1 \"One\"}} 1 0 ^Choose +"), 7);
}

// ^SpellQuery answers what the ^Filter over ^Spells it replaces does
static void SameSpells(char *query, char *filter)
{
  static i32 a[1024], b[1024];
  u32 na = EvalList(query, a, 1024), nb = EvalList(filter, b, 1024);
  CHECK_EQ(na, nb);
  CHECK(na > 0);
  for (u32 i = 0; i < na && i < nb; i++) CHECK_EQ(a[i], b[i]);
}

TEST(spellquery_matches_its_filter)
{
  LearnSpell(HashStr("Fire Bolt"), 0);
  SameSpells("{\"level\" 0 \"class\" \"Wizard\" \"known\" 0} ^SpellQuery",
      "^Spells [ : \"level\" ^SpellInfo 0 = \\ : \"known\" ^SpellInfo 0 = \\ \"classes\" ^SpellInfo \"Wizard\" \\ ^Contains & & ] ^Filter");
  SameSpells("{\"minlevel\" 1 \"maxlevel\" 2 \"school\" \"Illusion\" \"school\" \"Necromancy\"} ^SpellQuery",
      "^Spells [ : \"level\" ^SpellInfo : 0 > \\ 3 < & \\ \"school\" ^SpellInfo : \"Illusion\" = \\ \"Necromancy\" = | & ] ^Filter");
  SameSpells("{\"level\" 1 \"ritual\" 1} ^SpellQuery",
      "^Spells [ : \"level\" ^SpellInfo 1 = \\ \"flags\" ^SpellInfo 8 & 0 > & ] ^Filter");
  // also: a known pick stays listed
  CHECK_EQ(EvalCode("\"Fire Bolt\" {\"level\" 0 \"known\" 0} ^SpellQuery ^Contains"), 0);
  CHECK_EQ(EvalCode("\"Fire Bolt\" {\"level\" 0 \"known\" 0 \"also\" {\"Fire Bolt\"}} ^SpellQuery ^Contains"), 1);
}

// a query built with the aux stack and a quote inside its braces (Spell
// Scroll: "level" n only when the parked level isn't negative); {} is every spell
TEST(spellquery_built_with_aux_and_quotes)
{
  static i32 a[1024];
  CHECK_EQ(EvalCode("3 ( { \"level\" ) : ( \"known\" 0 } ^SpellQuery 0 @ \"level\" ^SpellInfo ) _"), 3);
  u32 n3 = EvalList("3 ( { \"minlevel\" 0 [ ) : 0 < [ _ ] ? \"level\" \\ ] . } ^SpellQuery", a, 1024);
  for (u32 i = 0; i < n3; i++) CHECK_EQ(SpellLevel(FindSpell((u32)a[i])), 3);
  CHECK_EQ(EvalList("0 1 - ( { \"minlevel\" 0 [ ) : 0 < [ _ ] ? \"level\" \\ ] . } ^SpellQuery", a, 1024), NumSpells());
  CHECK_EQ(EvalList("{} ^SpellQuery", a, 1024), NumSpells());
}
