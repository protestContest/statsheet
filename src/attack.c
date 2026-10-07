#include "cast.h"
#include "attack.h"
#include "combat.h"
#include "gear.h"
#include "hooks.h"
#include "item.h"
#include "kit.h"
#include "spells.h"
#include "ui.h"
#include "stats.h"
#include "traps.h"
#include "views.h"
#include "roll.h"

/*
The attack list (model.md "Attacks"): an entry for each carried weapon, built
from its `weapon:` data (one per grip for versatile, a ranged entry for a
thrown melee weapon), the cards' attack.list offers, Unarmed Strike, and the
Grapple and Shove reminders.

An attack.list offer is `{label action detail enabled}` (card authoring.md
§E.2), its action a quote (run as the offering card) or an attack record
(§E.5), copied out here since a record doesn't outlive its callback:

  {"weapon" item ability kind {num die type} …}  a weapon attack; the engine
      adds the ability modifier, PB when proficient, and the magic bonus
  {"attack" name kind toHit {num die mod type} …} any other attack
  {"spell" "Name"}                                the cast; its onuse attacks
*/

enum { REC_NONE, REC_WEAPON, REC_ATTACK, REC_SPELL };

typedef struct {
  u8 type;          // REC_*
  u32 item;         // weapon: the instance id
  u32 ability;      // weapon: "STR"…
  u32 kind;         // "melee" / "ranged"
  u32 name;         // attack: the attack's name
  i16 toHit;        // attack
  u32 spell;        // spell
  DamageGroup groups[6];
  u32 numGroups;
} AttackRecord;

typedef struct {
  char label[32];
  char detail[24];
  bool enabled;
  void *owner;      // the offering card (a weapon's entries: the item)
  u8 *action;       // a quote offer's action, or nil
  AttackRecord rec;
  void (*builtin)(void);  // Unarmed Strike, Grapple, Shove
} AttackOffer;

static void CopyText(char *dst, u32 size, char *src)
{
  u32 n = 0;
  for (; src && src[n] && n < size - 1; n++) dst[n] = src[n];
  dst[n] = 0;
}

static i32 AbilityMod(u32 ability)
{
  char name[8] = "Mod";
  StrAppend(name + 3, name + sizeof name - 1, GetString(ability));
  return StatValue(name);
}

static bool Proficient(u32 category)
{
  if (category == HashStr("simple")) return StatValue("SimpleWeaponProf") > 0;
  if (category == HashStr("martial")) return StatValue("MartialWeaponProf") > 0;
  return StatValue("ImprovisedWeaponProf") > 0;
}

// a weapon's default ability: STR for melee (thrown too), DEX for ranged,
// the better for finesse
static u32 WeaponAbility(WeaponData *w, bool ranged)
{
  u32 str = HashStr("STR"), dex = HashStr("DEX");
  if (w->props & WEAPON_FINESSE) return AbilityMod(dex) > AbilityMod(str) ? dex : str;
  return ranged && w->ranged ? dex : str;
}

/*
A weapon record as an attack: to-hit is the ability modifier, PB when
proficient, and the magic bonus; the first group adds the modifier and the
bonus (a flat damage number becomes its modifier); Heavy gives Disadvantage
under 13 in the attack's ability.
*/
static void WeaponSpec(AttackRecord *rec, AttackSpec *a, char *name)
{
  Instance *item = InstanceById(rec->item);
  WeaponData w = {0};
  if (item) WeaponDataOf(item->def, &w);
  i32 bonus = MagicBonus(item);
  i32 mod = AbilityMod(rec->ability);
  a->name = name;
  a->toHit = (i16)(mod + (item && Proficient(w.category) ? StatValue("PB") : 0) + bonus);
  a->attackType = HashStr("weapon");
  a->attackKind = rec->kind;
  a->weapon = rec->item;
  a->ability = rec->ability;
  bool ranged = rec->kind == HashStr("ranged");
  a->disadvantage = (w.props & WEAPON_HEAVY)
      && StatValue(ranged ? "DEX" : "STR") < 13;
  a->numGroups = rec->numGroups;
  for (u32 i = 0; i < rec->numGroups; i++) a->groups[i] = rec->groups[i];
  if (a->numGroups) {
    DamageGroup *g = &a->groups[0];
    g->mod = (i16)(g->mod + mod + bonus);
    if (g->num == 0) {  // a flat number: no die
      g->mod = (i16)(g->mod + g->die);
      g->die = 0;
    }
  }
}

// "1d8+3 Slashing" for the menu's detail column
static void DescribeWeapon(AttackRecord *rec, char *out, u32 size)
{
  AttackSpec a = {0};
  WeaponSpec(rec, &a, "");
  DamageGroup *g = &a.groups[0];
  char *end = out + size - 1;
  char *c = out;
  if (g->num) {
    c = NumToString(g->num, c);
    c = StrAppend(c, end, "d");
    c = NumToString(g->die, c);
    if (g->mod) {
      if (g->mod > 0) c = StrAppend(c, end, "+");
      c = NumToString(g->mod, c);
    }
  } else {
    c = NumToString(g->mod, c);
  }
  c = StrAppend(c, end, " ");
  StrAppend(c, end, GetString(g->type));
}

// a weapon entry: the item, a grip's dice, its kind and the label's suffix
static void PushWeaponEntry(AttackOffer **offers, Item *item, WeaponData *w,
    i16 die, bool ranged, char *suffix)
{
  AttackOffer o = {0};
  o.enabled = true;
  o.owner = item;
  o.rec.type = REC_WEAPON;
  o.rec.item = item->id;
  o.rec.ability = WeaponAbility(w, ranged);
  o.rec.kind = HashStr(ranged ? "ranged" : "melee");
  o.rec.groups[0] = (DamageGroup){w->num, die, 0, w->type};
  o.rec.numGroups = 1;
  char *end = o.label + sizeof o.label - 1;
  char *c = StrAppend(o.label, end, GetString(item->def->id));
  if (item->variant) {
    c = StrAppend(c, end, " (");
    c = StrAppend(c, end, GetString(item->variant));
    c = StrAppend(c, end, ")");
  }
  StrAppend(c, end, suffix);
  for (u32 i = 0; i < VecCount(*offers); i++) {
    if (StrEq((*offers)[i].label, o.label)) return;  // a second Dagger: one entry
  }
  DescribeWeapon(&o.rec, o.detail, sizeof o.detail);
  VecPush(*offers, o);
}

static void CollectWeapons(AttackOffer **offers, void *owner)
{
  for (u32 i = 0; i < NumItems(); i++) {
    Item *item = ItemAt(i);
    WeaponData w;
    if (item->removing || (owner && item != owner) || !WeaponDataOf(item->def, &w)) continue;
    if (w.ranged) {
      PushWeaponEntry(offers, item, &w, w.die, true, "");
      continue;
    }
    PushWeaponEntry(offers, item, &w, w.die, false, "");
    if (w.versatile) PushWeaponEntry(offers, item, &w, w.versatile, false, " (two-handed)");
    if (w.thrown) PushWeaponEntry(offers, item, &w, w.die, true, " (thrown)");
  }
}

// a record list into a struct; false for a malformed one
static bool ParseRecord(CalcState *st, i32 id, AttackRecord *rec)
{
  i32 *r = GetList(st, (u32)id);
  if (VecCount(r) < 2) return false;
  *rec = (AttackRecord){0};
  u32 tag = (u32)r[0];
  u32 first = 0;
  if (tag == HashStr("weapon") && VecCount(r) >= 4) {
    rec->type = REC_WEAPON;
    rec->item = (u32)r[1];
    rec->ability = (u32)r[2];
    rec->kind = (u32)r[3];
    first = 4;
  } else if (tag == HashStr("attack") && VecCount(r) >= 4) {
    rec->type = REC_ATTACK;
    rec->name = (u32)r[1];
    rec->kind = (u32)r[2];
    rec->toHit = (i16)r[3];
    first = 4;
  } else if (tag == HashStr("spell")) {
    rec->type = REC_SPELL;
    rec->spell = (u32)r[1];
    return true;
  } else {
    return false;
  }
  for (u32 i = first; i < VecCount(r) && rec->numGroups < ArrayCount(rec->groups); i++) {
    i32 *g = GetList(st, (u32)r[i]);
    DamageGroup *d = &rec->groups[rec->numGroups++];
    // weapon groups are {num die type}; attack groups {num die mod type}
    bool weapon = rec->type == REC_WEAPON;
    if (VecCount(g) < (weapon ? 3u : 4u)) return false;
    *d = (DamageGroup){(i16)g[0], (i16)g[1], weapon ? 0 : (i16)g[2], (u32)g[weapon ? 2 : 3]};
  }
  return true;
}

static void CollectListOffers(AttackOffer **offers, void *owner)
{
  u32 hookId = HashStr("attack.list");
  HookSnap *snap = SnapshotHookVec(hookId);
  for (u32 n = 0; n < VecCount(snap); n++) {
    void *entryOwner = snap[n].owner;
    if (owner && entryOwner != owner) continue;
    if (!HookStillLive(hookId, snap[n].code, entryOwner)) continue;
    void *prev = SetCurrentEntity(entryOwner);
    CalcState st;
    InitCalcState(&st);
    st.pc = snap[n].code;
    Eval(&st);
    Assert(st.top == 1 && st.auxTop == 0);
    i32 *list = st.stack[0] ? GetList(&st, (u32)st.stack[0]) : nil;
    for (u32 i = 0; i < VecCount(list); i++) {
      i32 *rec = GetList(&st, (u32)list[i]);
      if (VecCount(rec) < 2) continue;
      AttackOffer o = {0};
      o.owner = entryOwner;
      CopyText(o.label, sizeof o.label, GetString((u32)rec[0]));
      if (VecCount(rec) >= 3 && rec[2] && LookupString((u32)rec[2])) {
        CopyText(o.detail, sizeof o.detail, GetString((u32)rec[2]));
      }
      o.enabled = VecCount(rec) < 4 || rec[3];
      if (IsQuote(rec[1])) o.action = (u8*)rec[1];
      else if (!ParseRecord(&st, rec[1], &o.rec)) continue;
      // same-label offers collapse to one (first wins), as everywhere
      bool dup = false;
      for (u32 k = 0; k < VecCount(*offers); k++) dup = dup || StrEq((*offers)[k].label, o.label);
      if (!dup) VecPush(*offers, o);
    }
    st.top = 0;
    FreeContext(&st);
    SetCurrentEntity(prev);
  }
  FreeVec(snap);
}

// 2024 Unarmed Strike's damage option: STR + PB to hit, 1 + STR Bludgeoning
static void RunUnarmedStrike(void)
{
  AttackSpec a = {0};
  a.name = "Unarmed Strike";
  a.toHit = (i16)(StatValue("ModSTR") + StatValue("PB"));
  a.attackType = HashStr("unarmed");
  a.attackKind = HashStr("melee");
  a.ability = HashStr("STR");
  a.groups[0] = (DamageGroup){0, 0, (i16)(1 + StatValue("ModSTR")), HashStr("Bludgeoning")};
  a.numGroups = 1;
  RunAttackSpec(&a);
}

static void GrappleShove(char *what)
{
  static char msg[96];
  char *end = msg + sizeof msg - 1;
  char *c = StrAppend(msg, end, what);
  c = StrAppend(c, end, ": the target makes a STR or DEX save (its choice), DC ");
  *NumToString(8 + StatValue("ModSTR") + StatValue("PB"), c) = 0;
  Alert(msg);
}

static void RunGrapple(void) { GrappleShove("Grapple"); }
static void RunShove(void) { GrappleShove("Shove"); }

static void PushBuiltin(AttackOffer **offers, char *label, char *detail, void (*fn)(void))
{
  AttackOffer o = {0};
  o.enabled = true;
  o.builtin = fn;
  CopyText(o.label, sizeof o.label, label);
  CopyText(o.detail, sizeof o.detail, detail);
  VecPush(*offers, o);
}

// nil owner: the full list (weapons, offers, the built-ins); an item's menu
// passes the item for its own entries
static AttackOffer *CollectAttackOffers(void *owner)  // vec; caller frees
{
  AttackOffer *offers = 0;
  CollectWeapons(&offers, owner);
  CollectListOffers(&offers, owner);
  if (!owner) {
    char unarmed[16];
    char *c = NumToString(1 + StatValue("ModSTR"), unarmed);
    StrAppend(c, unarmed + sizeof unarmed - 1, " Bludgeoning");
    PushBuiltin(&offers, "Unarmed Strike", unarmed, RunUnarmedStrike);
    PushBuiltin(&offers, "Grapple", nil, RunGrapple);
    PushBuiltin(&offers, "Shove", nil, RunShove);
  }
  return offers;
}

bool OffersAttacks(void *owner)
{
  Item *item = ItemForEntity(owner);
  WeaponData w;
  if (item && WeaponDataOf(item->def, &w)) return true;
  u32 hookId = HashStr("attack.list");
  for (u32 n = 0; n < NumHooks(hookId); n++) {
    if (GetHookOwnerAt(hookId, n) == owner) return true;
  }
  return false;
}

static i32 RunRecord(AttackRecord *rec, char *label)
{
  if (rec->type == REC_SPELL) {
    Card *spell = GetSpell(rec->spell);
    return spell ? (Cast(spell) >= 0 ? 1 : -1) : -1;
  }
  AttackSpec a = {0};
  if (rec->type == REC_WEAPON) {
    WeaponSpec(rec, &a, label);
  } else {
    a.name = label;
    a.toHit = rec->toHit;
    a.attackType = HashStr("other");
    a.attackKind = rec->kind;
    a.numGroups = rec->numGroups;
    for (u32 i = 0; i < rec->numGroups; i++) a.groups[i] = rec->groups[i];
  }
  return RunAttackSpec(&a);
}

// the offering card is the current entity while its offer runs (a wand
// decrementing charges, a spell reading its state)
static void RunAttackOffer(AttackOffer *o)
{
  if (o->builtin) { o->builtin(); return; }
  void *prev = SetCurrentEntity(o->owner);
  if (o->action) {
    CalcState st;
    InitCalcState(&st);
    st.pc = o->action;
    Eval(&st);
    Assert(st.top == 0 && st.auxTop == 0);
    FreeContext(&st);
  } else {
    RunRecord(&o->rec, o->label);
  }
  SetCurrentEntity(prev);
}

static AttackOffer *menuOffers = 0;  // the open list's offers, for [Select]

static void AttackListSelect(Menu *menu, i32 index)
{
  if (menuOffers && menuOffers[index].owner) ShowCardDetail(menuOffers[index].owner);
}

// the menu over the offers; -1 on [B]. A single offer of an item's own
// picks itself.
static i32 PickFrom(AttackOffer *offers, bool single)
{
  u32 count = VecCount(offers);
  if (count == 0) return -1;
  if (count == 1 && single) return 0;
  MenuItem *items = 0;  // vec
  for (u32 i = 0; i < count; i++) {
    MenuItem item = {0};
    item.label = offers[i].label;
    item.detail = offers[i].detail[0] ? offers[i].detail : nil;
    item.disabled = !offers[i].enabled;
    VecPush(items, item);
  }
  menuOffers = offers;
  Menu menu;
  InitMenu(&menu, items, VecCount(items));
  menu.onSelect = AttackListSelect;
  i32 choice = RunMenu(&menu);
  menuOffers = 0;
  FreeVec(items);
  return choice;
}

void RunAttackList(void *owner)
{
  AttackOffer *offers = CollectAttackOffers(owner);
  i32 choice = PickFrom(offers, owner != nil);
  if (choice >= 0) RunAttackOffer(&offers[choice]);
  FreeVec(offers);
}

static AttackOffer chosenAttack;

bool ChooseAttack(void)
{
  AttackOffer *offers = CollectAttackOffers(nil);
  i32 choice = PickFrom(offers, false);
  if (choice >= 0) chosenAttack = offers[choice];
  FreeVec(offers);
  return choice >= 0;
}

// an attack outside the turn takes the Action (in combat mode)
void RunChosenAttack(void)
{
  BeginEntry(HashStr("Action"));
  RunAttackOffer(&chosenAttack);
  EndEntry();
}

// record ^Attack -- verdict
void TrapAttack(CalcState *state)
{
  Assert(state->top >= 1);
  i32 id = state->stack[--state->top];
  AttackRecord rec;
  i32 verdict = -1;
  if (ParseRecord(state, id, &rec)) {
    char *label = rec.type == REC_ATTACK ? GetString(rec.name) : nil;
    Instance *item = rec.type == REC_WEAPON ? InstanceById(rec.item) : nil;
    if (item) label = GetString(item->def->id);
    verdict = RunRecord(&rec, label ? label : "Attack");
  }
  state->stack[state->top++] = verdict;
}

/*
"weapon" ^PickAttack -- record: choose one of your weapons' entries and get
its record unrun, for a spell to reshape (True Strike, Shillelagh); 0 on
cancel or when you carry no weapon.
*/
void TrapPickAttack(CalcState *state)
{
  Assert(state->top >= 1);
  state->top--;  // "weapon": the only kind with records to reshape
  AttackOffer *offers = 0;
  CollectWeapons(&offers, nil);
  i32 choice = PickFrom(offers, true);
  i32 result = 0;
  if (choice >= 0) {
    AttackRecord *r = &offers[choice].rec;
    i32 *group = 0;
    VecPush(group, r->groups[0].num);
    VecPush(group, r->groups[0].die);
    VecPush(group, (i32)r->groups[0].type);
    i32 *val = 0;
    VecPush(val, (i32)HashStr("weapon"));
    VecPush(val, (i32)r->item);
    VecPush(val, (i32)r->ability);
    VecPush(val, (i32)r->kind);
    VecPush(val, (i32)AddList(state, group));
    result = (i32)AddList(state, val);
  }
  FreeVec(offers);
  state->stack[state->top++] = result;
}
