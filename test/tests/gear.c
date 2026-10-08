#include "harness.h"
#include "card.h"
#include "effect.h"
#include "hooks.h"
#include "instance.h"
#include "item.h"
#include "attack.h"
#include <stdio.h>
#include "stats.h"

/*
Equipment (model.md "Equipment"): armor as data keeping AC's inputs, one
shield and one suit at a time, untrained armor, the STR requirement, and
weapons as data in the attack list.
*/

static u32 Index(u32 id)
{
  for (u32 i = 0; i < NumItems(); i++) {
    if (ItemAt(i)->id == id) return i;
  }
  Fail(__FILE__, __LINE__, "no item %u", id);
  return 0;
}

static u32 Add(char *name, char *variant)
{
  return AddItem(HashStr(name), 1, variant ? HashStr(variant) : 0);
}

static void Equip(u32 id, bool on)
{
  SetItemEquipped(Index(id), on);
}

static i32 Unarmored(void)
{
  return 10 + StatOf("ModDEX");
}

TEST(armor_keeps_ac_right)
{
  Lenient(true);
  UpdateStat(GetStat("HeavyArmorTraining"), 1);
  UpdateStat(GetStat("ShieldTraining"), 1);
  UpdateStat(GetStat("STRBase"), 15);
  i32 bare = Unarmored();
  CHECK_EQ(StatOf("AC"), bare);
  u32 mail = Add("Chain Mail", 0);
  u32 shield = Add("Shield", "+1");
  Equip(mail, true);
  CHECK_EQ(StatOf("AC"), 16);
  CHECK_EQ(StatOf("ArmorType"), 3);
  Equip(shield, true);
  CHECK_EQ(StatOf("AC"), 19);  // 16 + a Shield +1's 3
  Equip(mail, false);
  CHECK_EQ(StatOf("AC"), bare + 3);
  Equip(shield, false);
  CHECK_EQ(StatOf("AC"), bare);
  CHECK_EQ(EffectCount(HashStr("Untrained Armor")), 0);
}

TEST(one_shield_and_one_armor)
{
  Lenient(true);
  UpdateStat(GetStat("ShieldTraining"), 1);
  UpdateStat(GetStat("LightArmorTraining"), 1);
  UpdateStat(GetStat("MediumArmorTraining"), 1);
  u32 a = Add("Shield", 0), b = Add("Shield", 0);
  Equip(a, true);
  Equip(b, false);
  Equip(b, true);
  CHECK(Transcript("only one shield"));
  CHECK_EQ(StatOf("WieldingShield"), 1);
  u32 leather = Add("Leather Armor", 0), mail = Add("Chain Mail", 0);
  Equip(leather, true);
  Equip(mail, true);
  CHECK(Transcript("already wearing armor"));
  CHECK_EQ(StatOf("ArmorType"), 1);
}

TEST(untrained_armor_and_strength)
{
  Lenient(true);
  UpdateStat(GetStat("STRBase"), 10);
  i32 speed = StatOf("Speed");
  u32 plate = Add("Plate Armor", 0);  // str 15, heavy
  Equip(plate, true);  // the confirm's safe answer: Cancel
  CHECK(Transcript("Plate Armor: not trained"));
  CHECK(Transcript("Needs STR 15 (-10 Speed)"));
  CHECK_EQ(EffectCount(HashStr("Untrained Armor")), 0);
  Answer(1);  // Equip anyway
  Equip(plate, true);
  CHECK_EQ(EffectCount(HashStr("Untrained Armor")), 1);
  CHECK_EQ(StatOf("Speed"), speed - 10);
  Answer(0);  // don't cast in it
  CHECK_EQ(EvalCode("\"Fireball\" 3 ^CastAt"), -1);
  Equip(plate, false);
  CHECK_EQ(EffectCount(HashStr("Untrained Armor")), 0);
  CHECK_EQ(StatOf("Speed"), speed);
}

TEST(mage_armor_ends_when_armor_goes_on)
{
  Lenient(true);
  UpdateStat(GetStat("LightArmorTraining"), 1);
  AddEffect(HashStr("Mage Armor"), 0, 0);
  CHECK_EQ(StatOf("AC"), Unarmored() + 3);
  Equip(Add("Leather Armor", 0), true);
  CHECK_EQ(EffectCount(HashStr("Mage Armor")), 0);
  CHECK_EQ(StatOf("AC"), 11 + StatOf("ModDEX"));
}

TEST(item_info_reads_the_data)
{
  u32 dagger = Add("Dagger", "+2");
  char code[64];
  snprintf(code, sizeof code, "%u \"thrown\" ^ItemInfo", dagger);
  CHECK_EQ(EvalCode(code), 20);
  snprintf(code, sizeof code, "%u \"bonus\" ^ItemInfo", dagger);
  CHECK_EQ(EvalCode(code), 2);
  snprintf(code, sizeof code, "%u \"damage\" ^ItemInfo", dagger);
  CHECK_EQ(EvalCode(code), (i32)HashStr("Piercing"));
  snprintf(code, sizeof code, "%u \"versatile\" ^ItemInfo",
      Add("Quarterstaff", 0));
  CHECK_EQ(EvalCode(code), 8);
}

// a weapon's entries come from its data: a versatile weapon's two grips,
// a thrown one's ranged entry; to-hit adds PB when proficient and the bonus
TEST(weapon_entries_from_data)
{
  Lenient(true);
  UpdateStat(GetStat("SimpleWeaponProf"), 1);
  Add("Quarterstaff", "+1");
  Add("Dagger", 0);
  Answer(1);  // the attack list: Quarterstaff (+1) (two-handed)
  Answer(1);  // Roll
  Answer(2);  // Hit
  Answer(1);  // damage: Roll
  RollAs(4);
  RunAttackList(0, 0);
  char want[64];
  snprintf(want, sizeof want, "Quarterstaff (+1) (two-handed): 1d20%+d",
      StatOf("ModSTR") + StatOf("PB") + 1);
  CHECK(Transcript(want));
  CHECK(Transcript("[Dagger] [Dagger (thrown)]"));
}
