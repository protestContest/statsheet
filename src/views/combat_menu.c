#include "attack.h"
#include "cast.h"
#include "combat.h"
#include "effect.h"
#include "gear.h"
#include "hooks.h"
#include "instance.h"
#include "item.h"
#include "kit.h"
#include "roll.h"
#include "spells.h"
#include "stats.h"
#include "ui.h"
#include "views.h"

/*
The Combat menu (model.md "Combat"): Begin Combat or Take Turn, Attack,
React, End Combat. Take Turn is the turn checklist: Movement, Action, Bonus
Action, the cards' turn.rows, End Turn. The Action and Bonus Action lists are
the standard actions, Magic (spells and item Uses of that time) and the cards'
action.list / bonusaction.list offers; an entry spends its list's action.
*/

// a list hook's offers {label action detail enabled}, run as their card
typedef struct {
  char *label;
  char *detail;
  bool enabled;
  void *owner;
  u8 *action;
} ListOffer;

static ListOffer *CollectHookOffers(char *hook)  // vec; caller frees
{
  ListOffer *offers = 0;
  u32 hookId = HashStr(hook);
  HookSnap *snap = SnapshotHookVec(hookId);
  for (u32 n = 0; n < VecCount(snap); n++) {
    if (!HookStillLive(hookId, snap[n].code, snap[n].owner)) continue;
    void *prev = SetCurrentEntity(snap[n].owner);
    CalcState st;
    InitCalcState(&st);
    st.pc = snap[n].code;
    Eval(&st);
    Assert(st.top == 1 && st.auxTop == 0);
    i32 *list = st.stack[0] ? GetList(&st, (u32)st.stack[0]) : nil;
    for (u32 i = 0; i < VecCount(list); i++) {
      i32 *rec = GetList(&st, (u32)list[i]);
      if (VecCount(rec) < 2 || !IsQuote(rec[1])) continue;
      ListOffer o = {0};
      o.label = GetString((u32)rec[0]);
      o.detail = VecCount(rec) >= 3 && rec[2] && LookupString((u32)rec[2]) ? GetString((u32)rec[2]) : nil;
      o.enabled = VecCount(rec) < 4 || rec[3];
      o.owner = snap[n].owner;
      o.action = (u8*)rec[1];
      bool dup = false;
      for (u32 k = 0; k < VecCount(offers); k++) dup = dup || StrEq(offers[k].label, o.label);
      if (!dup) VecPush(offers, o);
    }
    st.top = 0;
    FreeContext(&st);
    SetCurrentEntity(prev);
  }
  FreeVec(snap);
  return offers;
}

static void RunListOffer(ListOffer *o)
{
  void *prev = SetCurrentEntity(o->owner);
  CalcState st;
  InitCalcState(&st);
  st.pc = o->action;
  Eval(&st);
  Assert(st.top == 0 && st.auxTop == 0);
  FreeContext(&st);
  SetCurrentEntity(prev);
}

/*
Magic: your prepared spells of this casting time, and the Uses of items whose
`time` is it (an item without one is an Action).
*/
static bool MagicPick(u32 time)
{
  Card *spells[64];
  Item *items[16];
  u32 numSpells = 0, numItems = 0;
  MenuItem *menuItems = 0;
  for (u32 i = 0; i < NumCardsOfType('S') && numSpells < ArrayCount(spells); i++) {
    Card *s = CardOfTypeAt('S', i);
    if (SpellTime(s) != time || !SpellPrepared(s->id)) continue;
    spells[numSpells++] = s;
    MenuItem m = {0};
    m.label = GetString(s->id);
    m.disabled = !SpellCastable(s);
    VecPush(menuItems, m);
  }
  for (u32 i = 0; i < NumItems() && numItems < ArrayCount(items); i++) {
    Item *it = ItemAt(i);
    u32 t = CardStringHash(it->def, HashStr("time"));
    if (!ItemOnUse(it->def) || (t ? t : HashStr("Action")) != time) continue;
    // the Action's Magic is a magic item's; a plain item is Utilize's
    if (time == HashStr("Action") && !ItemIsMagic(it->def)) continue;
    items[numItems++] = it;
    MenuItem m = {0};
    m.label = GetString(it->def->id);
    VecPush(menuItems, m);
  }
  if (!menuItems) {
    Alert("Nothing to cast or use");
    FreeVec(menuItems);
    return false;
  }
  Menu menu;
  InitMenuTitled(&menu, "Magic", menuItems, VecCount(menuItems));
  i32 pick = RunMenu(&menu);
  FreeVec(menuItems);
  if (pick < 0) return false;
  if ((u32)pick < numSpells) return Cast(spells[pick]) >= 0;
  for (u32 i = 0; i < NumItems(); i++) {
    if (ItemAt(i) == items[pick - numSpells]) { UseItemAt(i); return true; }
  }
  return false;
}

/*
Utilize: a nonmagical item's Use whose time is an Action (a Healer's Kit,
Oil), or a tool's check. With nothing to use, the Action is only marked.
*/
static void Utilize(void)
{
  Item *items[16];
  u32 n = 0;
  MenuItem *menuItems = 0;
  for (u32 i = 0; i < NumItems() && n < ArrayCount(items); i++) {
    Item *it = ItemAt(i);
    u32 t = CardStringHash(it->def, HashStr("time"));
    bool use = ItemOnUse(it->def) && (t ? t : HashStr("Action")) == HashStr("Action")
        && !ItemIsMagic(it->def);
    if (!use && !ItemIsTool(it->def)) continue;
    items[n++] = it;
    MenuItem m = {0};
    m.label = GetString(it->def->id);
    VecPush(menuItems, m);
  }
  if (!n) return;
  Menu menu;
  InitMenuTitled(&menu, "Utilize", menuItems, n);
  i32 pick = RunMenu(&menu);
  FreeVec(menuItems);
  if (pick < 0) return;
  for (u32 i = 0; i < NumItems(); i++) {
    if (ItemAt(i) != items[pick]) continue;
    if (ItemOnUse(items[pick]->def)) UseItemAt(i);
    else UseTool(items[pick]);
    return;
  }
}

static void Check(char *ability)
{
  CheckRoll(HashStr(ability), 0, 0);
}

// the standard actions (model.md "Taking a turn")
static char *standard[] = {
  "Attack", "Magic", "Dash", "Disengage", "Dodge", "Help", "Hide", "Influence",
  "Ready", "Search", "Study", "Utilize",
};

static void RunStandard(char *name)
{
  if (StrEq(name, "Attack")) RunAttackList(nil);
  else if (StrEq(name, "Magic")) MagicPick(HashStr("Action"));
  else if (StrEq(name, "Dodge")) AddEffect(HashStr("Dodging"), 0, 0);
  else if (StrEq(name, "Hide")) {
    if (CheckRoll(HashStr("Stealth"), 15, 0) == 1) AddEffect(HashStr("Hidden"), 0, 0);
  }
  else if (StrEq(name, "Search")) Check("WIS");
  else if (StrEq(name, "Study")) Check("INT");
  else if (StrEq(name, "Influence")) Check("CHA");
  else if (StrEq(name, "Utilize")) Utilize();
  // Dash, Disengage, Help, Ready: only marked as used
}

/*
An action list: the standard actions (filtered to `allowed` for an extra row's
list: Haste's), Magic, and the hook's offers. Running the pick spends the
list's time first. Returns whether something ran.
*/
static bool RunActionList(char *title, u32 time, char *hook, i32 *allowed, u32 numAllowed)
{
  bool action = time == HashStr("Action");
  MenuItem *items = 0;
  char *names[ArrayCount(standard)];
  u32 numStandard = 0;
  if (action) {
    for (u32 i = 0; i < ArrayCount(standard); i++) {
      bool ok = !allowed;
      for (u32 k = 0; k < numAllowed; k++) ok = ok || HashStr(standard[i]) == (u32)allowed[k];
      if (!ok) continue;
      names[numStandard++] = standard[i];
      MenuItem m = {0};
      m.label = standard[i];
      VecPush(items, m);
    }
  } else {
    names[numStandard++] = "Magic";
    MenuItem m = {0};
    m.label = "Magic";
    VecPush(items, m);
  }
  ListOffer *offers = allowed ? nil : CollectHookOffers(hook);
  for (u32 i = 0; i < VecCount(offers); i++) {
    MenuItem m = {0};
    m.label = offers[i].label;
    m.detail = offers[i].detail;
    m.disabled = !offers[i].enabled;
    VecPush(items, m);
  }
  Menu menu;
  InitMenuTitled(&menu, title, items, VecCount(items));
  i32 pick = RunMenu(&menu);
  FreeVec(items);
  bool ran = pick >= 0;
  if (ran) {
    BeginEntry(time);
    if ((u32)pick < numStandard) {
      if (action) RunStandard(names[pick]);
      else MagicPick(time);
    } else {
      RunListOffer(&offers[pick - numStandard]);
    }
    EndEntry();
  }
  FreeVec(offers);
  return ran;
}

/*
The turn checklist: its marks are the turn's state, which persists while the
checklist is closed; only End Turn resets it. [A] on a used row asks whether to
take it again (the DM granted one) or mark it unused.
*/
typedef struct { char label[24]; i32 allowed[12]; u32 numAllowed; bool used; } ExtraRow;
static ExtraRow extras[4];
static u32 numExtras;
static MenuItem turnItems[3 + ArrayCount(extras) + 1];
static bool turnDone[ArrayCount(turnItems)];

static void CollectExtraRows(void)
{
  numExtras = 0;
  u32 hookId = HashStr("turn.rows");
  HookSnap *snap = SnapshotHookVec(hookId);
  for (u32 n = 0; n < VecCount(snap) && numExtras < ArrayCount(extras); n++) {
    if (!HookStillLive(hookId, snap[n].code, snap[n].owner)) continue;
    void *prev = SetCurrentEntity(snap[n].owner);
    CalcState st;
    InitCalcState(&st);
    st.pc = snap[n].code;
    Eval(&st);
    i32 *rows = st.top && st.stack[0] ? GetList(&st, (u32)st.stack[0]) : nil;
    for (u32 i = 0; i < VecCount(rows) && numExtras < ArrayCount(extras); i++) {
      i32 *row = GetList(&st, (u32)rows[i]);
      if (VecCount(row) < 2) continue;
      ExtraRow *e = &extras[numExtras++];
      StrAppend(e->label, e->label + sizeof e->label - 1, GetString((u32)row[0]));
      i32 *allowed = GetList(&st, (u32)row[1]);
      e->numAllowed = Min(VecCount(allowed), ArrayCount(e->allowed));
      for (u32 k = 0; k < e->numAllowed; k++) e->allowed[k] = allowed[k];
    }
    st.top = 0;
    FreeContext(&st);
    SetCurrentEntity(prev);
  }
  FreeVec(snap);
}

static u32 NumTurnRows(void) { return 3 + numExtras + 1; }

static void SyncTurnMarks(void)
{
  turnDone[0] = Moved();
  turnDone[1] = ActionUsed();
  turnDone[2] = StatValue("BonusActionUsed") != 0;
  for (u32 i = 0; i < numExtras; i++) turnDone[3 + i] = extras[i].used;
  turnDone[NumTurnRows() - 1] = false;
}

// a used row: take it again, or mark it unused; true to take it
static bool TakeAgain(bool *unmark)
{
  MenuItem items[2] = {{.label = "Take another"}, {.label = "Mark unused"}};
  Menu menu;
  InitMenu(&menu, items, 2);
  i32 pick = RunMenu(&menu);
  *unmark = pick == 1;
  return pick == 0;
}

static void TurnRow(u32 i)
{
  Checklist *cl = RunningChecklist();
  u32 last = NumTurnRows() - 1;
  bool unmark = false;
  if (i == 0) {
    SetMoved(!Moved());
  } else if (i == 1) {
    if (ActionUsed() && !TakeAgain(&unmark)) {
      if (unmark) SetActionUsed(false);
    } else {
      SetActionUsed(false);  // a granted extra Action: the list marks it again
      RunActionList("Action", HashStr("Action"), "action.list", nil, 0);
    }
  } else if (i == 2) {
    if (StatValue("BonusActionUsed") && !TakeAgain(&unmark)) {
      if (unmark) UpdateStat(GetStat("BonusActionUsed"), 0);
    } else {
      UpdateStat(GetStat("BonusActionUsed"), 0);
      RunActionList("Bonus Action", HashStr("Bonus Action"), "bonusaction.list", nil, 0);
    }
  } else if (i < last) {
    ExtraRow *e = &extras[i - 3];
    if (e->used && !TakeAgain(&unmark)) {
      if (unmark) e->used = false;
    } else {
      // an extra Action: the list spends nothing of the turn's own Action
      bool before = ActionUsed();
      e->used = RunActionList(e->label, HashStr("Action"), "action.list", e->allowed, e->numAllowed) || e->used;
      SetActionUsed(before);
    }
  } else {
    EndTurn();
    for (u32 k = 0; k < numExtras; k++) extras[k].used = false;
    CloseRunningChecklist();
    return;
  }
  SyncTurnMarks();
  if (cl) cl->selected = i;
}

static void TakeTurn(void)
{
  StartTurnIfFresh();
  CollectExtraRows();
  turnItems[0] = (MenuItem){.label = "Movement"};
  turnItems[1] = (MenuItem){.label = "Action"};
  turnItems[2] = (MenuItem){.label = "Bonus Action"};
  for (u32 i = 0; i < numExtras; i++) turnItems[3 + i] = (MenuItem){.label = extras[i].label};
  turnItems[NumTurnRows() - 1] = (MenuItem){.label = "End Turn"};
  Checklist cl;
  InitChecklist(&cl, "Your Turn", turnItems, turnDone, NumTurnRows(), TurnRow);
  SyncTurnMarks();
  cl.manualAdvance = true;
  RunChecklist(&cl);
}

/*
React: the cards' reaction.list offers, your prepared Reaction spells, the
Uses of items whose `time` is Reaction, and an Opportunity Attack (the attack list). In combat it warns when this round's
reaction is already used, and spends it.
*/
static void React(void)
{
  ListOffer *offers = CollectHookOffers("reaction.list");
  Card *spells[16];
  u32 numSpells = 0;
  MenuItem *items = 0;
  for (u32 i = 0; i < VecCount(offers); i++) {
    MenuItem m = {0};
    m.label = offers[i].label;
    m.detail = offers[i].detail;
    m.disabled = !offers[i].enabled;
    VecPush(items, m);
  }
  for (u32 i = 0; i < NumCardsOfType('S') && numSpells < ArrayCount(spells); i++) {
    Card *s = CardOfTypeAt('S', i);
    if (SpellTime(s) != HashStr("Reaction") || !SpellPrepared(s->id)) continue;
    spells[numSpells++] = s;
    MenuItem m = {0};
    m.label = GetString(s->id);
    m.disabled = !SpellCastable(s);
    VecPush(items, m);
  }
  Item *reactItems[16];
  u32 numItems = 0;
  for (u32 i = 0; i < NumItems() && numItems < ArrayCount(reactItems); i++) {
    Item *it = ItemAt(i);
    if (!ItemOnUse(it->def) || CardStringHash(it->def, HashStr("time")) != HashStr("Reaction")) continue;
    reactItems[numItems++] = it;
    MenuItem m = {0};
    m.label = GetString(it->def->id);
    VecPush(items, m);
  }
  MenuItem oa = {0};
  oa.label = "Opportunity Attack";
  VecPush(items, oa);
  Menu menu;
  InitMenuTitled(&menu, "React", items, VecCount(items));
  i32 pick = RunMenu(&menu);
  u32 numOffers = VecCount(offers);
  FreeVec(items);
  if (pick >= 0) {
    BeginEntry(HashStr("Reaction"));
    if ((u32)pick < numOffers) RunListOffer(&offers[pick]);
    else if ((u32)pick < numOffers + numSpells) Cast(spells[pick - numOffers]);
    else if ((u32)pick < numOffers + numSpells + numItems) {
      Item *it = reactItems[pick - numOffers - numSpells];
      for (u32 i = 0; i < NumItems(); i++) if (ItemAt(i) == it) { UseItemAt(i); break; }
    }
    else RunAttackList(nil);
    EndEntry();
  }
  FreeVec(offers);
}

static void AttackAction(void)
{
  if (ChooseAttack()) SetPendingMenuLeaf(RunChosenAttack);
}

static void BeginAction(void) { SetPendingMenuLeaf(BeginCombat); }
static void TurnAction(void) { SetPendingMenuLeaf(TakeTurn); }
static void ReactAction(void) { SetPendingMenuLeaf(React); }
static void EndAction(void) { SetPendingMenuLeaf(EndCombat); }

void RunCombatMenu(void)
{
  MenuItem items[4] = {0};
  u32 n = 0;
  if (!InCombat()) items[n++] = (MenuItem){.label = "Begin Combat", .handler = BeginAction};
  else items[n++] = (MenuItem){.label = "Take Turn", .handler = TurnAction};
  items[n++] = (MenuItem){.label = "Attack", .handler = AttackAction};
  items[n++] = (MenuItem){.label = "React", .handler = ReactAction};
  if (InCombat()) items[n++] = (MenuItem){.label = "End Combat", .handler = EndAction};
  Menu menu;
  InitMenu(&menu, items, n);
  RunMenu(&menu);
}
