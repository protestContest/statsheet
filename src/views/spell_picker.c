#include "kit.h"
#include "effect.h"
#include "ui.h"
#include "hooks.h"
#include "spells.h"
#include "stats.h"
#include "feature.h"
#include "views.h"

/*
The spell pickers: Choose-N, the prepare flows, and the pick traps.
*/

static char *levelStrs[] = {"-", "1", "2", "3", "4", "5", "6", "7", "8", "9"};
static char *prepStrs[] = {"*-", "*1", "*2", "*3", "*4", "*5", "*6", "*7", "*8", "*9"};

/*
The Choose-N dialog (design.md "Character Creation"): a toggle checklist
over a spell list with a live "Choose N" line — N counts down as picks are
checked, a check past the cap is vetoed, and reaching 0 jumps the cursor to
Done. [Select] browses the spell. The caller seeds checked[] (pre-checked
rows survive — the prepare flow starts from the current set) and reads the
result back out of it; [B] CANCELS — only Done commits, and the caller
discards checked[] on a false return.
*/
static Card **chooseCands = 0;   // vec, parallel to the checklist rows
static bool *chooseChecked = 0;  // the checklist's done[] (caller's)
static u32 chooseCap = 0;
static u32 chooseNum = 0;        // candidate count (Done sits at index num)
static char chooseInfo[16];      // the live "Choose N" line

static u32 NumChosen(void)
{
  u32 picked = 0;
  for (u32 n = 0; n < chooseNum; n++) {
    if (chooseChecked[n]) picked++;
  }
  return picked;
}

static void UpdateChooseInfo(void)
{
  u32 picked = NumChosen();
  u32 left = chooseCap > picked ? chooseCap - picked : 0;
  chooseInfo[0] = 0;
  char *cur = StrCat(chooseInfo, "Choose ");
  cur = NumToString((i32)left, cur);
  *cur = 0;
}

static void ChooseToggled(u32 i)
{
  if (i == chooseNum) {  // the Done row
    CloseRunningChecklist();
    return;
  }
  if (chooseChecked[i] && NumChosen() > chooseCap) {
    chooseChecked[i] = false;  // full: veto the check
    return;
  }
  UpdateChooseInfo();
  if (NumChosen() >= chooseCap) RunningChecklist()->selected = chooseNum;
}

static void ChooseSelect(u32 i)
{
  if (i < chooseNum) RunSpellDetail(chooseCands[i]);
}

// checked[] has num+1 entries (the Done row's is last); on return it holds
// the player's picks. disabled[] (nil = none) dims rows that can't be
// picked — a spell some other feature already learned or claimed.
static bool RunChooseN(char *title, Card **cands, bool *checked,
    bool *disabled, u32 cap)
{
  u32 num = VecCount(cands);
  MenuItem *items = Alloc((num + 1) * sizeof(MenuItem));
  for (u32 i = 0; i < num; i++) {
    items[i].label = GetString(cands[i]->id);
    items[i].handler = nil;
    items[i].detail = levelStrs[SpellLevel(cands[i])];
    items[i].disabled = disabled && disabled[i];
  }
  items[num].label = "Done";
  items[num].handler = nil;
  items[num].detail = nil;
  items[num].disabled = false;
  checked[num] = false;

  chooseCands = cands;
  chooseChecked = checked;
  chooseCap = cap;
  chooseNum = num;
  UpdateChooseInfo();

  Checklist cl;
  InitChecklistToggle(&cl, title, chooseInfo, items, checked, num + 1,
      ChooseToggled);
  cl.onSelect = ChooseSelect;
  RunChecklist(&cl);

  Free(items);
  chooseCands = 0;
  chooseChecked = 0;
  return cl.close;  // Done committed; [B] cancelled — discard checked[]
}

// <spellIds> ^LearnSpells: learn each id in the list, source-tagged to the
// CURRENT entity (LearnSpell records the learner — revoking it forgets
// them); already-known ids no-op. A learn row is ^ChooseSpells followed by
// ^ForgetSpells (the prior picks) then this.
void TrapLearnSpells(CalcState *state)
{
  Assert(state->top >= 1);
  // borrowed, not claimed: card code holds the id across the call (the
  // learn-row diff reads its prev list twice); the context frees it
  i32 *ids = GetList(state, (u32)state->stack[--state->top]);
  for (u32 i = 0; i < VecCount(ids); i++) LearnSpell((u32)ids[i]);
}

// <spellIds> ^ForgetSpells: forget each id in the list; unknown ids no-op.
// The diff idiom for a learn row: prev ^ForgetSpells picks ^LearnSpells.
void TrapForgetSpells(CalcState *state)
{
  Assert(state->top >= 1);
  i32 *ids = GetList(state, (u32)state->stack[--state->top]);
  for (u32 i = 0; i < VecCount(ids); i++) ForgetSpell((u32)ids[i]);
}

static bool InIdList(i32 *ids, u32 id)
{
  for (u32 i = 0; i < VecCount(ids); i++) {
    if ((u32)ids[i] == id) return true;
  }
  return false;
}

/*
title minLevel maxLevel school flags class known prechecked count -- picks/0
^ChooseSpells — the PURE Choose-N spell dialog (design.md "Leveling Up").
Filters: school 0 = any, flags a mask all of which must be set, class a
class-list hash (0 = any); known 1 restricts to the book (Spell Mastery
choosing FROM known spells) and drops the foreign-spell disabling.
prechecked (a list id, 0 = none) seeds the checks; count caps them.
Returns the picked ids as a list, or 0 when no candidate matched. NO
memory, NO side effects — the choice-sheet slots remember, the action
applies (a learn row follows with ^ForgetSpells/^LearnSpells; Magic
Initiate, Spell Mastery store into their slots). Spells another source
already learned or claimed list DISABLED unless they are prechecked.
*/
void TrapChooseSpells(CalcState *state)
{
  Assert(state->top >= 9);
  u32 count = (u32)state->stack[--state->top];
  u32 preId = (u32)state->stack[--state->top];
  bool knownOnly = state->stack[--state->top] != 0;
  u32 classList = (u32)state->stack[--state->top];
  u32 flags = (u32)state->stack[--state->top];
  u32 school = (u32)state->stack[--state->top];
  i32 maxLevel = state->stack[--state->top];
  i32 minLevel = state->stack[--state->top];
  u32 title = (u32)state->stack[--state->top];
  // borrowed: the caller's choices list often doubles as prechecked and
  // is read again after the dialog (the learn rows' forget-old pass)
  i32 *prechecked = preId ? GetList(state, preId) : 0;  // 0 = none

  Card **cands = 0;
  for (u32 i = 0; i < NumSpells(); i++) {
    Card *spell = GetSpellAt(i);
    i32 level = SpellLevel(spell);
    if (level < minLevel || level > maxLevel) continue;
    if (school && SpellSchool(spell) != school) continue;
    if ((SpellAttrs(spell) & flags) != flags) continue;
    if (!SpellInClass(classList, spell->id)) continue;
    if (knownOnly && !SpellKnown(spell->id)) continue;
    VecPush(cands, spell);
  }
  u32 num = VecCount(cands);
  if (num == 0) {
    FreeVec(cands);
    state->stack[state->top++] = 0;
    return;
  }

  bool *checked = Alloc((num + 1) * sizeof(bool));
  bool *disabled = Alloc(num * sizeof(bool));
  for (u32 i = 0; i < num; i++) {
    u32 id = cands[i]->id;
    checked[i] = InIdList(prechecked, id);
    disabled[i] = !checked[i] &&
        (knownOnly ? SpellLocked(id) : SpellKnown(id) || SpellLocked(id));
  }
  bool committed = RunChooseN(GetString(title), cands, checked, disabled,
      count);

  i32 result = 0;  // [B] cancels: no picks, the action's lone-0 path
  if (committed) {
    i32 *picks = 0;
    VecMakeRoom(picks, 1);  // a committed empty selection is still a list
    for (u32 i = 0; i < num; i++) {
      if (checked[i]) VecPush(picks, (i32)cands[i]->id);
    }
    result = (i32)AddList(state, picks);
  }
  Free(checked);
  Free(disabled);
  FreeVec(cands);
  state->stack[state->top++] = result;
}

// the prepare picker --------------------------------------------------------

/*
Spellcasting's Prepare Spell flow: one Choose-N dialog over the book's
LEVELED spells against PreparedSpells, pre-checked with the current
prepared set; committing syncs the user list to the checks. Cantrips
never appear — 2024 cantrips are known, not prepared ("You know three
Wizard cantrips of your choice"): a known cantrip is always ready, via
the claim in ^PreparedList. Feature-claimed (locked) spells stay out too;
they're prepared regardless and don't count against the maximum
(design.md "Magic Initiate").

Single-swap mode below is Memorize Spell's flow: leveled spells only,
already-prepared ones dimmed (the swap flow chooses what they replace),
and the picker closes after one successful prepare.
*/
static void PrepareLeveled(void)
{
  u32 max = StatValue("PreparedSpells");
  Card **cands = 0;
  for (u32 i = 0; i < NumSpells(); i++) {
    Card *spell = GetSpellAt(i);
    if (!SpellKnown(spell->id)) continue;  // preparing draws from the book
    if (SpellLevel(spell) == 0) continue;
    if (SpellLocked(spell->id)) continue;
    VecPush(cands, spell);
  }
  u32 num = VecCount(cands);
  if (num == 0) { FreeVec(cands); return; }

  bool *checked = Alloc((num + 1) * sizeof(bool));
  for (u32 i = 0; i < num; i++) checked[i] = SpellPrepared(cands[i]->id);
  if (RunChooseN("Prepare Spells", cands, checked, nil, max)) {
    for (u32 i = 0; i < num; i++) {
      bool has = SpellPrepared(cands[i]->id);
      if (checked[i] && !has) PrepareSpell(cands[i]->id);
      if (!checked[i] && has) UnprepareSpell(cands[i]->id);
    }
  }
  Free(checked);
  FreeVec(cands);
}

static Card **prepSpells = 0;   // vec, parallel to the menu items
static MenuItem *prepItems = 0;  // vec

static void PrepRefresh(void)
{
  for (u32 i = 0; i < VecCount(prepSpells); i++) {
    Card *spell = prepSpells[i];
    bool prep = SpellPrepared(spell->id);
    prepItems[i].detail = prep ? prepStrs[SpellLevel(spell)] : levelStrs[SpellLevel(spell)];
    prepItems[i].disabled = prep;
  }
}

static void PrepSelect(Menu *menu, i32 index)
{
  RunSpellDetail(prepSpells[index]);
  PrepRefresh();
}

static void RunMemorizeSwap(void)
{
  prepSpells = 0;
  prepItems = 0;

  for (u32 i = 0; i < NumSpells(); i++) {
    Card *spell = GetSpellAt(i);
    if (!SpellKnown(spell->id)) continue;  // preparing draws from the book
    if (SpellLevel(spell) == 0) continue;
    VecPush(prepSpells, spell);
    MenuItem item;
    item.label = GetString(spell->id);
    item.handler = nil;
    item.detail = nil;
    item.disabled = false;
    VecPush(prepItems, item);
  }
  PrepRefresh();

  Menu menu;
  InitMenu(&menu, prepItems, VecCount(prepItems));
  menu.onSelect = PrepSelect;

  i32 choice;
  while ((choice = RunMenu(&menu)) >= 0) {
    Card *spell = prepSpells[choice];
    u32 version = PreparedVersion();
    PrepareWithSwap(spell);
    PrepRefresh();
    if (PreparedVersion() != version) break;
  }

  FreeVec(prepSpells);
  FreeVec(prepItems);
  prepSpells = 0;
  prepItems = 0;
}

void RunPreparePicker(void)
{
  PrepareLeveled();
}

// traps -------------------------------------------------------------------

// ^PrepareSpell: Spellcasting's Prepare Spell flow
void TrapPrepareSpell(CalcState *state)
{
  RunPreparePicker();
}

// ^SwapSpell: Memorize Spell's single-swap prepare flow
void TrapSwapSpell(CalcState *state)
{
  RunMemorizeSwap();
}

// ^PreparedList: pushes the user-edited prepared list — Spellcasting's
// answer to "preparedspells"
void TrapPreparedList(CalcState *state)
{
  u32 *user = UserPrepared();
  i32 *copy = 0;
  VecMakeRoom(copy, 1);  // allocate even when empty; nil table entries mean claimed
  for (u32 i = 0; i < VecCount(user); i++) {
    VecPush(copy, (i32)user[i]);
  }
  // cantrips are known, not prepared (2024: "You know three Wizard
  // cantrips of your choice") — every known cantrip is claimed ready
  for (u32 i = 0; i < NumKnown(); i++) {
    u32 id = KnownSpellAt(i);
    if (SpellLevel(GetSpell(id)) == 0) VecPush(copy, (i32)id);
  }
  state->stack[state->top++] = AddList(state, copy);
}







// the level-group picker rows, shared by ^PickSpell's inner menu detail
static Card **pickCands;
static char *pickLevelLabels[] = {
  "Cantrips", "Level 1", "Level 2", "Level 3", "Level 4",
  "Level 5", "Level 6", "Level 7", "Level 8", "Level 9",
};

static void PickSpellSelect(Menu *menu, i32 index)
{
  RunSpellDetail(pickCands[index]);
}

// one level's spells as a single-select menu; on a pick, stores the chosen
// id in *out and returns true
static bool PickSpellFromLevel(char *title, i32 level, u32 current, u32 *out)
{
  Card **cands = 0;   // vec
  MenuItem *items = 0;  // vec
  u32 sel = 0;
  for (u32 i = 0; i < NumSpells(); i++) {
    Card *spell = GetSpellAt(i);
    if (SpellLevel(spell) != level) continue;
    if (spell->id == current) sel = VecCount(items);
    VecPush(cands, spell);
    MenuItem item = {0};
    item.label = GetString(spell->id);
    VecPush(items, item);
  }
  pickCands = cands;
  Menu menu;
  InitMenuTitled(&menu, title, items, VecCount(items));
  menu.selected = sel;
  menu.onSelect = PickSpellSelect;
  i32 choice = RunMenu(&menu);
  bool picked = choice >= 0;
  if (picked) *out = cands[choice]->id;
  pickCands = 0;
  FreeVec(cands);
  FreeVec(items);
  return picked;
}

// <title> <current> ^PickSpell -- spellId: a single spell chosen from the
// whole database, browsed by level; current (0 = none) preselects its
// level. Pushes the chosen id, or 0 when dismissed (leaving current as-is
// is the caller's job — 0 means "no change").
void TrapPickSpell(CalcState *state)
{
  Assert(state->top >= 2);
  u32 current = (u32)state->stack[--state->top];
  u32 title = (u32)state->stack[--state->top];

  u32 avail[ArrayCount(pickLevelLabels)] = {0};
  for (u32 i = 0; i < NumSpells(); i++) avail[SpellLevel(GetSpellAt(i))]++;

  MenuItem items[ArrayCount(pickLevelLabels)] = {0};
  for (u32 i = 0; i < ArrayCount(pickLevelLabels); i++) {
    items[i].label = pickLevelLabels[i];
    items[i].disabled = avail[i] == 0;
  }
  Menu menu;
  InitMenuTitled(&menu, GetString(title), items, ArrayCount(pickLevelLabels));
  if (current) menu.selected = (u32)SpellLevel(GetSpell(current));

  // [B] in a level's list returns here; picking a spell closes both
  for (;;) {
    i32 level = RunMenu(&menu);
    if (level < 0) { state->stack[state->top++] = 0; return; }
    u32 chosen = 0;
    if (PickSpellFromLevel(pickLevelLabels[level], level, current, &chosen)) {
      state->stack[state->top++] = chosen;
      return;
    }
  }
}

// <spellId> <current> ^PickLevel -- level: the cast level for a Spell
// Scroll of this spell — a menu from the spell's own level up to 9,
// preselected at current. A cantrip has only one level, returned without a
// menu. On dismiss, keeps current (floored at the spell's base level).
void TrapPickLevel(CalcState *state)
{
  Assert(state->top >= 2);
  i32 current = state->stack[--state->top];
  u32 spellId = (u32)state->stack[--state->top];
  i32 base = SpellLevel(GetSpell(spellId));
  if (base <= 0) { state->stack[state->top++] = 0; return; }

  MenuItem items[ArrayCount(pickLevelLabels)] = {0};
  i32 rowLevel[ArrayCount(pickLevelLabels)];
  u32 n = 0, sel = 0;
  for (i32 lv = base; lv < (i32)ArrayCount(pickLevelLabels); lv++) {
    if (lv == current) sel = n;
    items[n].label = pickLevelLabels[lv];
    rowLevel[n] = lv;
    n++;
  }
  Menu menu;
  InitMenuTitled(&menu, "Scroll Level", items, n);
  menu.selected = sel;
  i32 choice = RunMenu(&menu);
  i32 result = choice >= 0 ? rowLevel[choice] : Max(current, base);
  state->stack[state->top++] = result;
}

// <spellId> ^SpellFlags: the spell's flag bits
void TrapSpellFlags(CalcState *state)
{
  Assert(state->top >= 1);
  u32 spellId = (u32)state->stack[state->top - 1];
  state->stack[state->top - 1] = SpellAttrs(GetSpell(spellId));
}

// <spellId> ^SpellSchool: the spell's school as a string hash
void TrapSpellSchool(CalcState *state)
{
  Assert(state->top >= 1);
  u32 spellId = (u32)state->stack[state->top - 1];
  state->stack[state->top - 1] = SpellSchool(GetSpell(spellId));
}

// <spellId> ^SpellKnown: whether the spell is in the character's book
void TrapSpellKnown(CalcState *state)
{
  Assert(state->top >= 1);
  u32 spellId = (u32)state->stack[state->top - 1];
  state->stack[state->top - 1] = SpellKnown(spellId);
}

// <spellId> ^SpellLevel: the record's spell level (0 = cantrip)
void TrapSpellLevel(CalcState *state)
{
  Assert(state->top >= 1);
  u32 spellId = (u32)state->stack[state->top - 1];
  state->stack[state->top - 1] = SpellLevel(GetSpell(spellId));
}

// <spellId> ^SpellPrepared: in the prepared union? (the user list, the
// claims, known cantrips) — castoffers' ready gate, with ^SpellKnown
void TrapSpellPrepared(CalcState *state)
{
  Assert(state->top >= 1);
  u32 spellId = (u32)state->stack[state->top - 1];
  state->stack[state->top - 1] = SpellPrepared(spellId);
}

// <spellId> ^SpellDuration -- hash: the record's duration hash (an interned
// display string), a plain record read like ^SpellSchool. An authored
// companion's duration row is "<Name>" ^SpellDuration ^Label; the generic
// "Spell (Name)" row builds the same display in C (effect.c).
void TrapSpellDuration(CalcState *state)
{
  Assert(state->top >= 1);
  u32 spellId = (u32)state->stack[state->top - 1];
  state->stack[state->top - 1] = (i32)SpellDuration(GetSpell(spellId));
}

