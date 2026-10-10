#include "prof.h"
#include "card.h"
#include "gear.h"
#include "stats.h"
#include "ui.h"

static ProfRow *rows = 0;
static u32 version = 0;

char *profKinds[NUM_PROF_KINDS] = {
  "Skill", "Save", "Weapon", "Armor", "Tool", "Language", "Mastery", "Check",
};

// the standard languages: Common (every character's), then the ones
// creation offers two of
char *stdLanguages[NUM_STD_LANGUAGES] = {
  "Common", "Common Sign", "Draconic", "Dwarvish", "Elvish", "Giant", "Gnomish",
  "Goblin", "Halfling", "Orc",
};

i32 ProfKindOf(u32 hash)
{
  for (i32 k = 0; k < NUM_PROF_KINDS; k++) {
    if (HashStr(profKinds[k]) == hash) return k;
  }
  return -1;
}

static ProfRow *FindRow(u32 kind, u32 name)
{
  for (u32 i = 0; i < VecCount(rows); i++) {
    if (rows[i].kind == kind && rows[i].name == name) return &rows[i];
  }
  return nil;
}

i32 RowTier(ProfRow *row)
{
  i32 base = row->exp ? 2 : row->prof ? 1 : 0;
  return Max(0, Min(2, base + row->adj));
}

i32 ProfRowTier(u32 kind, u32 name)
{
  ProfRow *row = FindRow(kind, name);
  return row ? RowTier(row) : 0;
}

// the category rows a weapon's or armor's card data names
static u32 Interned(char *s) { return InternString(s, StrLen(s)); }

/*
The fixed parents (plan.md Stage 16): a weapon's category, an armor's type, a
tool variant's card. Read from the item's card; other kinds have none.
*/
u32 ProfParent(u32 kind, u32 name)
{
  if (kind == PROF_WEAPON) {
    WeaponData w;
    Card *def = FindCard('I', name);
    if (!def || !WeaponDataOf(def, &w)) return 0;
    if (w.category == HashStr("simple")) return Interned("Simple Weapons");
    if (w.category == HashStr("martial")) return Interned("Martial Weapons");
    if (w.category == HashStr("improvised")) return Interned("Improvised Weapons");
    return 0;
  }
  if (kind == PROF_ARMOR) {
    static char *types[] = {nil, "Light Armor", "Medium Armor", "Heavy Armor", "Shields"};
    ArmorData a;
    Card *def = FindCard('I', name);
    if (!def || !ArmorDataOf(def, &a) || a.type == ARMOR_NONE) return 0;
    return Interned(types[a.type]);
  }
  if (kind == PROF_TOOL) {
    for (u32 i = 0; i < NumCardsOfType('I'); i++) {
      Card *c = CardOfTypeAt('I', i);
      if (!ItemIsTool(c)) continue;
      u32 n = 0;
      i32 *variants = CardList(c, HashStr("variants"), &n);
      for (u32 k = 0; k < n; k++) {
        if ((u32)variants[k] == name) return c->id;
      }
    }
  }
  return 0;
}

i32 ProfTier(u32 kind, u32 name)
{
  i32 tier = ProfRowTier(kind, name);
  u32 parent = tier < 2 ? ProfParent(kind, name) : 0;
  return parent ? Max(tier, ProfRowTier(kind, parent)) : tier;
}

// stats whose formulas call ^Prof depend on Proficiencies (the packer adds
// it), so a change recalculates them through it
static void Changed(void)
{
  version++;
  RecalcDependents(GetStat("Proficiencies"));
}

u32 ProfsVersion(void) { return version; }

// a row with no grants and no hand edit goes
static void Prune(ProfRow *row)
{
  if (row->prof || row->exp || row->adj) return;
  VecDelete(rows, (u32)(row - rows));
}

static ProfRow *Row(u32 kind, u32 name)
{
  ProfRow *row = FindRow(kind, name);
  if (row) return row;
  VecPush(rows, ((ProfRow){.kind = (u8)kind, .name = name}));
  return &rows[VecCount(rows) - 1];
}

void GainProf(u32 kind, u32 name, i32 tier, i32 sign)
{
  if (kind >= NUM_PROF_KINDS || tier < 1 || tier > 2) return;
  ProfRow *row = Row(kind, name);
  u8 *count = tier == 2 ? &row->exp : &row->prof;
  if (sign > 0 && *count < 255) (*count)++;
  if (sign < 0 && *count > 0) (*count)--;
  Prune(row);
  Changed();
}

// the hand edit: the offset that makes the row's tier `tier`
void SetProfTier(u32 kind, u32 name, i32 tier)
{
  ProfRow *row = Row(kind, name);
  row->adj = 0;
  row->adj = (i8)(Max(0, Min(2, tier)) - RowTier(row));
  Prune(row);
  Changed();
}

u32 NumProfRows(void) { return VecCount(rows); }
ProfRow *ProfRowAt(u32 i) { return &rows[i]; }

void ClearProfs(void)
{
  FreeVec(rows);
  rows = 0;
  Changed();
}

void RestoreProfRow(ProfRow row)
{
  if (row.kind >= NUM_PROF_KINDS) return;
  *Row(row.kind, row.name) = row;
  Changed();
}

// verbs ------------------------------------------------------------------

static bool PopKind(CalcState *state, u32 hash, u32 *kind)
{
  i32 k = ProfKindOf(hash);
  if (k < 0) {
    AssertMsg(false, "unknown proficiency kind");
    return false;
  }
  *kind = (u32)k;
  return true;
}

// kind name ^Prof -- tier
void TrapProf(CalcState *state)
{
  Assert(state->top >= 2);
  u32 name = (u32)state->stack[--state->top];
  u32 kindHash = (u32)state->stack[--state->top];
  u32 kind;
  state->stack[state->top++] = PopKind(state, kindHash, &kind) ? ProfTier(kind, name) : 0;
}

static void GrantVerb(CalcState *state, i32 sign)
{
  Assert(state->top >= 3);
  i32 tier = state->stack[--state->top];
  u32 name = (u32)state->stack[--state->top];
  u32 kindHash = (u32)state->stack[--state->top];
  u32 kind;
  if (PopKind(state, kindHash, &kind)) GainProf(kind, name, tier, sign);
}

void TrapGainProf(CalcState *state) { GrantVerb(state, 1); }
void TrapLoseProf(CalcState *state) { GrantVerb(state, -1); }

/*
{key value …} ^ItemQuery -- list: the names of the item cards that match, as
^SpellQuery for spells (different keys all hold; a key given again holds for
any of its values). Keys: type (weapon, armor, tool), category (a weapon's
simple/martial/improvised, an armor's light/medium/heavy/shield), parent (a
tool card's name: its variants), tag (in the card's `tags`), mastery (a
weapon's mastery property, capitalized: "Nick"). A tool with variants lists
each variant.
*/
static bool ItemMeets(Card *c, u32 variantOf, u32 key, i32 v)
{
  WeaponData w;
  ArmorData a;
  bool weapon = WeaponDataOf(c, &w);
  bool armor = ArmorDataOf(c, &a) && a.type != ARMOR_NONE;
  if (key == HashStr("type")) {
    if ((u32)v == HashStr("weapon")) return weapon;
    if ((u32)v == HashStr("armor")) return armor;
    if ((u32)v == HashStr("tool")) return ItemIsTool(c);
    return false;
  }
  if (key == HashStr("category")) {
    static char *types[] = {nil, "light", "medium", "heavy", "shield"};
    if (weapon && w.category == (u32)v) return true;
    return armor && HashStr(types[a.type]) == (u32)v;
  }
  if (key == HashStr("parent")) return variantOf && variantOf == (u32)v;
  if (key == HashStr("mastery")) return weapon && w.mastery == (u32)v;
  if (key == HashStr("tag")) {
    u32 n = 0;
    i32 *tags = CardList(c, HashStr("tags"), &n);
    for (u32 k = 0; k < n; k++) {
      if (tags[k] == v) return true;
    }
  }
  return false;
}

typedef struct { u32 key; i32 value; } ItemCond;

static bool AllMeet(Card *c, u32 variantOf, ItemCond *conds, u32 n)
{
  for (u32 i = 0; i < n; i++) {
    bool seen = false, any = false;
    for (u32 k = 0; k < i; k++) seen = seen || conds[k].key == conds[i].key;
    if (seen) continue;  // checked with the key's first value
    for (u32 k = i; k < n && !any; k++) {
      if (conds[k].key == conds[i].key) any = ItemMeets(c, variantOf, conds[k].key, conds[k].value);
    }
    if (!any) return false;
  }
  return true;
}

void TrapItemQuery(CalcState *state)
{
  Assert(state->top >= 1);
  i32 *query = GetList(state, state->stack[--state->top]);
  ItemCond conds[16];
  u32 numConds = 0;
  for (u32 i = 0; i + 1 < VecCount(query); i += 2) {
    u32 key = (u32)query[i];
    if (key != HashStr("type") && key != HashStr("category") && key != HashStr("parent")
        && key != HashStr("tag") && key != HashStr("mastery")) {
      Alert("^ItemQuery: unknown key");
      continue;
    }
    if (numConds < ArrayCount(conds)) conds[numConds++] = (ItemCond){key, query[i + 1]};
  }
  i32 *found = 0;
  VecMakeRoom(found, 1);
  for (u32 i = 0; i < NumCardsOfType('I'); i++) {
    Card *c = CardOfTypeAt('I', i);
    u32 n = 0;
    i32 *variants = ItemIsTool(c) ? CardList(c, HashStr("variants"), &n) : nil;
    if (!n) {
      if (AllMeet(c, 0, conds, numConds)) VecPush(found, (i32)c->id);
      continue;
    }
    if (!AllMeet(c, c->id, conds, numConds)) continue;
    for (u32 k = 0; k < n; k++) VecPush(found, variants[k]);
  }
  state->stack[state->top++] = (i32)AddList(state, found);
}
