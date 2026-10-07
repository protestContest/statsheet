#include "cast.h"
#include "attack.h"
#include "hooks.h"
#include "kit.h"
#include "spells.h"
#include "stats.h"
#include "traps.h"
#include "views.h"
#include "roll.h"

/*
The attack list is offer-driven: "listattacks" fires inside the flow's
freshly-opened context, so descriptions built with ^Format survive through
the menu and the chosen offer runs in the context the flow continues in.
Each callback answers (record, label, description) or 0; the description —
a display address, or 0 for none — says what the attack does ("1d4
Piercing"), shown in the menu's detail column.

The record is DATA, not an action (design.md "Make an attack"), tagged by
its first element:
  {"weapon" kind {num die mod} type}  kind "melee"/"ranged"; no authored
    to-hit — it derives as the damage mod + PB, and the attack's name is
    the offer's label
  {"spell" name}                      the cast-offers flow runs the spell;
    its attack lives in onuse, reached by every cast path
  {"other" [action]}                  the escape hatch: an opaque quote,
    for attacks fitting neither shape (a to-hit that isn't damage + PB)
Data offers are what ^PickAttack can hand a caller to reshape — the point
of the design: True Strike borrows a weapon's dice.
*/

typedef struct {
  u32 type;     // hash: "weapon" / "spell" / "other"
  u32 kind;     // weapon: "melee" / "ranged"
  i32 num, die, mod;  // weapon: the damage group
  u32 dmgType;  // weapon: damage type hash
  u32 spell;    // spell: the spell's name hash
  u8 *action;   // other: the action expression
  u32 label;    // string hash
  u32 desc;     // a string hash, or 0
  void *owner;  // the registering card: current entity when the offer runs
} AttackOffer;

static u32 hWeapon, hSpell, hOther;

// values copied out of the callback's state before it's freed — a record
// list doesn't outlive its CalcState
static bool ParseOffer(CalcState *st, u32 recID, AttackOffer *offer)
{
  if (!hWeapon) {
    hWeapon = HashStr("weapon");
    hSpell = HashStr("spell");
    hOther = HashStr("other");
  }
  i32 *rec = GetList(st, recID);
  Assert(VecCount(rec) >= 2);
  offer->type = (u32)rec[0];
  if (offer->type == hWeapon) {
    Assert(VecCount(rec) == 4);
    offer->kind = (u32)rec[1];
    i32 *group = GetList(st, (u32)rec[2]);
    Assert(VecCount(group) >= 3);
    offer->num = group[0];
    offer->die = group[1];
    offer->mod = group[2];
    offer->dmgType = (u32)rec[3];
  } else if (offer->type == hSpell) {
    offer->spell = (u32)rec[1];
  } else if (offer->type == hOther) {
    offer->action = (u8*)rec[1];
  } else {
    return false;  // a malformed tag drops the offer (the lint sweep flags it)
  }
  return true;
}

// nil owner collects every entry; an item's menu passes itself
static AttackOffer *CollectAttackOffers(void *owner)  // vec; caller frees
{
  AttackOffer *offers = 0;
  // snapshot, like every firing: a callback may register or unregister
  u32 hookId = HashStr("listattacks");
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
    Assert(st.auxTop == 0);

    if (st.top == 3) {
      AttackOffer offer = {0};
      offer.desc = (u32)st.stack[--st.top];
      offer.label = (u32)st.stack[--st.top];
      u32 recID = (u32)st.stack[--st.top];
      offer.owner = entryOwner;
      // same-label offers collapse to one (first wins), as everywhere
      bool dup = false;
      for (u32 i = 0; i < VecCount(offers); i++) {
        if (offers[i].label == offer.label) dup = true;
      }
      if (!dup && ParseOffer(&st, recID, &offer)) VecPush(offers, offer);
    } else {
      Assert(st.top == 1 && st.stack[0] == 0);
      st.top = 0;
    }
    FreeContext(&st);
    SetCurrentEntity(prev);
  }
  FreeVec(snap);
  return offers;
}

bool OffersAttacks(void *owner)
{
  u32 hookId = HashStr("listattacks");
  for (u32 n = 0; n < NumHooks(hookId); n++) {
    if (GetHookOwnerAt(hookId, n) == owner) return true;
  }
  return false;
}

// a weapon offer: the to-hit derives as the damage mod + PB
static void RunWeaponOffer(AttackOffer *offer)
{
  RunAttack(GetString(offer->label), (i16)(offer->mod + StatValue("PB")),
      (i16)offer->num, (i16)offer->die, (i16)offer->mod, offer->dmgType,
      hWeapon, offer->kind);
}

// the offer's card is the current entity while it runs (a wand
// decrementing charges, a spell reading its state)
static void RunAttackOffer(AttackOffer *offer)
{
  void *prev = SetCurrentEntity(offer->owner);
  CalcState st;
  InitCalcState(&st);
  if (offer->type == hWeapon) {
    RunWeaponOffer(offer);
  } else if (offer->type == hSpell) {
    // the cast pays and fires the spell's onuse — the attack lives there
    Cast(GetSpell(offer->spell));
  } else {
    st.pc = offer->action;
    Eval(&st);
  }
  Assert(st.top == 0);
  Assert(st.auxTop == 0);
  FreeContext(&st);
  SetCurrentEntity(prev);
}

/*
2024 Unarmed Strike (the damage option): 1d20 + STR + PB to hit, a flat
1 + STR Bludgeoning on a hit — the zero-dice group. Hardcoded at the
bottom of the action menu's list.
*/
static char *unarmedAttack =
    "{\"Unarmed Strike\" {4 {1 20 ModSTR PB +}} {8 {0 4 ModSTR 1 +}}"
    " \"Bludgeoning\"} ^Attack";

static char *UnarmedDesc(void)
{
  static char buf[24];
  char *cur = NumToString(StatValue("ModSTR") + 1, buf);
  *cur = 0;
  *StrCat(cur, " Bludgeoning") = 0;
  return buf;
}

static void RunUnarmedStrike(void)
{
  CalcState st;
  InitCalcState(&st);
  st.pc = (u8*)unarmedAttack;
  Eval(&st);
  Assert(st.top == 0);
  Assert(st.auxTop == 0);
  FreeContext(&st);
}

static AttackOffer *menuOffers = 0;  // the open list's offers, for [Select]

// [Select] on an attack: whose card is this? (Unarmed Strike has none)
static void AttackListSelect(Menu *menu, i32 index)
{
  if ((u32)index < VecCount(menuOffers)) {
    ShowCardDetail(menuOffers[index].owner);
  }
}

/*
The attack list's menu: the owner's offers (nil: every offer, plus Unarmed
Strike). Returns the pick's index (count for Unarmed Strike), or -1. A
single offer of an item's own picks itself.
*/
static i32 PickAttack(AttackOffer *offers, bool unarmed)
{
  u32 count = VecCount(offers);
  if (count == 1 && !unarmed) return 0;
  if (count == 0 && !unarmed) return -1;
  MenuItem *items = 0;  // vec
  for (u32 i = 0; i < count; i++) {
    MenuItem item = {0};
    item.label = GetString(offers[i].label);
    item.detail = offers[i].desc ? GetString(offers[i].desc) : nil;
    VecPush(items, item);
  }
  if (unarmed) {
    MenuItem item = {0};
    item.label = "Unarmed Strike";
    item.detail = UnarmedDesc();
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
  i32 choice = PickAttack(offers, owner == nil);
  if (choice >= 0 && (u32)choice < VecCount(offers)) RunAttackOffer(&offers[choice]);
  else if (choice >= 0) RunUnarmedStrike();
  FreeVec(offers);
}

static AttackOffer chosenAttack;
static bool chosenUnarmed;

bool ChooseAttack(void)
{
  AttackOffer *offers = CollectAttackOffers(nil);
  i32 choice = PickAttack(offers, true);
  chosenUnarmed = choice >= 0 && (u32)choice == VecCount(offers);
  if (choice >= 0 && !chosenUnarmed) chosenAttack = offers[choice];
  FreeVec(offers);
  return choice >= 0;
}

void RunChosenAttack(void)
{
  if (chosenUnarmed) RunUnarmedStrike();
  else RunAttackOffer(&chosenAttack);
}

/*
<record> ^Attack: the attack flow from {name attackSpec damageSpec type}:
attackSpec is {kind {1 20 toHit}}, damageSpec {kind {num die mod} …} (its
first group is the damage). The attack roll is judged Hit/Miss at the
table, and a hit rolls the damage, a natural 20 doubling its dice.
*/
void TrapAttack(CalcState *state)
{
  Assert(state->top >= 1);
  i32 *rec = GetList(state, state->stack[--state->top]);
  Assert(VecCount(rec) == 4);
  i32 *aspec = GetList(state, rec[1]);
  i32 *dspec = GetList(state, rec[2]);
  Assert(VecCount(aspec) >= 2 && VecCount(dspec) >= 2);
  i32 *hit = GetList(state, aspec[1]);
  i32 *dmg = GetList(state, dspec[1]);
  Assert(VecCount(hit) >= 3 && VecCount(dmg) >= 3);
  RunAttack(GetString((u32)rec[0]), (i16)hit[2], (i16)dmg[0], (i16)dmg[1],
      (i16)dmg[2], (u32)rec[3], HashStr("other"), 0);
}

/*
<type> ^PickAttack: the filtered attack chooser (design.md "Make an
attack"). Collects the listattacks offers of one type, menus them — label
+ description, one match auto-picking as the attack list does — and
returns the chosen record's VALUE unrun: a weapon's {kind {num die mod}
type} for the caller to reshape (True Strike). Defined for "weapon" only;
other types return 0 until a consumer appears. 0 on cancel or when nothing
offers.
*/
void TrapPickAttack(CalcState *state)
{
  Assert(state->top >= 1);
  u32 want = (u32)state->stack[--state->top];

  OpenFlowContext();  // offer descriptions live here, as in the list step
  AttackOffer *all = CollectAttackOffers(nil);
  AttackOffer *offers = 0;
  for (u32 i = 0; i < VecCount(all); i++) {
    if (all[i].type == want) VecPush(offers, all[i]);
  }
  FreeVec(all);

  i32 choice = -1;
  u32 count = VecCount(offers);
  if (count == 1) {
    choice = 0;
  } else if (count > 1) {
    MenuItem *items = 0;
    for (u32 i = 0; i < count; i++) {
      MenuItem item = {0};
      item.label = GetString(offers[i].label);
      item.detail = offers[i].desc ? GetString(offers[i].desc) : nil;
      VecPush(items, item);
    }
    menuOffers = offers;  // [Select] reads the owning card, as in the list
    Menu menu;
    InitMenu(&menu, items, VecCount(items));
    menu.onSelect = AttackListSelect;
    choice = RunMenu(&menu);
    menuOffers = 0;
    FreeVec(items);
  }

  // "weapon" only: a chosen non-weapon returns 0 — a spell value would be a
  // bare name, an other's action couldn't safely outlive this context
  i32 result = 0;
  if (choice >= 0 && offers[choice].type == hWeapon) {
    AttackOffer *o = &offers[choice];
    // built in the CALLING state, so the value outlives this flow context
    i32 *group = 0;
    VecPush(group, o->num);
    VecPush(group, o->die);
    VecPush(group, o->mod);
    i32 *val = 0;
    VecPush(val, (i32)o->kind);
    VecPush(val, (i32)AddList(state, group));
    VecPush(val, (i32)o->dmgType);
    result = (i32)AddList(state, val);
  }
  FreeVec(offers);
  CloseFlowContext();
  state->stack[state->top++] = result;
}
