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
The Combat menu (model.md "Combat"): Begin Combat (out of combat), Attack,
Defend, React, End Combat (in combat); and the lists and turn rows the Combat
page shows (combat_page.c). The Action and Bonus Action lists are the
standard actions, Magic (spells and item Uses of that time) and the cards'
action.list / bonusaction.list offers; an entry spends its list's action once
it goes ahead (its action returns done).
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
  if (StrEq(name, "Ready")) {
    // what you ready, at once: the Readied Action's Use; backing out of it
    // backs out of Ready
    Effect *e = AddEffect(HashStr("Readied Action"), 0, 0);
    if (!e) return false;
    if (RunEffectUse(e)) return true;
    RemoveEffectInstance(e);
    return false;
  }
  return true;  // Dash, Disengage, Help: only marked as used
}

/*
The combat lists: what a turn row, Defend or React opens, built as it opens
and shown either as a menu (the Combat menu) or beside the Combat page's rail.
A pick spends the list's time once it goes ahead, except Attack, whose attacks
count against the Attack action themselves (a spell in the attack list pays
its own casting time).
- Action: the standard actions, then action.list's offers. An extra turn row's
  list is its allowed standard actions only (Haste's), and spends nothing of
  the turn's own Action (its Attack is one attack, whatever `Attacks` is).
- Bonus Action: Magic, then bonusaction.list's offers.
- Defend (model.md "Being attacked: Defend"): defend.list's entries, then Take
  Damage. Defend spends nothing itself: a reaction entry spends with
  ^SpendTime, or its Reaction spell's cast does.
- React: reaction.list's offers, your prepared Reaction spells, the Uses of
  items whose own time is Reaction, and an Opportunity Attack (the attack
  list). The pick spends the reaction; spending it again asks first.
*/

typedef struct { char label[24]; i32 allowed[12]; u32 numAllowed; bool used; } ExtraRow;
static ExtraRow extras[4];
static u32 numExtras;

static void PushRow(CombatList *l, char *label, bool disabled)
{
  MenuItem m = {0};
  m.label = label;
  m.disabled = disabled;
  VecPush(l->items, m);
}

static void BuildActions(CombatList *l, i32 *allowed, u32 numAllowed)
{
  for (u32 i = 0; i < ArrayCount(standard); i++) {
    bool ok = !allowed;
    for (u32 k = 0; k < numAllowed; k++) ok = ok || HashStr(standard[i]) == (u32)allowed[k];
    if (!ok) continue;
    l->names[l->numNames++] = standard[i];
    PushRow(l, standard[i], false);
  }
}

static void BuildReact(CombatList *l)
{
  for (u32 i = 0; i < NumCardsOfType('S') && l->numSpells < ArrayCount(l->spells); i++) {
    Card *s = CardOfTypeAt('S', i);
    if (SpellTime(s) != HashStr("React") || !SpellPrepared(s->id)) continue;
    l->spells[l->numSpells++] = s;
    PushRow(l, GetString(s->id), !SpellCastable(s));
  }
  for (u32 i = 0; i < NumItems() && l->numUses < ArrayCount(l->uses); i++) {
    Item *it = ItemAt(i);
    if (!ItemOnUse(it->def) || ItemTime(it) != HashStr("React")) continue;
    l->uses[l->numUses++] = it;
    PushRow(l, GetString(it->def->id), false);
  }
  PushRow(l, "Opportunity Attack", false);
}

void BuildCombatList(CombatList *l, u32 kind, u32 extra)
{
  *l = (CombatList){.kind = kind, .extra = extra};
  ListOffer *offers = nil;
  if (kind == LIST_ACTION) {
    BuildActions(l, nil, 0);
    offers = CollectHookOffers("action.list");
  } else if (kind == LIST_EXTRA) {
    Assert(extra < numExtras);
    BuildActions(l, extras[extra].allowed, extras[extra].numAllowed);
  } else if (kind == LIST_BONUS) {
    l->names[l->numNames++] = "Magic";
    PushRow(l, "Magic", false);
    offers = CollectHookOffers("bonusaction.list");
  } else if (kind == LIST_DEFEND) {
    offers = CollectHookOffers("defend.list");
  } else {
    offers = CollectHookOffers("reaction.list");
  }
  PushOfferItems(&l->items, offers);
  l->offers = offers;
  if (kind == LIST_DEFEND) PushRow(l, "Take Damage", false);
  if (kind == LIST_REACT) BuildReact(l);
}

void FreeCombatList(CombatList *l)
{
  FreeVec(l->items);
  ListOffer *offers = l->offers;
  FreeVec(offers);
  *l = (CombatList){0};
}

// the row's offer, or nil for the list's own rows
static ListOffer *RowOffer(CombatList *l, u32 row)
{
  ListOffer *offers = l->offers;
  if (row < l->numNames || row - l->numNames >= VecCount(offers)) return nil;
  return &offers[row - l->numNames];
}

static bool PickReact(CombatList *l, u32 row, ListOffer *o)
{
  u32 at = row - VecCount((ListOffer*)l->offers);
  if (!MaySpend(HashStr("React"))) return false;
  BeginEntry(HashStr("React"));
  bool done;
  if (o) done = RunListOffer(o);
  else if (at < l->numSpells) done = Cast(l->spells[at]) >= 0;
  else if (at < l->numSpells + l->numUses) {
    done = false;
    Item *it = l->uses[at - l->numSpells];
    for (u32 i = 0; i < NumItems(); i++) if (ItemAt(i) == it) { done = UseItemAt(i); break; }
  }
  else done = RunAttackList(nil, HashStr("Opportunity"));
  EndEntry(done);
  return done;
}

// `again`: a used turn row taken again (the DM granted one): no warning
bool PickCombatList(CombatList *l, u32 row, bool again)
{
  if (row >= VecCount(l->items) || l->items[row].disabled) return false;
  ListOffer *o = RowOffer(l, row);
  if (l->kind == LIST_DEFEND) {
    if (!o) {
      RunTakeDamage();
      return true;
    }
    BeginEntry(0);
    RunListOffer(o);
    EndEntry(false);
    return true;
  }
  if (l->kind == LIST_REACT) return PickReact(l, row, o);

  u32 time = HashStr(l->kind == LIST_BONUS ? "Bonus" : "Action");
  bool extra = l->kind == LIST_EXTRA;
  bool before = ActionUsed();
  bool attack = !o && l->kind != LIST_BONUS && StrEq(l->names[row], "Attack");
  SetTakingAnother(again || extra);
  if (!attack && !MaySpend(time)) {
    SetTakingAnother(false);
    return false;
  }
  BeginEntry(attack ? 0 : time);
  bool done = o ? RunListOffer(o) : l->kind == LIST_BONUS ? MagicPick(time) : RunStandard(l->names[row]);
  EndEntry(done);
  SetTakingAnother(false);
  if (extra) {
    SetActionUsed(before);
    if (done) extras[l->extra].used = true;
  }
  return done;
}

// [Select] on a row: the offering card, or the spell or item it names
void ShowCombatRow(CombatList *l, u32 row)
{
  ListOffer *o = RowOffer(l, row);
  if (o) ShowCardDetail(o->owner);
  else ShowRowCard(l->items, VecCount(l->items), row);
}

static CombatList *menuList;  // the open menu's list

static void CombatMenuSelect(Menu *menu, i32 row) { ShowCombatRow(menuList, (u32)row); }

// a list as a menu: whether its pick went ahead
static bool RunCombatList(char *title, u32 kind, u32 extra, bool again)
{
  CombatList l;
  BuildCombatList(&l, kind, extra);
  Menu menu;
  InitMenuTitled(&menu, title, l.items, VecCount(l.items));
  menuList = &l;
  menu.onSelect = CombatMenuSelect;
  i32 pick = RunMenu(&menu);
  bool done = pick >= 0 && PickCombatList(&l, (u32)pick, again);
  FreeCombatList(&l);
  return done;
}

// Defend's title: your AC, for "does a 14 hit you?"
char *DefendTitle(void)
{
  static char title[16];
  char *c = StrAppend(title, title + sizeof title - 1, "AC ");
  *NumToString(StatValue("AC"), c) = 0;
  return title;
}

static void Defend(void) { RunCombatList(DefendTitle(), LIST_DEFEND, 0, false); }
static void React(void) { RunCombatList("React", LIST_REACT, 0, false); }

/*
The turn's rows (the Combat page's rail): Movement, Action, Bonus Action, the
cards' turn.rows, End Turn. Their marks are the turn's state; only End Turn
resets it. Movement's detail is your Speed; the Action's, the attacks made in
an Attack action ("Attack 1/2").
*/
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
      e->label[0] = 0;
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

// the first rail of a turn, or the same turn's rows again
void StartTurn(void)
{
  StartTurnIfFresh();
  CollectExtraRows();
}

void RefreshTurnRows(void) { CollectExtraRows(); }

u32 NumTurnRows(void) { return 3 + numExtras + 1; }

char *TurnRowLabel(u32 i)
{
  if (i == 0) return "Movement";
  if (i == 1) return "Action";
  if (i == 2) return "Bonus Action";
  if (i < NumTurnRows() - 1) return extras[i - 3].label;
  return "End Turn";
}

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

char *TurnRowDetail(u32 i)
{
  if (i == 0) return SpeedText();
  if (i == 1) return AttackText();
  return nil;
}

bool TurnRowDone(u32 i)
{
  if (i == 0) return Moved();
  if (i == 1) return ActionUsed();
  if (i == 2) return StatValue("BonusActionUsed") != 0;
  if (i < NumTurnRows() - 1) return extras[i - 3].used;
  return false;
}

// the player's override: Movement's toggle, a used row marked unused
void SetTurnRowDone(u32 i, bool on)
{
  if (i == 0) SetMoved(on);
  else if (i == 1) SetActionUsed(on);
  else if (i == 2) UpdateStat(GetStat("BonusActionUsed"), on);
  else if (i < NumTurnRows() - 1) extras[i - 3].used = on;
}

// the list a row opens (LIST_NONE: Movement, End Turn), and an extra row's index
u32 TurnRowList(u32 i, u32 *extra)
{
  *extra = 0;
  if (i == 1) return LIST_ACTION;
  if (i == 2) return LIST_BONUS;
  if (i >= 3 && i < NumTurnRows() - 1) {
    *extra = i - 3;
    return LIST_EXTRA;
  }
  return LIST_NONE;
}

static void AttackAction(void)
{
  if (ChooseAttack()) SetPendingMenuLeaf(RunChosenAttack);
}

static void BeginAction(void) { SetPendingMenuLeaf(BeginCombat); }
static void DefendAction(void) { SetPendingMenuLeaf(Defend); }
static void ReactAction(void) { SetPendingMenuLeaf(React); }
static void EndAction(void) { SetPendingMenuLeaf(EndCombat); }

// the Combat menu: the turn itself is the Combat page's
void RunCombatMenu(void)
{
  MenuItem items[4] = {0};
  u32 n = 0;
  if (!InCombat()) items[n++] = (MenuItem){.label = "Begin Combat", .handler = BeginAction};
  items[n++] = (MenuItem){.label = "Attack", .handler = AttackAction};
  items[n++] = (MenuItem){.label = "Defend", .handler = DefendAction};
  items[n++] = (MenuItem){.label = "React", .handler = ReactAction};
  if (InCombat()) items[n++] = (MenuItem){.label = "End Combat", .handler = EndAction};
  Menu menu;
  InitMenu(&menu, items, n);
  RunMenu(&menu);
}
