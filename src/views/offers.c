#include "kit.h"
#include "calc.h"
#include "hooks.h"
#include "feature.h"
#include "card.h"
#include "traps.h"
#include "ui.h"
#include "views.h"

/*
The offer engine (design.md "Leveling Up"): every offer-backed checklist
— a rest's, a level-up's, a card's setup — is built and run here. A flow
resets the build, pushes its own built-in steps, collects a hook's
offers, and runs the result; a card's setup checklist (RunFeatureSetup)
is the same machinery over the "setup" hook, scoped to one owner.

An offer callback leaves (action, label), optionally with a third
REMEMBERED value seeding the row checked — 1 bare, >1 a string shown in
the dimmed value column — or leaves nothing (imperative recharges) or 0
(a declined offer). A running action may likewise leave a value, updating
its row live. Same-label offers collapse to the first, as everywhere.

Reentrancy is the C stack: the module points at the innermost build/run,
and RunFeatureSetup parks the pointer around its own — so a setup
checklist nests freely inside another checklist (a feat row granting a
card whose setup opens on top).
*/

typedef struct {
  u8 *action;             // an offer's bytecode (nil for other kinds)
  void *owner;            // offer/setup row: the backing card entity
  void (*builtin)(void);  // a flow's built-in step (Spend Hit Dice)
  u32 label;              // offer label hash, for same-label collapse
  bool isDone;            // the closing row
  bool isSetup;           // opens the owner's setup checklist
  char text[28];          // the row label (owned)
  char *value;            // the remembered/returned choice, or nil
  u8 checked;             // seeded done state
} OfferEntry;

typedef struct OfferRun {
  OfferEntry *entries;  // vec, alive for one build+run
  MenuItem *items;
  bool *done;
  Checklist cl;
  bool live;
} OfferRun;

static OfferRun outermost;      // the rests'/level-up's build
static OfferRun *run = &outermost;

static void SetEntryText(OfferEntry *e, char *text)
{
  u32 n = 0;
  for (char *s = text; s && *s && n < sizeof(e->text) - 1; s++) {
    e->text[n++] = *s;
  }
  e->text[n] = 0;
}

// start building the outermost checklist (a rest, a level-up)
void OfferReset(void)
{
  run = &outermost;
  FreeVec(run->entries);
  run->entries = 0;
  run->live = false;
}

// a flow's own built-in step, ahead of the collected offers
void OfferPushStep(char *label, void (*fn)(void))
{
  OfferEntry e = {0};
  e.builtin = fn;
  SetEntryText(&e, label);
  VecPush(run->entries, e);
}

static void CollectOffersOwned(char *hook, void *only)
{
  // snapshot, like every firing: a callback may register or unregister
  HookSnap *snap = SnapshotHookVec(HashStr(hook));
  for (u32 n = 0; n < VecCount(snap); n++) {
    if (only && snap[n].owner != only) continue;
    void *prev = SetCurrentEntity(snap[n].owner);  // a callback may read state
    CalcState st;
    InitCalcState(&st);
    st.pc = snap[n].code;
    Eval(&st);
    if (st.top == 2 || st.top == 3) {
      u32 remembered = 0;
      if (st.top == 3) remembered = (u32)st.stack[--st.top];
      u32 label = st.stack[--st.top];
      u8 *action = (u8*)st.stack[--st.top];
      bool dup = false;
      for (u32 i = 0; i < VecCount(run->entries); i++) {
        if (run->entries[i].action && run->entries[i].label == label) {
          dup = true;
        }
      }
      if (!dup) {
        OfferEntry e = {0};
        e.action = action;
        e.owner = snap[n].owner;
        e.label = label;
        e.checked = remembered != 0;
        e.value = remembered > 1 ? GetString(remembered) : nil;
        SetEntryText(&e, GetString(label));
        VecPush(run->entries, e);
      }
    } else {
      Assert(st.top == 0 || (st.top == 1 && st.stack[0] == 0));
    }
    st.top = 0;
    FreeContext(&st);
    SetCurrentEntity(prev);
  }
  FreeVec(snap);
}

void CollectOffers(char *hook)
{
  CollectOffersOwned(hook, nil);
}

// does the feature currently yield any setup offers? (each callback is
// evaluated; the gates are pure state reads)
static bool FeatureSetupPending(void *owner)
{
  bool any = false;
  HookSnap *snap = SnapshotHookVec(HashStr("setup"));
  for (u32 n = 0; n < VecCount(snap); n++) {
    if (snap[n].owner != owner) continue;
    void *prev = SetCurrentEntity(snap[n].owner);
    CalcState st;
    InitCalcState(&st);
    st.pc = snap[n].code;
    Eval(&st);
    if (st.top == 2 || st.top == 3) any = true;
    st.top = 0;
    FreeContext(&st);
    SetCurrentEntity(prev);
  }
  FreeVec(snap);
  return any;
}

/*
Pending-setup rows: one row per feature granted at-or-after index
`before` in the granted list whose setup is still unfinished — how
silently granted features' choices surface (a level's new subclass
features). The row is titled with the card's name and opens its setup
checklist.
*/
void PushPendingSetup(u32 before)
{
  Feature **granted = GrantedFeatures();
  OfferEntry *rows = 0;  // vec
  for (u32 i = before; i < VecCount(granted); i++) {
    if (!FeatureSetupPending(granted[i])) continue;
    OfferEntry e = {0};
    e.isSetup = true;
    e.owner = granted[i];
    SetEntryText(&e, GetString(granted[i]->def->id));
    VecPush(rows, e);
  }
  // the setup rows LEAD the checklist: first-assignment choices before
  // the recurring offers (design.md "Leveling Up"), so they insert at
  // the front of whatever CollectOffers already gathered
  u32 n = VecCount(rows);
  if (n) {
    u32 old = VecCount(run->entries);
    for (u32 i = 0; i < n; i++) VecPush(run->entries, rows[i]);  // grow
    for (i32 i = (i32)old - 1; i >= 0; i--) {
      run->entries[i + n] = run->entries[i];
    }
    for (u32 i = 0; i < n; i++) run->entries[i] = rows[i];
  }
  FreeVec(rows);
}

// A card offer: run its stored action in the offering card's context.
// The returned value: >1 a string for the dimmed column, 1 a bare
// checked flag, 0 nothing chosen (an emptied set keeps no text).
static void RunOfferAction(u32 i)
{
  OfferEntry *e = &run->entries[i];
  void *prev = SetCurrentEntity(e->owner);
  CalcState st;
  InitCalcState(&st);
  st.pc = e->action;
  Eval(&st);
  Assert(st.top <= 1);
  if (st.top == 1) {
    u32 v = (u32)st.stack[0];
    e->value = v > 1 ? GetString(v) : nil;
    run->items[i].detail = e->value;
    // the value can widen the row: re-layout around it (the input path
    // draws the new window when this action returns)
    ChecklistGrow(&run->cl, run->items, run->done, VecCount(run->entries));
  }
  st.top = 0;
  FreeContext(&st);
  SetCurrentEntity(prev);
}

/*
An entry's work may grant features — the subclass pick's
^GrantClassFeatures pulls in every subclass feature owed. Their pending
setup rows join THIS checklist immediately, appended ahead of the Done
row (append, not front-insert: the checklist's done[] marks and selection
are index-parallel and must not shift), and ChecklistGrow relayouts the
open window around them.
*/
static void AppendPendingSetup(u32 before)
{
  Feature **granted = GrantedFeatures();
  u32 added = 0;
  for (u32 i = before; i < VecCount(granted); i++) {
    if (!FeatureSetupPending(granted[i])) continue;
    OfferEntry e = {0};
    e.isSetup = true;
    e.owner = granted[i];
    SetEntryText(&e, GetString(granted[i]->def->id));
    VecPush(run->entries, e);
    added++;
  }
  if (added == 0) return;

  // keep Done last: rotate it past the appended rows
  u32 n = VecCount(run->entries);
  u32 doneIdx = n - added - 1;
  bool doneMark = run->done[doneIdx];
  OfferEntry doneE = run->entries[doneIdx];
  for (u32 k = doneIdx; k < n - 1; k++) {
    run->entries[k] = run->entries[k + 1];
  }
  run->entries[n - 1] = doneE;

  MenuItem *items = Alloc(n * sizeof(MenuItem));
  bool *done = Alloc(n * sizeof(bool));
  for (u32 i = 0; i < n; i++) {
    items[i].label = run->entries[i].text;
    items[i].handler = nil;
    items[i].detail = run->entries[i].value;
    items[i].disabled = false;
    done[i] = i < doneIdx ? run->done[i] : run->entries[i].checked;
  }
  done[n - 1] = doneMark;
  Free(run->items);
  Free(run->done);
  run->items = items;
  run->done = done;
  ChecklistGrow(&run->cl, items, done, n);
}

static void RunEntry(u32 i)
{
  OfferEntry *e = &run->entries[i];
  if (e->isDone) {
    CloseRunningChecklist();
    return;
  }
  u32 before = VecCount(GrantedFeatures());
  if (e->isSetup) RunFeatureSetup(e->owner, e->text);
  else if (e->builtin) e->builtin();
  else if (e->action) RunOfferAction(i);
  if (VecCount(GrantedFeatures()) > before) AppendPendingSetup(before);
}

static void EntrySelect(u32 i)
{
  OfferEntry *e = &run->entries[i];
  if (e->owner) ShowCardDetail(e->owner);
}

// Runs the built checklist, then frees the build. Reports how it closed:
// true for Done (or an empty list), false for [B] — a setup checklist's
// caller may read [B] as cancelling the enclosing pick.
static bool RunEntries(char *title)
{
  u32 num = VecCount(run->entries);
  if (num == 0) {
    FreeVec(run->entries);
    run->entries = 0;
    return true;
  }
  OfferEntry doneE = {0};
  doneE.isDone = true;
  SetEntryText(&doneE, "Done");  // every checklist ends with an exit
  VecPush(run->entries, doneE);
  num++;

  run->items = Alloc(num * sizeof(MenuItem));
  run->done = Alloc(num * sizeof(bool));
  for (u32 i = 0; i < num; i++) {
    run->items[i].label = run->entries[i].text;
    run->items[i].handler = nil;
    run->items[i].detail = run->entries[i].value;
    run->items[i].disabled = false;
  }
  InitChecklist(&run->cl, title, run->items, run->done, num, RunEntry);
  // after init, which zeroes done[]: seed the remembered checks
  for (u32 i = 0; i < num; i++) run->done[i] = run->entries[i].checked;
  run->cl.onSelect = EntrySelect;
  run->live = true;
  RunChecklist(&run->cl);
  run->live = false;
  bool completed = run->cl.close;  // the Done row closed it

  Free(run->items);
  Free(run->done);
  run->items = 0;
  run->done = 0;
  FreeVec(run->entries);
  run->entries = 0;
  return completed;
}

bool RunOfferChecklist(char *title)
{
  return RunEntries(title);
}

/*
The EDIT presentation (design.md "Cards"): the same offer rows as the
card's setup, plus its "editoffers" extras, as a PLAIN MENU — random
access, no check state, no Done row, [B] leaves. Editing is revisiting,
so nothing advances or completes; each run rebuilds the rows (an action
may change a remembered value) with the selection kept.
*/
static void *editMenuOwner;

static void EditMenuSelect(Menu *menu, i32 index)
{
  if (editMenuOwner) ShowCardDetail(editMenuOwner);
}

// run an edit row's action; the rebuild reads back any changed value
static void RunEditAction(OfferEntry *e)
{
  void *prev = SetCurrentEntity(e->owner);
  CalcState st;
  InitCalcState(&st);
  st.pc = e->action;
  Eval(&st);
  Assert(st.top <= 1);
  st.top = 0;
  FreeContext(&st);
  SetCurrentEntity(prev);
}

void RunFeatureEditMenu(void *owner, char *title)
{
  u32 sel = 0;
  for (;;) {
    OfferRun build = {0};
    OfferRun *prev = run;
    run = &build;
    CollectOffersOwned("setup", owner);
    CollectOffersOwned("editoffers", owner);
    run = prev;
    OfferEntry *entries = build.entries;
    u32 num = VecCount(entries);
    if (num == 0) return;

    // a single row is no menu: run it directly (the subclass card's one
    // setup opens its own titled chooser)
    if (num == 1) {
      RunEditAction(&entries[0]);
      FreeVec(entries);
      return;
    }

    MenuItem *items = Alloc(num * sizeof(MenuItem));
    for (u32 i = 0; i < num; i++) {
      items[i].label = entries[i].text;
      items[i].handler = nil;
      items[i].detail = entries[i].value;
      items[i].disabled = false;
      items[i].leaf = false;
    }
    Menu menu;
    InitMenuTitled(&menu, title, items, num);
    menu.onSelect = EditMenuSelect;
    if (sel >= num) sel = num - 1;
    menu.selected = sel;
    editMenuOwner = owner;
    i32 choice = RunMenu(&menu);
    editMenuOwner = nil;
    if (choice >= 0) {
      sel = (u32)choice;
      RunEditAction(&entries[choice]);
    }
    Free(items);
    FreeVec(entries);
    if (choice < 0) return;
  }
}

/*
Run a feature's pending choices — its "setup" offers — as the feature's
own NESTED checklist, titled with the card's name. The module's run
pointer parks on the C stack around it, so this works from inside
another checklist (a feat row whose grant opens the new card's setup)
and from a pending-setup row alike. No pending offers, no dialog.
*/
bool RunFeatureSetup(void *owner, char *title)
{
  OfferRun nested = {0};
  OfferRun *prev = run;
  run = &nested;

  CollectOffersOwned("setup", owner);
  // features this card granted from its onadd (a background's origin feat)
  // are quiet grants; surface their setups as rows on this checklist, so
  // the player does them here rather than in a sprung dialog
  u32 src = FeatureSourceId((Feature*)owner);
  Feature **granted = GrantedFeatures();
  for (u32 i = 0; i < VecCount(granted); i++) {
    if (granted[i]->source != src) continue;
    if (!FeatureSetupPending(granted[i])) continue;
    OfferEntry e = {0};
    e.isSetup = true;
    e.owner = granted[i];
    SetEntryText(&e, GetString(granted[i]->def->id));
    VecPush(run->entries, e);
  }
  bool completed = RunEntries(title);

  run = prev;
  return completed;
}
