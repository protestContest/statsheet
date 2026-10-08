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
Defend, React, End Combat. Take Turn is the turn checklist: Movement, Action,
Bonus Action, the cards' turn.rows, End Turn. The Action and Bonus Action
lists are the standard actions, Magic (spells and item Uses of that time) and
the cards' action.list / bonusaction.list offers; an entry spends its list's
action once it goes ahead (its action returns done).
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

// an entry's action: `-- done` (1 went ahead, 0 backed out)
static bool RunListOffer(ListOffer *o)
{
  void *prev = SetCurrentEntity(o->owner);
  CalcState st;
  InitCalcState(&st);
  st.pc = o->action;
  Eval(&st);
  Assert(st.top == 1 && st.auxTop == 0);
  bool done = st.stack[0] != 0;
  st.top = 0;
  FreeContext(&st);
  SetCurrentEntity(prev);
  return done;
}

// a list's offers as menu items, after the n already pushed
static void PushOfferItems(MenuItem **items, ListOffer *offers)
{
  for (u32 i = 0; i < VecCount(offers); i++) {
    MenuItem m = {0};
    m.label = offers[i].label;
    m.detail = offers[i].detail;
    m.disabled = !offers[i].enabled;
    VecPush(*items, m);
  }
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
    if (!ItemOnUse(it->def) || ItemTime(it) != time) continue;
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
    if (ItemAt(i) == items[pick - numSpells]) return UseItemAt(i);
  }
  return false;
}

/*
Utilize: a nonmagical item's Use whose time is an Action (a Healer's Kit,
Oil), or a tool's check. With nothing to use, nothing is spent.
*/
static bool Utilize(void)
{
  Item *items[16];
  u32 n = 0;
  MenuItem *menuItems = 0;
  for (u32 i = 0; i < NumItems() && n < ArrayCount(items); i++) {
    Item *it = ItemAt(i);
    bool use = ItemOnUse(it->def) && ItemTime(it) == HashStr("Action")
        && !ItemIsMagic(it->def);
    if (!use && !ItemIsTool(it->def)) continue;
    items[n++] = it;
    MenuItem m = {0};
    m.label = GetString(it->def->id);
    VecPush(menuItems, m);
  }
  if (!n) {
    Alert("Nothing to use");
    return false;
  }
  Menu menu;
  InitMenuTitled(&menu, "Utilize", menuItems, n);
  i32 pick = RunMenu(&menu);
  FreeVec(menuItems);
  if (pick < 0) return false;
  for (u32 i = 0; i < NumItems(); i++) {
    if (ItemAt(i) != items[pick]) continue;
    return ItemOnUse(items[pick]->def) ? UseItemAt(i) : UseTool(items[pick]);
  }
  return false;
}

/*
Search, Study and Influence (model.md "Taking a turn"): a menu of the
action's skills with their modifiers, then that check. Search is WIS
(Insight, Medicine, Perception, Survival), Study INT (Arcana, History,
Investigation, Nature, Religion), Influence CHA (Deception, Intimidation,
Performance, Persuasion) or WIS (Animal Handling).
*/
static bool SkillAction(char *title, char **stats, char **labels, u32 n)
{
  MenuItem items[5] = {0};
  char mods[5][8];
  for (u32 i = 0; i < n; i++) {
    i32 mod = StatValue(stats[i]);
    char *c = mods[i];
    if (mod >= 0) *c++ = '+';
    *NumToString(mod, c) = 0;
    items[i].label = labels[i];
    items[i].detail = mods[i];
  }
  Menu menu;
  InitMenuTitled(&menu, title, items, n);
  i32 pick = RunMenu(&menu);
  return pick >= 0 && CheckRoll(HashStr(stats[pick]), 0, 0) >= 0;
}

static bool Search(void)
{
  static char *stats[] = {"Insight", "Medicine", "Perception", "Survival"};
  return SkillAction("Search", stats, stats, 4);
}

static bool Study(void)
{
  static char *stats[] = {"Arcana", "History", "Investigation", "Nature", "Religion"};
  return SkillAction("Study", stats, stats, 5);
}

static bool Influence(void)
{
  static char *stats[] = {"Deception", "Intimidation", "Performance", "Persuasion", "AnimalHandling"};
  static char *labels[] = {"Deception", "Intimidation", "Performance", "Persuasion", "Animal Handling"};
  return SkillAction("Influence", stats, labels, 5);
}

// the standard actions (model.md "Taking a turn")
static char *standard[] = {
  "Attack", "Magic", "Dash", "Disengage", "Dodge", "Help", "Hide", "Influence",
  "Ready", "Search", "Study", "Utilize",
};

// a standard action: whether it went ahead
static bool RunStandard(char *name)
{
  if (StrEq(name, "Attack")) return RunAttackList(nil, HashStr("Attack"));
  if (StrEq(name, "Magic")) return MagicPick(HashStr("Action"));
  if (StrEq(name, "Dodge")) { AddEffect(HashStr("Dodging"), 0, 0); return true; }
  if (StrEq(name, "Hide")) {
    i32 verdict = CheckRoll(HashStr("Stealth"), 15, 0);
    if (verdict == 1) AddEffect(HashStr("Hidden"), 0, 0);
    return verdict >= 0;
  }
  if (StrEq(name, "Search")) return Search();
  if (StrEq(name, "Study")) return Study();
  if (StrEq(name, "Influence")) return Influence();
  if (StrEq(name, "Utilize")) return Utilize();
  return true;  // Dash, Disengage, Help, Ready: only marked as used
}

/*
An action list: the standard actions (filtered to `allowed` for an extra row's
list: Haste's), Magic, and the hook's offers. The pick spends the list's time
once it goes ahead, except Attack, whose attacks count against the Attack
action themselves (a spell in the attack list pays its own casting time).
Returns whether the pick went ahead.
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
  PushOfferItems(&items, offers);
  Menu menu;
  InitMenuTitled(&menu, title, items, VecCount(items));
  i32 pick = RunMenu(&menu);
  FreeVec(items);
  bool done = false;
  if (pick >= 0) {
    bool attack = action && (u32)pick < numStandard && StrEq(names[pick], "Attack");
    BeginEntry(attack ? 0 : time);
    if ((u32)pick < numStandard) {
      done = action ? RunStandard(names[pick]) : MagicPick(time);
    } else {
      done = RunListOffer(&offers[pick - numStandard]);
    }
    EndEntry(done);
  }
  FreeVec(offers);
  return done;
}

/*
The turn checklist: its marks are the turn's state, which persists while the
checklist is closed; only End Turn resets it. [A] on a used row asks whether to
take it again (the DM granted one) or mark it unused. Movement's detail is
your Speed; the Action's, the attacks made in an Attack action ("Attack 1/2").
*/
typedef struct { char label[24]; i32 allowed[12]; u32 numAllowed; bool used; } ExtraRow;
static ExtraRow extras[4];
static u32 numExtras;
static MenuItem turnItems[3 + ArrayCount(extras) + 1];
static bool turnDone[ArrayCount(turnItems)];
static char speedText[32], attackText[16];

// End Turn and End Combat: the extra rows start unused
void ClearTurnRows(void)
{
  for (u32 k = 0; k < ArrayCount(extras); k++) extras[k].used = false;
}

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

// "30 ft", "30 ft, Fly 60": Speed (0 while you can't move, the armor
// penalty and Haste already in it) and any other speed
static char *SpeedText(void)
{
  static char *others[][2] = {{"FlySpeed", "Fly"}, {"ClimbSpeed", "Climb"}, {"SwimSpeed", "Swim"}};
  char *end = speedText + sizeof speedText - 1;
  char *c = NumToString(StatValue("Speed"), speedText);
  c = StrAppend(c, end, " ft");
  bool walk = StatValue("CantWalk") <= 0;
  for (u32 i = 0; i < ArrayCount(others); i++) {
    i32 v = walk ? StatValue(others[i][0]) : 0;
    if (v <= 0) continue;
    c = StrAppend(StrAppend(StrAppend(c, end, ", "), end, others[i][1]), end, " ");
    c = NumToString(v, c);
  }
  *c = 0;
  return speedText;
}

static char *AttackText(void)
{
  i32 made = AttacksInAction(), per = Max(1, StatValue("Attacks"));
  if (!made || per < 2) return nil;
  char *end = attackText + sizeof attackText - 1;
  char *c = StrAppend(attackText, end, "Attack ");
  c = NumToString(made, c);
  c = StrAppend(c, end, "/");
  *NumToString(per, c) = 0;
  return attackText;
}

static void SyncTurnMarks(void)
{
  turnDone[0] = Moved();
  turnDone[1] = ActionUsed();
  turnDone[2] = StatValue("BonusActionUsed") != 0;
  for (u32 i = 0; i < numExtras; i++) turnDone[3 + i] = extras[i].used;
  turnDone[NumTurnRows() - 1] = false;
  turnItems[0].detail = SpeedText();
  turnItems[1].detail = AttackText();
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

// an action list, as a granted extra one when the row was used already (no
// warning: the player chose to take another)
static bool RunRowList(bool again, char *title, u32 time, char *hook, i32 *allowed, u32 numAllowed)
{
  SetTakingAnother(again);
  bool done = RunActionList(title, time, hook, allowed, numAllowed);
  SetTakingAnother(false);
  return done;
}

static void TurnRow(u32 i)
{
  Checklist *cl = RunningChecklist();
  u32 last = NumTurnRows() - 1;
  bool unmark = false;
  if (i == 0) {
    SetMoved(!Moved());
  } else if (i == 1) {
    bool used = ActionUsed();
    if (used && !TakeAgain(&unmark)) {
      if (unmark) SetActionUsed(false);
    } else {
      RunRowList(used, "Action", HashStr("Action"), "action.list", nil, 0);
    }
  } else if (i == 2) {
    bool used = StatValue("BonusActionUsed") != 0;
    if (used && !TakeAgain(&unmark)) {
      if (unmark) UpdateStat(GetStat("BonusActionUsed"), 0);
    } else {
      RunRowList(used, "Bonus Action", HashStr("Bonus Action"), "bonusaction.list", nil, 0);
    }
  } else if (i < last) {
    ExtraRow *e = &extras[i - 3];
    if (e->used && !TakeAgain(&unmark)) {
      if (unmark) e->used = false;
    } else {
      // an extra Action: the list spends nothing of the turn's own Action
      // (its Attack is one attack, whatever `Attacks` is)
      bool before = ActionUsed();
      e->used = RunRowList(true, e->label, HashStr("Action"), "action.list", e->allowed, e->numAllowed) || e->used;
      SetActionUsed(before);
    }
  } else {
    EndTurn();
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
  SyncTurnMarks();
  Checklist cl;
  InitChecklist(&cl, "Your Turn", turnItems, turnDone, NumTurnRows(), TurnRow);
  SyncTurnMarks();
  cl.manualAdvance = true;
  RunChecklist(&cl);
}

/*
React: the cards' reaction.list offers, your prepared Reaction spells, the
Uses of items whose own time is Reaction, and an Opportunity Attack (the
attack list). The pick spends the reaction once it goes ahead; spending it
again warns.
*/
static void React(void)
{
  ListOffer *offers = CollectHookOffers("reaction.list");
  Card *spells[16];
  u32 numSpells = 0;
  MenuItem *items = 0;
  PushOfferItems(&items, offers);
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
    if (!ItemOnUse(it->def) || ItemTime(it) != HashStr("Reaction")) continue;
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
    bool done = false;
    BeginEntry(HashStr("Reaction"));
    if ((u32)pick < numOffers) done = RunListOffer(&offers[pick]);
    else if ((u32)pick < numOffers + numSpells) done = Cast(spells[pick - numOffers]) >= 0;
    else if ((u32)pick < numOffers + numSpells + numItems) {
      Item *it = reactItems[pick - numOffers - numSpells];
      for (u32 i = 0; i < NumItems(); i++) if (ItemAt(i) == it) { done = UseItemAt(i); break; }
    }
    else done = RunAttackList(nil, HashStr("Opportunity"));
    EndEntry(done);
  }
  FreeVec(offers);
}

/*
Defend (model.md "Being attacked: Defend"): for "does a 14 hit you?", titled
with your AC, the cards' defend.list: info rows to read (an always-on rule:
"Blur: attackers have Disadvantage") and entries for a choice (Shield, Lucky's
Luck Point, Mirror Image). Defend spends nothing itself: a reaction entry
spends with ^SpendTime, or its Reaction spell's cast does. The list is built
as it opens.
*/
static void Defend(void)
{
  static char title[16];
  char *c = StrAppend(title, title + sizeof title - 1, "AC ");
  *NumToString(StatValue("AC"), c) = 0;
  ListOffer *offers = CollectHookOffers("defend.list");
  MenuItem *items = 0;
  PushOfferItems(&items, offers);
  if (!VecCount(items)) {
    MenuItem none = {.label = "Nothing else applies", .disabled = true};
    VecPush(items, none);
  }
  Menu menu;
  InitMenuTitled(&menu, title, items, VecCount(items));
  i32 pick = RunMenu(&menu);
  FreeVec(items);
  if (pick >= 0 && (u32)pick < VecCount(offers) && offers[pick].enabled) {
    BeginEntry(0);
    RunListOffer(&offers[pick]);
    EndEntry(false);
  }
  FreeVec(offers);
}

static void AttackAction(void)
{
  if (ChooseAttack()) SetPendingMenuLeaf(RunChosenAttack);
}

static void BeginAction(void) { SetPendingMenuLeaf(BeginCombat); }
static void TurnAction(void) { SetPendingMenuLeaf(TakeTurn); }
static void DefendAction(void) { SetPendingMenuLeaf(Defend); }
static void ReactAction(void) { SetPendingMenuLeaf(React); }
static void EndAction(void) { SetPendingMenuLeaf(EndCombat); }

void RunCombatMenu(void)
{
  MenuItem items[5] = {0};
  u32 n = 0;
  if (!InCombat()) items[n++] = (MenuItem){.label = "Begin Combat", .handler = BeginAction};
  else items[n++] = (MenuItem){.label = "Take Turn", .handler = TurnAction};
  items[n++] = (MenuItem){.label = "Attack", .handler = AttackAction};
  items[n++] = (MenuItem){.label = "Defend", .handler = DefendAction};
  items[n++] = (MenuItem){.label = "React", .handler = ReactAction};
  if (InCombat()) items[n++] = (MenuItem){.label = "End Combat", .handler = EndAction};
  Menu menu;
  InitMenu(&menu, items, n);
  RunMenu(&menu);
}
