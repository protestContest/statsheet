#include "attack.h"
#include "hooks.h"
#include "kit.h"
#include "stats.h"
#include "traps.h"
#include "views.h"

/*
The attack list is offer-driven: "listattacks" fires inside the flow's
freshly-opened context, so descriptions built with ^Format survive through
the menu and the chosen action runs in the context the flow continues in.
Each callback answers (action, label, description) or 0; the description —
a display address, or 0 for none — says what the attack does ("1d4
Piercing"), shown in the menu's detail column.
*/

typedef struct {
  u8 *action;
  u32 label;    // string hash
  char *desc;   // display address, or nil
  void *owner;  // the registering card: current entity when the action runs
} AttackOffer;

// nil owner collects every entry; an item's menu passes itself
static AttackOffer *CollectAttackOffers(void *owner)  // vec; caller frees
{
  AttackOffer *offers = 0;
  // snapshot, like every firing: a callback may register or unregister
  HookSnap *snap = SnapshotHookVec(HashStr("listattacks"));
  for (u32 n = 0; n < VecCount(snap); n++) {
    void *entryOwner = snap[n].owner;
    if (owner && entryOwner != owner) continue;

    void *prev = SetCurrentEntity(entryOwner);
    CalcState st;
    InitCalcState(&st);
    st.pc = snap[n].code;
    Eval(&st);

    if (st.top == 3) {
      AttackOffer offer;
      offer.desc = (char*)st.stack[--st.top];
      offer.label = (u32)st.stack[--st.top];
      offer.action = (u8*)st.stack[--st.top];
      offer.owner = entryOwner;
      // same-label offers collapse to one (first wins), as everywhere
      bool dup = false;
      for (u32 i = 0; i < VecCount(offers); i++) {
        if (offers[i].label == offer.label) dup = true;
      }
      if (!dup) VecPush(offers, offer);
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

// the offer's card is the current entity while its action runs (a wand
// decrementing charges, a spell reading its state)
static void RunAttackOffer(AttackOffer *offer)
{
  void *prev = SetCurrentEntity(offer->owner);
  CalcState st;
  InitCalcState(&st);
  st.pc = offer->action;
  Eval(&st);
  Assert(st.top == 0);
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
  StrCat(cur, " Bludgeoning");
  return buf;
}

static void RunUnarmedStrike(void)
{
  CalcState st;
  InitCalcState(&st);
  st.pc = (u8*)unarmedAttack;
  Eval(&st);
  Assert(st.top == 0);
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

void RunAttackList(void *owner)
{
  OpenFlowContext();  // the chosen action's flow continues in this context
  AttackOffer *offers = CollectAttackOffers(owner);
  u32 count = VecCount(offers);
  bool unarmed = owner == nil;  // only the full list carries Unarmed Strike

  if (count == 1 && !unarmed) {
    RunAttackOffer(&offers[0]);
  } else if (count > 0 || unarmed) {
    MenuItem *items = 0;  // vec
    for (u32 i = 0; i < count; i++) {
      MenuItem item = {0};
      item.label = GetString(offers[i].label);
      item.detail = offers[i].desc;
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
    if (choice >= 0) {
      if ((u32)choice < count) RunAttackOffer(&offers[choice]);
      else RunUnarmedStrike();
    }
    menuOffers = 0;
    FreeVec(items);
  }

  FreeVec(offers);
  CloseFlowContext();
}

/*
<record> ^Attack: runs the attack flow with {name attackSpec damageSpec
typeHash} — plain lists, built by the offer's action with stat references
already resolved. The flow shares one context (opened by the list step, or
here), parks CurAttack for riders to gate on, rolls the attack with
Hit/Miss at the table, and on Hit rolls the damage with crit carried and
the type on the info line. The total is read to the table; nothing
applies (the target is another creature).
*/
/*
<name> <num> <die> <mod> <type> ^SpellAttack: the standard spell attack —
{name {4 {1 20 SpellAttackMod}} {8 {num die mod}} type}, built here so
card code stays out of the record bookkeeping (the spec is byte-identical
across attack spells). num clamps at 0. Runs the attack flow.
*/
void TrapSpellAttack(CalcState *state)
{
  Assert(state->top >= 5);
  u32 typeHash = (u32)state->stack[--state->top];
  i32 mod = state->stack[--state->top];
  i32 die = state->stack[--state->top];
  i32 num = state->stack[--state->top];
  u32 name = (u32)state->stack[--state->top];
  if (num < 0) num = 0;

  i32 *ag = 0;
  VecPush(ag, 1);
  VecPush(ag, 20);
  VecPush(ag, StatValue("SpellAttackMod"));
  i32 *aspec = 0;
  VecPush(aspec, ROLL_ATTACK);
  VecPush(aspec, (i32)AddList(state, ag));

  i32 *dg = 0;
  VecPush(dg, num);
  VecPush(dg, die);
  VecPush(dg, mod);
  VecPush(dg, (i32)name);  // the damage group's source: the spell itself
  i32 *dspec = 0;
  VecPush(dspec, ROLL_DAMAGE);
  VecPush(dspec, (i32)AddList(state, dg));

  i32 *rec = 0;
  VecPush(rec, (i32)name);
  VecPush(rec, (i32)AddList(state, aspec));
  VecPush(rec, (i32)AddList(state, dspec));
  VecPush(rec, (i32)typeHash);
  state->stack[state->top++] = (i32)AddList(state, rec);
  TrapAttack(state);
}

void TrapAttack(CalcState *state)
{
  Assert(state->top >= 1);
  u32 recID = (u32)state->stack[--state->top];
  i32 *rec = GetList(state, recID);
  Assert(VecCount(rec) == 4);
  u32 name = (u32)rec[0];
  u32 aspecID = (u32)rec[1];
  u32 dspecID = (u32)rec[2];
  u32 typeHash = (u32)rec[3];

  OpenFlowContext();  // inherits when the list step opened one

  // the hook callbacks attach to the flow context; CurAttack goes there
  CalcState fst;
  InitCalcState(&fst);
  SetContextVar(&fst, HashStr("CurAttack"), (i32)name);
  FreeContext(&fst);

  bool crit = false;
  i32 verdict = RunAttackRoll(state, aspecID, GetString(name), &crit);

  if (verdict == 1) {
    i32 *dspec = GetList(state, dspecID);
    Assert(VecCount(dspec) >= 2);
    if (crit) dspec[0] |= ROLL_CRIT;  // the dialog doubles each group's dice

    // the damage type is roll context for the damage roll's riders
    // (design.md "Roll context")
    if (typeHash) SetFlowVar("CurDamageType", (i32)typeHash);

    // the damage roll: title is the attack, info the type ("Cold damage")
    static bool registered = false;
    if (!registered) { RegisterString("%s damage"); registered = true; }
    state->stack[state->top++] = (i32)typeHash;
    state->stack[state->top++] = (i32)HashStr("%s damage");
    DoTrap(HashStr("Format"), state);
    char *info = (char*)state->stack[--state->top];

    i32 *res = 0;
    VecMakeRoom(res, 1);  // allocate even when empty; nil entries mean claimed
    state->stack[state->top++] = (i32)dspecID;
    state->stack[state->top++] = (i32)AddList(state, res);
    state->stack[state->top++] = 0;           // dc: the total is announced
    state->stack[state->top++] = (i32)name;   // title
    state->stack[state->top++] = (i32)info;
    TrapRoll(state);
    state->top--;  // the damage total; the table applies it
  }

  CloseFlowContext();
}
