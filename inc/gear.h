#pragma once
#include "calc.h"
#include "card.h"
#include "instance.h"

/*
Weapon and armor data (gear.c): the `weapon:` and `armor:` text, the magic
bonus of a `+N` variant, and armor's work on the AC inputs while worn.
*/

#define WEAPON_FINESSE     1
#define WEAPON_LIGHT       2
#define WEAPON_HEAVY       4
#define WEAPON_TWO_HANDED  8
#define WEAPON_REACH      16
#define WEAPON_LOADING    32
#define WEAPON_AMMUNITION 64

typedef struct {
  i16 num, die;   // the damage dice; num 0 = a flat die value (the Blowgun's 1)
  u32 type;       // damage type hash
  u32 category;   // "simple" / "martial" / "improvised"
  u16 props;      // WEAPON_*
  i16 versatile;  // the two-handed die size, or 0
  i16 thrown;     // the normal range thrown, or 0
  i16 ranged;     // the normal range of a ranged weapon, or 0 (a melee one)
  u32 mastery;    // its mastery property, capitalized ("Nick"), or 0
} WeaponData;

enum { ARMOR_NONE, ARMOR_LIGHT, ARMOR_MEDIUM, ARMOR_HEAVY, ARMOR_SHIELD };

typedef struct {
  u8 type;      // ARMOR_*
  i16 base;     // armor's base AC, a shield's bonus
  i16 str;      // the STR score it needs, or 0
  bool stealth; // Disadvantage on Stealth checks
} ArmorData;

bool WeaponDataOf(Card *def, WeaponData *w);  // false when the card has none
bool ArmorDataOf(Card *def, ArmorData *a);
i32 MagicBonus(Instance *item);               // the +N of a magic variant, else 0
void ApplyArmor(Instance *item, i32 sign);    // +1 equipped, -1 off
u32 WearingStealthyArmor(void);  // the worn stealth armor's card, or 0
void TrapItemInfo(CalcState *state);          // item field ^ItemInfo -- value
bool ItemIsTool(Card *def);
bool ItemIsMagic(Card *def);  // Magical, or attunable
bool UseTool(Instance *item);                 // the Utilize menu and the check; went ahead
i32 ItemPrice(Card *def, u32 variant);        // a new instance's price, in Gold
bool WeaponMastered(Instance *item);          // its kind's <Name>Mastery stat is set
