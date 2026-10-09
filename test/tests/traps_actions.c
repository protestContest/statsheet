#include "harness.h"
#include "card.h"
#include "context.h"
#include "effect.h"
#include "hooks.h"
#include "instance.h"
#include "item.h"
#include "spells.h"
#include "stats.h"
#include <stdio.h>

/*
The action traps (card authoring.md §H.9–H.11): casting, damage and HP to
you, and items, each run directly as card code would call it.
*/

static i32 EvalAs(Instance *inst, char *code)
{
  void *prev = SetCurrentEntity(inst);
  i32 v = EvalCode(code);
  SetCurrentEntity(prev);
  return v;
}

static i32 Evalf(char *fmt, u32 a, u32 b)
{
  static char code[128];
  snprintf(code, sizeof code, fmt, a, b);
  return EvalCode(code);
}

static void Slots(i32 l1, i32 l2, i32 l3)
{
  UpdateStat(GetStat("L1Slots"), l1);
  UpdateStat(GetStat("L2Slots"), l2);
  UpdateStat(GetStat("L3Slots"), l3);
}

// max HP 20, at full
static void Healthy(void)
{
  UpdateStat(GetStat("MaxHP"), 20);
  UpdateStat(GetStat("HP"), 20);
}

static u32 Add(char *name, char *variant)
{
  return AddItem(HashStr(name), 1, variant ? HashStr(variant) : 0);
}

/* §H.9 Casting */

TEST(cast_spends_a_slot_and_returns_the_level)
{
  Lenient(true);
  Slots(1, 0, 0);
  Answer(1);  // cast it though it isn't prepared (one slot level: no menu)
  CHECK_EQ(EvalCode("\"Magic Missile\" ^Cast"), 1);
  CHECK_EQ(StatOf("L1SlotsUsed"), 1);
  CHECK(Transcript("Magic Missile: 1d4+1 1d4+1 1d4+1 |"));
}

TEST(cast_cancelled_at_the_menu)
{
  Slots(1, 1, 0);
  Answer(-1);  // back out of [Level 1] [Level 2]
  CHECK_EQ(EvalCode("\"Magic Missile\" ^Cast"), -1);
  CHECK_EQ(StatOf("L1SlotsUsed") + StatOf("L2SlotsUsed"), 0);
  CHECK_EQ(EvalCode("\"No Such Spell\" ^Cast"), -1);
  CHECK(Transcript("Unknown spell"));
}

// raised to the spell's level; no slot, no unprepared confirm
TEST(castat_casts_without_paying)
{
  Lenient(true);
  Slots(0, 0, 1);
  CHECK_EQ(EvalCode("\"Fireball\" 1 ^CastAt"), 3);
  CHECK_EQ(StatOf("L3SlotsUsed"), 0);
  CHECK(!Transcript("isn't prepared"));
  CHECK(Transcript("Fireball: 8d6"));
}

// maxLevel caps the slot menu; it pays and announces but resolves nothing
TEST(prepay_caps_the_level_and_resolves_nothing)
{
  Slots(1, 1, 1);
  Answer(1);  // Level 2
  Answer(1);  // cast it though it isn't prepared
  CHECK_EQ(EvalCode("\"Magic Missile\" 2 ^Prepay"), 2);
  CHECK(Transcript("[Level 1] [Level 2]") && !Transcript("[Level 3]"));
  CHECK_EQ(StatOf("L2SlotsUsed"), 1);
  CHECK(!Transcript("Magic Missile:"));
}

// resolve pushes nothing; the spell reads Stored (Shield of Faith doesn't
// ask its target) and gets its Concentration
TEST(resolve_runs_the_stored_spell)
{
  CHECK_EQ(EvalCode("7 \"Shield of Faith\" 1 ^Resolve"), 7);
  CHECK_EQ(EffectCount(HashStr("Shield of Faith")), 1);
  CHECK(ConcentratingOn() == HashStr("Shield of Faith"));
}

TEST(resolve_at_the_given_level)
{
  Lenient(true);
  EvalCode("\"Magic Missile\" 2 ^Resolve");
  CHECK(Transcript("Magic Missile: 1d4+1 1d4+1 1d4+1 1d4+1 |"));
  CHECK_EQ(StatOf("L2SlotsUsed"), 0);
}

TEST(expendslot_spends_one_of_that_level)
{
  Slots(1, 0, 0);
  CHECK_EQ(EvalCode("1 ^ExpendSlot"), 1);
  CHECK_EQ(StatOf("L1SlotsUsed"), 1);
  CHECK_EQ(EvalCode("1 ^ExpendSlot"), 0);
  CHECK(Transcript("No spell slot of that level left"));
  CHECK_EQ(EvalCode("2 ^ExpendSlot"), 0);
  CHECK_EQ(StatOf("L1SlotsUsed"), 1);
}

// no rows: no dialog, an empty count list, not confirmed
// nothing spent: no dialog, a count per level, each 0
TEST(pickslots_no_rows)
{
  Lenient(true);
  CHECK_EQ(EvalCode("3 3 0 ^PickSlots"), 0);
  CHECK_EQ(EvalCode("3 3 0 ^PickSlots _ #"), 3);
  CHECK(!Transcript("view: dismissed"));
}

// the levels 1..maxLevel with slots spent; the harness dismisses the dialog:
// not confirmed, one count per level, each 0 recovered
TEST(pickslots_rows_of_records)
{
  UpdateStat(GetStat("L1SlotsUsed"), 1);
  CHECK_EQ(EvalCode("2 3 0 ^PickSlots"), 0);
  CHECK(Transcript("view: dismissed"));
  CHECK_EQ(EvalCode("2 3 0 ^PickSlots _ #"), 2);
  CHECK_EQ(EvalCode("2 3 0 ^PickSlots _ 0 @"), 0);
}

// n level ^RestoreSlots and level ^SlotsLeft
TEST(restoreslots_and_slotsleft)
{
  UpdateStat(GetStat("L1SlotsUsed"), StatOf("L1Slots"));
  CHECK_EQ(EvalCode("1 ^SlotsLeft"), 0);
  EvalCode("1 1 ^RestoreSlots");
  CHECK_EQ(EvalCode("1 ^SlotsLeft"), 1);
  EvalCode("9 1 ^RestoreSlots");
  CHECK_EQ(StatOf("L1SlotsUsed"), 0);
}

/* §H.10 Damage and HP */

// temporary HP first, then HP
TEST(damage_through_the_pipeline)
{
  Healthy();
  EvalCode("3 ^GainTempHP");
  EvalCode("5 \"Fire\" 0 ^Damage");
  CHECK_EQ(StatOf("TmpHP"), 0);
  CHECK_EQ(StatOf("HP"), 18);
}

// 1 skips temporary HP; 2 skips Immune but not Vulnerable
TEST(damage_flags)
{
  Lenient(true);
  Healthy();
  EvalCode("3 ^GainTempHP");
  EvalCode("4 0 1 ^Damage");
  CHECK_EQ(StatOf("HP"), 16);
  CHECK_EQ(StatOf("TmpHP"), 3);
  AddEffect(HashStr("Immunity"), HashStr("Cold"), 0);
  AddEffect(HashStr("Vulnerability"), HashStr("Cold"), 0);
  EvalCode("2 \"Cold\" 2 ^Damage");  // 4, after the 3 temporary HP
  CHECK_EQ(StatOf("TmpHP"), 0);
  CHECK_EQ(StatOf("HP"), 15);
}

TEST(heal_caps_and_revives)
{
  Lenient(true);
  Healthy();
  UpdateStat(GetStat("HP"), 10);
  EvalCode("5 ^Heal");
  CHECK_EQ(StatOf("HP"), 15);
  EvalCode("50 ^Heal");
  CHECK_EQ(StatOf("HP"), 20);
  EvalCode("25 0 0 ^Damage");
  CHECK_EQ(StatOf("Dying"), 1);
  EvalCode("3 ^Heal");
  CHECK_EQ(StatOf("HP"), 3);
  CHECK_EQ(StatOf("Dying"), 0);
}

TEST(gaintemphp_keeps_the_larger)
{
  Healthy();
  EvalCode("5 ^GainTempHP");
  EvalCode("3 ^GainTempHP");
  CHECK_EQ(StatOf("TmpHP"), 5);
  EvalCode("8 ^GainTempHP");
  CHECK_EQ(StatOf("TmpHP"), 8);
  CHECK_EQ(StatOf("HP"), 20);
}

TEST(spendhitdie_heals_and_spends)
{
  Lenient(true);
  UpdateStat(GetStat("MaxHP"), 40);
  UpdateStat(GetStat("HP"), 1);
  UpdateStat(GetStat("HitDieType"), 8);
  UpdateStat(GetStat("NumHitDie"), 2);
  RollAs(5);
  i32 want = 5 + StatOf("ModCON");
  CHECK_EQ(EvalCode("^SpendHitDie"), want);
  CHECK_EQ(StatOf("HP"), 1 + want);
  CHECK_EQ(StatOf("NumHitDie"), 1);
  CHECK(Transcript("Hit Die: 1d8"));
}

// -1 when dismissed (the die stays) or when none are left (no roll)
TEST(spendhitdie_dismissed_or_none_left)
{
  UpdateStat(GetStat("HitDieType"), 8);
  UpdateStat(GetStat("NumHitDie"), 1);
  Answer(-1);
  CHECK_EQ(EvalCode("^SpendHitDie"), -1);
  CHECK_EQ(StatOf("NumHitDie"), 1);
  UpdateStat(GetStat("NumHitDie"), 0);
  CHECK_EQ(EvalCode("^SpendHitDie"), -1);  // strict: no dialog
}

/*
^Resist, ^Vulnerable and ^Immune mark the innermost roll frame (damage
opens one): a test frame stands in for damage.before.
*/
static Frame *DamageFrame(char *type)
{
  Frame *f = OpenFrame(true);
  if (type) SetField(f, HashStr("DamageType"), (i32)HashStr(type));
  return f;
}

TEST(resist_marks_a_matching_type)
{
  Frame *f = DamageFrame("Fire");
  EvalCode("\"Cold\" ^Resist");
  CHECK(!HasMark(HashStr("Resist")));
  EvalCode("\"Fire\" ^Resist");
  CHECK(HasMark(HashStr("Resist")));
  CloseFrame(f);
}

// an unknown type is asked once; 0 matches any type without asking
TEST(vulnerable_asks_the_unknown_type)
{
  Frame *f = DamageFrame(0);
  Answer(4);  // Fire
  EvalCode("\"Fire\" ^Vulnerable");
  CHECK(Transcript("The damage type is..."));
  CHECK(HasMark(HashStr("Vulnerable")));
  EvalCode("\"Cold\" ^Immune");  // answered: strict, no second question
  CHECK(!HasMark(HashStr("Immune")));
  CloseFrame(f);
  f = DamageFrame(0);
  EvalCode("0 ^Immune");
  CHECK(HasMark(HashStr("Immune")));
  CloseFrame(f);
}

// through ^Damage: Immune zeroes, Resist halves, Vulnerable doubles
TEST(immune_resist_vulnerable_in_damage)
{
  Lenient(true);
  Healthy();
  Effect *e = AddEffect(HashStr("Immunity"), HashStr("Fire"), 0);
  EvalCode("9 \"Fire\" 0 ^Damage");
  CHECK_EQ(StatOf("HP"), 20);
  RemoveEffectInstance(e);
  e = AddEffect(HashStr("Resistance"), HashStr("Fire"), 0);
  EvalCode("9 \"Fire\" 0 ^Damage");
  CHECK_EQ(StatOf("HP"), 16);
  RemoveEffectInstance(e);
  AddEffect(HashStr("Vulnerability"), HashStr("Fire"), 0);
  EvalCode("3 \"Fire\" 0 ^Damage");
  CHECK_EQ(StatOf("HP"), 10);
}

TEST(die_is_dead)
{
  Lenient(true);
  Healthy();
  EvalCode("^Die");
  CHECK_EQ(StatOf("HP"), 0);
  CHECK_EQ(StatOf("DeathFails"), 3);
  CHECK_EQ(StatOf("Dying"), 1);
}

/* §H.11 Items */

TEST(additem_returns_the_entry)
{
  u32 id = (u32)EvalCode("\"+1\" 1 \"Dagger\" ^AddItem");
  Item *dagger = ItemById(id);
  CHECK(dagger && dagger->def->id == HashStr("Dagger"));
  CHECK(dagger->variant == HashStr("+1"));
  u32 arrows = (u32)EvalCode("\"Arrows\" 2 \"Ammunition\" ^AddItem");
  CHECK_EQ(EvalCode("\"Arrows\" 3 \"Ammunition\" ^AddItem"), arrows);  // stacks
  CHECK_EQ(ItemById(arrows)->count, 5);
  CHECK_EQ(EvalCode("0 1 \"Vorpal Spoon\" ^AddItem"), 0);
  CHECK(Transcript("isn't in the app yet"));
}

TEST(hasitem_counts_every_variant)
{
  CHECK_EQ(EvalCode("\"Ammunition\" ^HasItem"), 0);
  EvalCode("\"Arrows\" 2 \"Ammunition\" ^AddItem _ \"Bolts\" 3 \"Ammunition\" ^AddItem");
  Add("Dagger", 0);
  Add("Dagger", "+1");
  CHECK_EQ(EvalCode("\"Ammunition\" ^HasItem"), 5);
  CHECK_EQ(EvalCode("\"Dagger\" ^HasItem"), 2);
}

TEST(putitemin_moves_and_refuses)
{
  u32 pack = Add("Backpack", 0), sack = Add("Sack", 0);
  u32 dagger = Add("Dagger", 0), knife = Add("Dagger", 0);
  Evalf("%u %u ^PutItemIn", dagger, pack);
  CHECK_EQ(ItemById(dagger)->source, pack);
  Evalf("%u %u ^PutItemIn", dagger, 0);
  CHECK_EQ(ItemById(dagger)->source, 0);
  Evalf("%u %u ^PutItemIn", dagger, knife);
  CHECK(Transcript("isn't a container"));
  CHECK_EQ(ItemById(dagger)->source, 0);
  Evalf("%u %u ^PutItemIn", sack, pack);
  Evalf("%u %u ^PutItemIn", pack, sack);
  CHECK(Transcript("inside itself"));
  CHECK_EQ(ItemById(pack)->source, 0);
}

// Self's own instance first, though another is newer
TEST(removeitem_self_first)
{
  u32 older = Add("Wand of Magic Missiles", 0), newer = Add("Wand of Magic Missiles", 0);
  EvalAs(ItemById(older), "0 1 \"Wand of Magic Missiles\" ^RemoveItem");
  CHECK(ItemById(older) == 0);
  CHECK(ItemById(newer) != 0);
}

// variant 0: the plain copies first, then the newest; past the last is safe
TEST(removeitem_plain_first_and_stacks)
{
  u32 plain = Add("Dagger", 0), magic = Add("Dagger", "+1");
  EvalCode("0 1 \"Dagger\" ^RemoveItem");
  CHECK(ItemById(plain) == 0);
  CHECK(ItemById(magic) != 0);
  u32 arrows = (u32)EvalCode("\"Arrows\" 3 \"Ammunition\" ^AddItem");
  EvalCode("\"Bolts\" 1 \"Ammunition\" ^AddItem");
  EvalCode("\"Arrows\" 2 \"Ammunition\" ^RemoveItem");
  CHECK_EQ(ItemById(arrows)->count, 1);
  CHECK_EQ(EvalCode("\"Ammunition\" ^HasItem"), 2);
  EvalCode("0 9 \"Ammunition\" ^RemoveItem");
  CHECK_EQ(EvalCode("\"Ammunition\" ^HasItem"), 0);
}

TEST(pay_confirms_and_spends_gold)
{
  UpdateStat(GetStat("Gold"), 10);
  Answer(1);
  CHECK_EQ(EvalCode("4 ^Pay"), 1);
  CHECK(Transcript("Pay 4 Gold?"));
  CHECK_EQ(StatOf("Gold"), 6);
  Answer(0);
  CHECK_EQ(EvalCode("4 ^Pay"), 0);
  CHECK_EQ(StatOf("Gold"), 6);
  CHECK_EQ(EvalCode("7 ^Pay"), 0);  // short: an alert, no confirm
  CHECK(Transcript("Not enough Gold"));
  CHECK_EQ(StatOf("Gold"), 6);
}

TEST(iteminfo_fields)
{
  u32 bow = Add("Longbow", 0), mail = Add("Chain Mail", "+1"), shield = Add("Shield", 0);
  CHECK_EQ(Evalf("%u \"name\" ^ItemInfo", bow, 0), HashStr("Longbow"));
  CHECK_EQ(Evalf("%u \"category\" ^ItemInfo", bow, 0), HashStr("martial"));
  CHECK_EQ(Evalf("%u \"ranged\" ^ItemInfo", bow, 0), 150);
  CHECK_EQ(Evalf("%u \"heavy\" ^ItemInfo", bow, 0), 1);
  CHECK_EQ(Evalf("%u \"finesse\" ^ItemInfo", bow, 0), 0);
  CHECK_EQ(Evalf("%u \"category\" ^ItemInfo", mail, 0), HashStr("heavy"));
  CHECK_EQ(Evalf("%u \"ac\" ^ItemInfo", mail, 0), 17);
  CHECK_EQ(Evalf("%u \"bonus\" ^ItemInfo", mail, 0), 1);
  CHECK_EQ(Evalf("%u \"category\" ^ItemInfo", shield, 0), HashStr("shield"));
  CHECK_EQ(Evalf("%u \"ac\" ^ItemInfo", shield, 0), 2);
  CHECK_EQ(EvalCode("0 \"name\" ^ItemInfo"), 0);
}

// a pack is replaced by its items, the rest inside the container it lists
TEST(pack_items_go_in_its_backpack)
{
  EvalCode("0 1 \"Scholar's Pack\" ^AddItem _");
  u32 pack = 0;
  for (u32 i = 0; i < NumItems(); i++) {
    if (ItemAt(i)->def->id == HashStr("Backpack")) pack = ItemAt(i)->id;
  }
  CHECK(pack != 0);
  CHECK_EQ(EvalCode("\"Scholar's Pack\" ^HasItem"), 0);
  for (u32 i = 0; i < NumItems(); i++) {
    Item *item = ItemAt(i);
    if (item->id != pack && HashStr("Backpack") != item->def->id) CHECK_EQ(item->source, pack);
  }
}

// creation's end packs loose gear into the Backpack, all but what's worn or wielded
TEST(creation_packs_loose_gear)
{
  u32 pack = Add("Backpack", 0), book = Add("Book", 0), robe = Add("Robe", 0);
  u32 staff = Add("Quarterstaff", 0), mail = Add("Chain Mail", 0), sack = Add("Sack", 0);
  PackLooseGear();
  CHECK_EQ(ItemById(book)->source, pack);
  CHECK_EQ(ItemById(robe)->source, 0);
  CHECK_EQ(ItemById(staff)->source, 0);
  CHECK_EQ(ItemById(mail)->source, 0);
  CHECK_EQ(ItemById(sack)->source, 0);  // a container stays out
}
