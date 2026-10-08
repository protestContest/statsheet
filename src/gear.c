#include "gear.h"
#include "card.h"
#include "effect.h"
#include "item.h"
#include "kit.h"
#include "roll.h"
#include "stats.h"
#include "ui.h"
#include "views.h"

/*
Weapons and armor are data (model.md "Equipment"; card authoring.md §E.6,
§E.7): the `weapon:` and `armor:` text, parsed here on demand. A `+1`…`+3`
variant is the magic bonus.
*/

static u32 hWeaponKey, hArmorKey;

static void InitKeys(void)
{
  if (hWeaponKey) return;
  hWeaponKey = HashStr("weapon");
  hArmorKey = HashStr("armor");
}

static char *SkipSpaces(char *p)
{
  while (*p == ' ') p++;
  return p;
}

// the word at p (up to a space, '(' or the end) as a hash; *len its length
static u32 WordHash(char *p, u32 *len)
{
  u32 n = 0;
  while (p[n] && p[n] != ' ' && p[n] != '(') n++;
  *len = n;
  return InternString(p, n);
}

static i32 Number(char **p)
{
  i32 n = 0;
  while (**p >= '0' && **p <= '9') n = n*10 + (*(*p)++ - '0');
  return n;
}

// "NdM" or a flat "N" (num 0, die N)
static void Dice(char **p, i16 *num, i16 *die)
{
  i32 a = Number(p);
  if (**p == 'd') {
    (*p)++;
    *num = (i16)a;
    *die = (i16)Number(p);
  } else {
    *num = 0;
    *die = (i16)a;
  }
}

bool WeaponDataOf(Card *def, WeaponData *w)
{
  InitKeys();
  char *text = def ? CardCode(def, hWeaponKey) : nil;
  if (!text) return false;
  *w = (WeaponData){0};
  char *p = SkipSpaces(text);
  Dice(&p, &w->num, &w->die);
  u32 len;
  p = SkipSpaces(p);
  w->type = WordHash(p, &len);
  p = SkipSpaces(p + len);
  w->category = WordHash(p, &len);
  p += len;
  for (p = SkipSpaces(p); *p; p = SkipSpaces(p)) {
    u32 word = WordHash(p, &len);
    p += len;
    i16 a = 0, b = 0;
    if (*p == '(') {
      p++;
      if (word == HashStr("versatile")) {
        Dice(&p, &a, &b);
        w->versatile = b;
      } else if (word == HashStr("mastery")) {
        char name[12];
        u32 n = 0;
        for (; *p && *p != ')' && n < sizeof name - 1; p++) {
          name[n] = n == 0 && *p >= 'a' && *p <= 'z' ? *p - 32 : n && *p >= 'A' && *p <= 'Z' ? *p + 32 : *p;
          n++;
        }
        w->mastery = InternString(name, n);
      } else {
        a = (i16)Number(&p);
        if (*p == '/') { p++; Number(&p); }
        if (word == HashStr("thrown")) w->thrown = a;
        if (word == HashStr("ranged")) w->ranged = a;
      }
      while (*p && *p != ')') p++;
      if (*p == ')') p++;
    } else if (word == HashStr("thrown")) {
      w->thrown = -1;  // a ranged weapon you throw: its range is ranged's
    }
    if (word == HashStr("finesse")) w->props |= WEAPON_FINESSE;
    if (word == HashStr("light")) w->props |= WEAPON_LIGHT;
    if (word == HashStr("heavy")) w->props |= WEAPON_HEAVY;
    if (word == HashStr("two-handed")) w->props |= WEAPON_TWO_HANDED;
    if (word == HashStr("reach")) w->props |= WEAPON_REACH;
    if (word == HashStr("loading")) w->props |= WEAPON_LOADING;
    if (word == HashStr("ammunition")) w->props |= WEAPON_AMMUNITION;
  }
  if (w->thrown < 0) w->thrown = w->ranged;
  return true;
}

bool ArmorDataOf(Card *def, ArmorData *a)
{
  InitKeys();
  char *text = def ? CardCode(def, hArmorKey) : nil;
  if (!text) return false;
  *a = (ArmorData){0};
  char *p = SkipSpaces(text);
  u32 len;
  u32 type = WordHash(p, &len);
  a->type = type == HashStr("light") ? ARMOR_LIGHT : type == HashStr("medium") ? ARMOR_MEDIUM
          : type == HashStr("heavy") ? ARMOR_HEAVY : ARMOR_SHIELD;
  p = SkipSpaces(p + len);
  a->base = (i16)Number(&p);
  for (p = SkipSpaces(p); *p; p = SkipSpaces(p)) {
    u32 word = WordHash(p, &len);
    p = SkipSpaces(p + len);
    if (word == HashStr("str")) a->str = (i16)Number(&p);
    if (word == HashStr("stealth")) a->stealth = true;
  }
  return true;
}

// the `+N` of a magic variant ("+1"), else 0
i32 MagicBonus(Instance *item)
{
  char *v = item && item->variant ? GetString(item->variant) : nil;
  if (!v || v[0] != '+' || v[1] < '1' || v[1] > '9' || v[2]) return 0;
  return v[1] - '0';
}

static void Shift(char *stat, i32 delta)
{
  Stat *s = GetStat(stat);
  UpdateStat(s, StatEffective(s) + delta);
}

static char *trainingStats[] = {
  nil, "LightArmorTraining", "MediumArmorTraining", "HeavyArmorTraining", "ShieldTraining",
};

/*
Armor at work (sign +1 as it's equipped, -1 as it comes off), all deltas so
the order of equips never matters: armor sets ArmorBase (from 10) and
ArmorDexCap (from 99: light keeps it, medium 2, heavy 0) and ArmorType; a
shield adds to ACBonus and WieldingShield. Under the STR score Speed drops
by 10, and untrained armor brings the Untrained Armor effect.
*/
void ApplyArmor(Instance *item, i32 sign)
{
  ArmorData a;
  if (!ArmorDataOf(item->def, &a)) return;
  i32 bonus = MagicBonus(item);
  if (a.type == ARMOR_SHIELD) {
    Shift("ACBonus", sign * (a.base + bonus));
    Shift("WieldingShield", sign);
  } else {
    Shift("ArmorBase", sign * (a.base + bonus - 10));
    Shift("ArmorDexCap", sign * (a.type == ARMOR_MEDIUM ? 2 - 99 : a.type == ARMOR_HEAVY ? -99 : 0));
    Shift("ArmorType", sign * a.type);
  }
  if (sign > 0) {
    if (a.str && StatValue("STR") < a.str) {
      Shift("SpeedBonus", -10);
      item->flags |= INST_SLOWED;
    }
    if (!StatValue(trainingStats[a.type])) AddEffect(HashStr("Untrained Armor"), 0, item->id);
  } else {
    if (item->flags & INST_SLOWED) {
      Shift("SpeedBonus", 10);
      item->flags &= ~INST_SLOWED;
    }
    for (u32 i = 0; i < NumInstances(); i++) {
      Instance *e = InstanceAt(i);
      if (e->def->type == 'E' && e->source == item->id && !e->removing
          && e->def->id == HashStr("Untrained Armor")) {
        RemoveEffectInstance(e);
        break;
      }
    }
  }
}

// a worn armor or shield with the stealth property: Disadvantage on Stealth
u32 WearingStealthyArmor(void)
{
  for (u32 i = 0; i < NumItems(); i++) {
    Item *item = ItemAt(i);
    ArmorData a;
    if ((item->flags & INST_EQUIPPED) && ArmorDataOf(item->def, &a) && a.stealth) return item->def->id;
  }
  return 0;
}

static char *armorWords[] = {"", "light", "medium", "heavy", "shield"};

/*
item field ^ItemInfo -- value: the item's card data (card authoring.md
§H.11). The item is an instance id ("Weapon" ^Context, ^Self); 0 reads 0.
*/
void TrapItemInfo(CalcState *state)
{
  Assert(state->top >= 2);
  u32 field = (u32)state->stack[--state->top];
  Instance *item = InstanceById((u32)state->stack[--state->top]);
  i32 v = 0;
  WeaponData w;
  ArmorData a;
  bool weapon = item && WeaponDataOf(item->def, &w);
  bool armor = item && ArmorDataOf(item->def, &a);
  if (!item) {
    v = 0;
  } else if (field == HashStr("name")) {
    v = (i32)item->def->id;
  } else if (field == HashStr("category")) {
    v = weapon ? (i32)w.category : armor ? (i32)HashStr(armorWords[a.type]) : 0;
  } else if (field == HashStr("bonus")) {
    v = MagicBonus(item);
  } else if (field == HashStr("ac")) {
    v = armor ? a.base + MagicBonus(item) : 0;
  } else if (field == HashStr("price")) {
    v = (i32)item->price;
  } else if (field == HashStr("mastered")) {
    v = weapon && WeaponMastered(item);
  } else if (weapon) {
    if (field == HashStr("mastery")) v = (i32)w.mastery;
    else if (field == HashStr("damage")) v = (i32)w.type;
    else if (field == HashStr("versatile")) v = w.versatile;
    else if (field == HashStr("thrown")) v = w.thrown;
    else if (field == HashStr("ranged")) v = w.ranged;
    else if (field == HashStr("finesse")) v = (w.props & WEAPON_FINESSE) != 0;
    else if (field == HashStr("light")) v = (w.props & WEAPON_LIGHT) != 0;
    else if (field == HashStr("heavy")) v = (w.props & WEAPON_HEAVY) != 0;
    else if (field == HashStr("two-handed")) v = (w.props & WEAPON_TWO_HANDED) != 0;
    else if (field == HashStr("reach")) v = (w.props & WEAPON_REACH) != 0;
    else if (field == HashStr("loading")) v = (w.props & WEAPON_LOADING) != 0;
    else if (field == HashStr("ammunition")) v = (w.props & WEAPON_AMMUNITION) != 0;
  }
  state->stack[state->top++] = v;
}

// the mastery of a weapon's kind: its card's name, spaces and hyphens
// removed, plus "Mastery" (DaggerMastery), set above 0
bool WeaponMastered(Instance *item)
{
  char stat[40];
  u32 k = 0;
  for (char *c = GetString(item->def->id); *c && k < sizeof stat - 8; c++) {
    if (*c != ' ' && *c != '-' && *c != '\'') stat[k++] = *c;
  }
  StrAppend(stat + k, stat + sizeof stat - 1, "Mastery");
  return StatExists(stat) && StatValue(stat) > 0;
}

/*
A tool (card authoring.md §E.8): `tool: DEX {"Write text…" 15} …`, the
ability then Utilize entries. Its Use offers the entries and rolls the check:
the ability modifier, plus PB with the tool's `…Prof` (a variant's name for a
tool with variants: LuteProf). The check's Skill is that name.
*/
bool ItemIsTool(Card *def)
{
  return def && CardCode(def, HashStr("tool")) != nil;
}

// a magic item: the Magical category, or one that takes attunement (the
// Action's Magic uses these; the rest are Utilize's)
bool ItemIsMagic(Card *def)
{
  return CardStringHash(def, HashStr("category")) == HashStr("Magical")
      || (ItemFlags(def) & ITEM_ATTUNABLE);
}

bool UseTool(Instance *item)
{
  char *p = SkipSpaces(CardCode(item->def, HashStr("tool")));
  u32 len;
  u32 ability = WordHash(p, &len);
  p += len;
  char *labels[8];
  i32 dcs[8];
  u32 n = 0;
  while (n < 8) {  // {"label" DC} entries
    while (*p && *p != '{') p++;
    if (!*p) break;
    while (*p && *p != '"') p++;
    char *start = ++p;
    while (*p && *p != '"') p++;
    labels[n] = GetString(InternString(start, (u32)(p - start)));
    p++;
    p = SkipSpaces(p);
    dcs[n++] = Number(&p);
  }
  i32 pick = 0;
  if (n > 1) {
    MenuItem items[8] = {0};
    for (u32 i = 0; i < n; i++) items[i].label = labels[i];
    Menu menu;
    InitMenuTitled(&menu, "Utilize", items, n);
    pick = RunMenu(&menu);
    if (pick < 0) return false;
  }
  char *name = GetString(item->variant ? item->variant : item->def->id);
  char prof[40];
  u32 k = 0;
  for (char *c = name; *c && k < sizeof prof - 5; c++) {
    if (*c != ' ' && *c != '\'' && *c != '-') prof[k++] = *c;
  }
  StrAppend(prof + k, prof + sizeof prof - 1, "Prof");
  char mod[8] = "Mod";
  StrAppend(mod + 3, mod + sizeof mod - 1, GetString(ability));
  Stat *profStat = GetStat(prof);
  i32 bonus = StatValue(mod) + (profStat && StatEffective(profStat) > 0 ? StatValue("PB") : 0);
  return ToolRoll(name, HashStr(name), ability, (i16)bonus, n ? dcs[pick] : 0, n ? labels[pick] : nil) >= 0;
}

/*
An item's price: its `price`, or the entry for its variant in a price list;
a `+N` magic variant's comes from its rarity (weapons and shields +1
uncommon, +2 rare, +3 very rare; armor one step rarer).
*/
i32 ItemPrice(Card *def, u32 variant)
{
  static const i32 rarity[] = {100, 400, 4000, 40000, 200000};
  Instance probe = {0};
  probe.def = def;
  probe.variant = variant;
  i32 bonus = MagicBonus(&probe);
  if (bonus) {
    ArmorData a;
    bool armor = ArmorDataOf(def, &a) && a.type != ARMOR_SHIELD;
    return rarity[Min(4, bonus + (armor ? 1 : 0))];
  }
  u32 n;
  i32 *prices = CardList(def, HashStr("price"), &n);
  if (prices) {
    u32 nv;
    i32 *variants = CardList(def, HashStr("variants"), &nv);
    for (u32 i = 0; i < nv && i < n; i++) {
      if ((u32)variants[i] == variant) return prices[i];
    }
    return n ? prices[0] : 0;
  }
  return CardInt(def, HashStr("price"), 0);
}
