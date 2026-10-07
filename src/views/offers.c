#include "kit.h"
#include "calc.h"
#include "hooks.h"
#include "feature.h"
#include "instance.h"
#include "card.h"
#include "traps.h"
#include "ui.h"
#include "views.h"

// the owner's named state slot, or nil when the owner isn't an instance
static i32 *OwnerSlot(void *owner, u32 nameHash)
{
  Instance *inst = InstanceForEntity(owner);
  return inst ? InstanceSlot(inst, nameHash) : nil;
}

/*
The offer engine (design.md "Leveling Up", card authoring.md "Leveling up
and the choice sheet"): every checklist — a rest's, a level-up's, a card's
setup — is built and run here. A flow resets the build, pushes its own
built-in steps, collects a hook's OPTION RECORDS, and runs the result.

An interactive hook (setup / levelupactions / shortrest.rows /
longrest.rows) evaluates, per callback, to a LIST of
records:

    {label {slotNames} action}     optional 4th element: a value quote

label is a string hash; {slotNames} is the row's MEMORY — the owning
card's state slots the checklist reads into the action and writes back;
action is a quote `choices -- label choices'` (a single 0 return =
CANCEL); the value quote computes the dimmed column (default: the first
nonzero slot as a string hash). A row is CHECKED iff its slots hold a
choice, so the picks live in ordinary card state and save for free.

Slot mediation: before a row's action runs, its slots are read into
`choices` (all-zero / slotless passes 0); on completion the returned
choices are written back, zero-filling unused slots. Cancel writes
nothing and neither checks nor advances; completing an unchecked row
checks it and advances; completing an already-checked row leaves the
cursor put.

Mid-sitting grants and revokes are the OnFeatureChange observer's: a
newcomer's setup rows join ahead of Done, a revoked card's rows leave.
The notifications queue during the running action and apply once it
returns (no reshaping under a live pointer). Sitting order:
background → species → class → sitting-appendees.

Reentrancy is the C stack: the module points at the innermost build/run,
and RunFeatureSetup parks the pointer around its own.
*/

typedef struct {
  void *owner;            // the owning card instance (the record's context)
  u8 *action;             // the row's action quote; nil for a built-in step
  void (*builtin)(void);  // a flow's built-in step (Spend Hit Dice)
  u32 *slots;             // vec of slot-name hashes (owned); nil/empty slotless
  u32 label;              // label hash, for same-label collapse
  bool isDone;            // the closing row
  i32 pool;               // an Edit menu pool entry: its slot + 1, or 0
  bool onedit;            // an Edit menu entry that runs the card's onedit
  char text[28];          // the row label (owned)
  char *value;            // the remembered-value column, or nil (the
                          // sitting's dimmed right column and the Edit menu)
  u8 checked;             // seeded / live done state
} OfferEntry;

typedef struct OfferRun {
  OfferEntry *entries;  // vec (Done last while running)
  MenuItem *items;
  bool *done;
  Checklist cl;
  bool live;
  i32 activeRow;        // the row whose action is running, or -1
  Feature **added;      // vec: features granted during the running action
  Feature **removed;    // vec: features revoked during the running action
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

static void FreeEntries(void)
{
  for (u32 i = 0; i < VecCount(run->entries); i++) {
    FreeVec(run->entries[i].slots);
  }
  FreeVec(run->entries);
  run->entries = 0;
}

// start building the outermost checklist (a rest, a level-up)
void OfferReset(void)
{
  run = &outermost;
  FreeEntries();
  FreeVec(run->added);   run->added = 0;
  FreeVec(run->removed); run->removed = 0;
  run->live = false;
  run->activeRow = -1;
}

// a flow's own built-in step, ahead of the collected records
void OfferPushStep(char *label, void (*fn)(void))
{
  OfferEntry e = {0};
  e.builtin = fn;
  SetEntryText(&e, label);
  VecPush(run->entries, e);
}

// evaluate a value quote in the owner's context; its display hash -> a
// GetString result (nil for 0/1, a bare check with no text)
static char *EvalValue(void *owner, u8 *quote)
{
  void *prev = SetCurrentEntity(owner);
  CalcState st;
  InitCalcState(&st);
  st.pc = quote;
  Eval(&st);
  Assert(st.auxTop == 0);
  u32 v = st.top >= 1 ? (u32)st.stack[st.top - 1] : 0;
  st.top = 0;
  FreeContext(&st);
  SetCurrentEntity(prev);
  return v > 1 ? GetString(v) : nil;
}

/*
Collect a hook's option records into rows. Each callback (filtered to
`only` when non-nil) leaves a LIST of records; each record is
{label {slotNames} action [value]}. A 0 in the list is a DROPPED row —
a card emits a conditional row as `cond {record} *` (Magic Initiate's
Spell List, present only while its version is provisional). `collapse`
drops a same-label duplicate against the rows already gathered — the
recurring-offers rule. The row seeds CHECKED (and its value column)
from the owner's current slot values: a nonzero slot is a remembered
choice.
*/
static void CollectRecords(char *hook, void *only, bool collapse)
{
  u32 hookId = HashStr(hook);
  HookSnap *snap = SnapshotHookVec(hookId);
  for (u32 n = 0; n < VecCount(snap); n++) {
    if (only && snap[n].owner != only) continue;
    if (!HookStillLive(hookId, snap[n].code, snap[n].owner)) continue;
    void *prev = SetCurrentEntity(snap[n].owner);  // a callback reads state
    CalcState st;
    InitCalcState(&st);
    st.pc = snap[n].code;
    Eval(&st);
    Assert(st.auxTop == 0);
    // one list on top: the records (id 0 is the empty {} — no rows)
    if (st.top >= 1 && st.stack[st.top - 1] != 0) {
      i32 *recs = GetList(&st, (u32)st.stack[st.top - 1]);
      for (u32 r = 0; r < VecCount(recs); r++) {
        if (!recs[r]) continue;  // a 0 entry is a dropped row
        i32 *rec = GetList(&st, (u32)recs[r]);
        Assert(VecCount(rec) >= 2);
        u32 label = (u32)rec[0];
        if (collapse) {
          bool dup = false;
          for (u32 i = 0; i < VecCount(run->entries); i++) {
            if (run->entries[i].action && run->entries[i].label == label) {
              dup = true;
            }
          }
          if (dup) continue;
        }
        i32 *slotList = GetList(&st, (u32)rec[1]);
        OfferEntry e = {0};
        e.owner = snap[n].owner;
        e.action = VecCount(rec) >= 3 ? (u8*)rec[2] : nil;
        e.label = label;
        SetEntryText(&e, GetString(label));
        for (u32 s = 0; s < VecCount(slotList); s++) {
          VecPush(e.slots, (u32)slotList[s]);
        }
        // checked iff a slot holds a choice; the value is the first such
        // slot (a string hash) unless the record authors a value quote
        u32 seed = 0;
        for (u32 s = 0; s < VecCount(e.slots); s++) {
          i32 *sp = OwnerSlot(snap[n].owner, e.slots[s]);
          i32 v = sp ? *sp : 0;
          if (v && !seed) seed = (u32)v;
        }
        e.checked = seed != 0;
        if (e.checked) {
          e.value = (VecCount(rec) >= 4 && rec[3])
              ? EvalValue(snap[n].owner, (u8*)rec[3])
              : (seed > 1 ? GetString(seed) : nil);
        }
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
  CollectRecords(hook, nil, true);
}

/*
The level's pending setup rows: for every feature whose id is at or after
`firstId` (the sweep's newcomers this level), flatten its setup
records onto the checklist. They LEAD the recurring rows already
collected, ordered background → species → class (stable within an axis
keeps grant order) per design.md "Leveling Up".
*/
void PushPendingSetup(u32 firstId)
{
  Feature **pend = 0;  // vec, in background -> species -> class order
  for (int ax = 0; ax <= 3; ax++) {
    for (u32 i = 0; i < NumFeatures(); i++) {
      Feature *f = FeatureAt(i);
      if (f->id >= firstId && !f->removing && FeatureAxisOrder(f) == ax) {
        VecPush(pend, f);
      }
    }
  }
  if (!pend) return;

  // the setup rows lead: gather them ahead of the recurring rows
  OfferEntry *recurring = run->entries;
  run->entries = 0;
  for (u32 i = 0; i < VecCount(pend); i++) {
    CollectRecords("setup", pend[i], false);
  }
  for (u32 i = 0; i < VecCount(recurring); i++) {
    VecPush(run->entries, recurring[i]);
  }
  FreeVec(recurring);
  FreeVec(pend);
}

/*
Run a row's action under its owning instance (slot mediation). The named
slots are read into the action's `choices` input — all-zero or slotless
passes 0 (never completed) — and the return applied. Contract:
`choices -- label choices'`; a single 0 return is CANCEL. On completion
the returned choices are written back (zero-filling unused slots) and
*value takes the returned label's string (nil for a bare 0). Returns
true on completion, false on cancel.
*/
static bool RunRecordAction(void *owner, u32 *slots, u8 *action, char **value)
{
  u32 ns = VecCount(slots);
  void *prev = SetCurrentEntity(owner);
  CalcState st;
  InitCalcState(&st);

  i32 *vals = 0;  // vec
  bool any = false;
  for (u32 s = 0; s < ns; s++) {
    i32 *sp = OwnerSlot(owner, slots[s]);
    i32 v = sp ? *sp : 0;
    VecPush(vals, v);
    if (v) any = true;
  }
  if (ns && any) st.stack[st.top++] = AddList(&st, vals);
  else { FreeVec(vals); st.stack[st.top++] = 0; }

  st.pc = action;
  Eval(&st);
  Assert(st.auxTop == 0);

  bool completed;
  if (st.top == 1 && st.stack[0] == 0) {
    completed = false;  // cancel: no writeback, no check, no advance
  } else {
    Assert(st.top == 2);
    u32 choicesID = (u32)st.stack[--st.top];  // choices' on top
    u32 label = (u32)st.stack[--st.top];
    i32 *choices = choicesID ? ClaimList(&st, choicesID) : 0;
    for (u32 s = 0; s < ns; s++) {
      i32 *sp = OwnerSlot(owner, slots[s]);
      if (sp) *sp = s < VecCount(choices) ? choices[s] : 0;  // zero-fill
    }
    FreeVec(choices);
    if (value) *value = label > 1 ? GetString(label) : nil;
    completed = true;
  }

  st.top = 0;
  FreeContext(&st);
  SetCurrentEntity(prev);
  return completed;
}

static bool InstanceGranted(Feature *feat)
{
  return FeatureForEntity(feat) != nil;
}

static bool OwnerHasRows(void *owner)
{
  for (u32 i = 0; i < VecCount(run->entries); i++) {
    if (run->entries[i].owner == owner) return true;
  }
  return false;
}

// the dimmed right column: the row's remembered value; a row with no
// value yet shows its ORIGINATING card's name instead (when it isn't
// the row's own label) — orientation on the flattened sheet, where many
// cards' rows interleave
static char *EntryDetail(OfferEntry *e)
{
  if (e->value) return e->value;
  if (e->owner && EntityCardId(e->owner) != e->label) {
    return EntityCardName(e->owner);
  }
  return nil;
}

// keep the Done row last after an append past it (its mark and the
// selection are index-parallel; a running row sits before Done, so the
// rotation never shifts it)
static void MoveDoneToEnd(void)
{
  u32 n = VecCount(run->entries);
  for (u32 d = 0; d + 1 < n; d++) {
    if (!run->entries[d].isDone) continue;
    OfferEntry done = run->entries[d];
    for (u32 k = d; k + 1 < n; k++) run->entries[k] = run->entries[k + 1];
    run->entries[n - 1] = done;
    if ((i32)d < run->activeRow) run->activeRow--;
    return;
  }
}

// apply the running action's queued grants/revokes to the open list: a
// revoked card's rows leave (fixing the running row's index), a
// newcomer's setup rows join ahead of Done (design.md's OnFeatureChange)
static void ApplyFeatureChanges(void)
{
  for (u32 r = 0; r < VecCount(run->removed); r++) {
    Feature *feat = run->removed[r];  // may be freed: pointer compare only
    for (u32 k = 0; k < VecCount(run->entries); ) {
      if (run->entries[k].owner == feat && !run->entries[k].isDone) {
        FreeVec(run->entries[k].slots);
        VecDelete(run->entries, k);
        if ((i32)k == run->activeRow) run->activeRow = -1;  // the running row left
        else if ((i32)k < run->activeRow) run->activeRow--;
      } else k++;
    }
  }
  for (u32 a = 0; a < VecCount(run->added); a++) {
    Feature *feat = run->added[a];
    if (!InstanceGranted(feat)) continue;  // granted then revoked: skip
    if (OwnerHasRows(feat)) continue;      // already present
    CollectRecords("setup", feat, false);  // appends past Done
    MoveDoneToEnd();
  }
  FreeVec(run->added);   run->added = 0;
  FreeVec(run->removed); run->removed = 0;
}

// rebuild the menu arrays from the entries (values, checks, and any
// add/remove) and relayout the open window in place
static void RebuildAndGrow(void)
{
  u32 n = VecCount(run->entries);
  Free(run->items);
  Free(run->done);
  run->items = Alloc(n * sizeof(MenuItem));
  run->done = Alloc(n * sizeof(bool));
  for (u32 i = 0; i < n; i++) {
    run->items[i].label = run->entries[i].text;
    run->items[i].handler = nil;
    run->items[i].detail = EntryDetail(&run->entries[i]);
    run->items[i].disabled = false;
    run->done[i] = run->entries[i].checked;
  }
  ChecklistGrow(&run->cl, run->items, run->done, n);
}

// the OnFeatureChange observer: queue the change; ApplyFeatureChanges
// folds it in when the running action returns (no reshaping mid-Eval).
// A single global observer, gated on the innermost build being live.
static void ObserveFeatureChange(Feature *feat, bool granted)
{
  if (!run->live) return;
  if (granted) VecPush(run->added, feat);
  else VecPush(run->removed, feat);
}

static void RunEntry(u32 i)
{
  Checklist *cl = &run->cl;
  if (run->entries[i].isDone) {
    CloseRunningChecklist();
    return;
  }

  bool wasChecked = run->entries[i].checked;
  bool builtin = run->entries[i].builtin != nil;
  char *newValue = run->entries[i].value;
  bool completed = true;

  run->activeRow = (i32)i;
  if (builtin) {
    run->entries[i].builtin();
  } else if (run->entries[i].action) {
    completed = RunRecordAction(run->entries[i].owner, run->entries[i].slots,
        run->entries[i].action, &newValue);
  }

  // fold in this action's mid-sitting grants/revokes; the running row's
  // index survives the reshape as run->activeRow
  ApplyFeatureChanges();
  if (run->activeRow < 0) {  // the action revoked its own row's card
    RebuildAndGrow();
    if (cl->selected >= VecCount(run->entries)) cl->selected = VecCount(run->entries) - 1;
    return;
  }
  u32 j = (u32)run->activeRow;
  run->activeRow = -1;
  OfferEntry *e = &run->entries[j];

  // check state is the ground truth "the slots hold a choice"; a slotless
  // or built-in row checks within the sitting on completion
  bool nowChecked;
  if (!completed) {
    nowChecked = wasChecked;  // cancel changes nothing
  } else if (builtin || VecCount(e->slots) == 0) {
    nowChecked = true;
  } else {
    nowChecked = false;
    for (u32 s = 0; s < VecCount(e->slots); s++) {
      i32 *sp = OwnerSlot(e->owner, e->slots[s]);
      if (sp && *sp) nowChecked = true;
    }
  }
  if (completed && !builtin) e->value = newValue;
  e->checked = nowChecked;

  RebuildAndGrow();
  cl->selected = j;
  cl->advance = completed && !wasChecked && nowChecked;
}

static void EntrySelect(u32 i)
{
  OfferEntry *e = &run->entries[i];
  if (e->owner) ShowCardDetail(e->owner);
}

/*
Run the built checklist, then free the build. Reports how it closed: true
for Done (or an empty list), false for [B] — a setup checklist's caller
may read [B] as cancelling the enclosing pick. The run handler owns the
check/advance decision (cl->manualAdvance).
*/
static bool RunEntries(char *title)
{
  static bool registered = false;
  if (!registered) {
    SetFeatureChangeObserver(ObserveFeatureChange);
    registered = true;
  }

  u32 num = VecCount(run->entries);
  if (num == 0) {
    FreeEntries();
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
    // the dimmed right column is the row's remembered VALUE (design.md
    // "Leveling Up"), updated live by the action; until chosen it shows
    // the originating card's name (EntryDetail)
    run->items[i].detail = EntryDetail(&run->entries[i]);
    run->items[i].disabled = false;
  }
  InitChecklist(&run->cl, title, run->items, run->done, num, RunEntry);
  // after init, which zeroes done[]: seed the remembered checks
  for (u32 i = 0; i < num; i++) run->done[i] = run->entries[i].checked;
  run->cl.manualAdvance = true;
  run->cl.onSelect = EntrySelect;
  run->activeRow = -1;
  run->live = true;
  RunChecklist(&run->cl);
  run->live = false;
  bool completed = run->cl.close;  // the Done row closed it

  Free(run->items);
  Free(run->done);
  run->items = 0;
  run->done = 0;
  FreeEntries();
  FreeVec(run->added);   run->added = 0;
  FreeVec(run->removed); run->removed = 0;
  return completed;
}

bool RunOfferChecklist(char *title)
{
  return RunEntries(title);
}

/*
The EDIT presentation (card authoring.md §C.2): the instance's setup rows,
one entry per pool (set the uses left), and its onedit, as a PLAIN MENU —
random access, remembered values in the dimmed column, no check state, no
Done row, [B] leaves. Editing is revisiting, so nothing advances or
completes; each run rebuilds the rows (an action may change a remembered
value) with the selection kept. A single entry runs directly.
*/
static void *editMenuOwner;
static u32 hOnEdit, hSetup;

static void EditMenuSelect(Menu *menu, i32 index)
{
  if (editMenuOwner) ShowCardDetail(editMenuOwner);
}

static void InitEditHashes(void)
{
  if (!hOnEdit) { hOnEdit = HashStr("onedit"); hSetup = HashStr("setup"); }
}

bool InstanceHasEdit(Card *def)
{
  InitEditHashes();
  if (CardCode(def, hOnEdit)) return true;
  for (u32 i = 0; i < def->numHooks; i++) {
    if (CardHookId(def, i) == hSetup) return true;
  }
  for (u32 i = 0; i < def->numSlots; i++) {
    if (CardSlots(def)[i].vtype == VALUE_POOL) return true;
  }
  return false;
}

// a slot name as words: "relentlessEndurance" -> "Relentless Endurance",
// "spell3" -> "Spell 3"
static void SlotWords(char *name, char *out, u32 size)
{
  u32 n = 0;
  for (char *c = name; *c && n + 2 < size; c++) {
    bool upper = *c >= 'A' && *c <= 'Z', digit = *c >= '0' && *c <= '9';
    char prev = c > name ? c[-1] : 0;
    bool prevLower = prev >= 'a' && prev <= 'z';
    if ((upper && prevLower) || (digit && prev && !(prev >= '0' && prev <= '9'))) out[n++] = ' ';
    out[n++] = (c == name && *c >= 'a' && *c <= 'z') ? *c - ('a' - 'A') : *c;
  }
  out[n] = 0;
}

// a pool's entry: its slot name as words when the card's code names it,
// else the card's name; the uses left over the max on the right
static void PoolEntry(OfferEntry *e, Instance *inst, u32 slot)
{
  char *name = LookupString(CardSlots(inst->def)[slot].name);
  char words[28];
  if (name) SlotWords(name, words, sizeof words);
  SetEntryText(e, name ? words : GetString(inst->def->id));
  char buf[24];
  char *end = NumToString(PoolRemaining(inst, slot), buf);
  *end++ = '/';
  end = NumToString(PoolMax(inst, slot), end);
  e->value = GetString(InternString(buf, (u32)(end - buf)));
  e->owner = inst;
  e->pool = (i32)slot + 1;
}

static void RunEditEntry(Instance *inst, OfferEntry *e)
{
  if (e->pool) {
    u32 slot = (u32)e->pool - 1;
    i32 n = RunNumberPrompt(e->text, PoolRemaining(inst, slot), 0, PoolMax(inst, slot));
    if (n >= 0) SetPoolRemaining(inst, slot, n);
  } else if (e->onedit) {
    u32 id = inst->id;
    RunInstanceCode(inst, CardCode(inst->def, hOnEdit));
    if (InstanceById(id)) InstanceChanged(inst);
  } else if (e->action) {
    RunRecordAction(e->owner, e->slots, e->action, nil);
  }
}

void RunInstanceEdit(Instance *inst)
{
  InitEditHashes();
  u32 id = inst->id;
  u32 sel = 0;
  for (;;) {
    if (!InstanceById(id)) return;  // an edit removed it (Exhaustion's last level)
    OfferRun build = {0};
    build.activeRow = -1;
    OfferRun *prev = run;
    run = &build;
    CollectRecords("setup", inst, true);
    for (u32 s = 0; s < inst->def->numSlots; s++) {
      if (CardSlots(inst->def)[s].vtype != VALUE_POOL) continue;
      OfferEntry e = {0};
      PoolEntry(&e, inst, s);
      VecPush(run->entries, e);
    }
    if (CardCode(inst->def, hOnEdit)) {
      OfferEntry e = {0};
      e.owner = inst;
      e.onedit = true;
      SetEntryText(&e, GetString(inst->def->id));
      VecPush(run->entries, e);
    }
    run = prev;
    OfferEntry *entries = build.entries;
    u32 num = VecCount(entries);
    if (num == 0) return;

    i32 choice = 0;
    MenuItem *items = nil;
    if (num > 1) {
      items = Alloc(num * sizeof(MenuItem));
      for (u32 i = 0; i < num; i++) {
        items[i].label = entries[i].text;
        items[i].handler = nil;
        items[i].detail = entries[i].value;
        items[i].disabled = false;
        items[i].leaf = false;
      }
      Menu menu;
      InitMenuTitled(&menu, InstanceLabel(inst), items, num);
      menu.onSelect = EditMenuSelect;
      if (sel >= num) sel = num - 1;
      menu.selected = sel;
      editMenuOwner = inst;
      choice = RunMenu(&menu);
      editMenuOwner = nil;
    }
    if (choice >= 0) {
      sel = (u32)choice;
      RunEditEntry(inst, &entries[choice]);
    }
    if (items) Free(items);
    for (u32 i = 0; i < num; i++) FreeVec(entries[i].slots);
    FreeVec(entries);
    if (choice < 0 || num == 1) return;
  }
}

/*
Run a feature's setup records as its own checklist, titled with the
card's name — a STANDALONE grant (the creation rail). The card's onadd
sub-grants (a background's origin feat) are quiet, so their setup rows
flatten onto this checklist too. The module's run pointer parks on the C
stack around it, so a grant from one of these actions still folds into
the innermost list through the observer.
*/
bool RunFeatureSetup(void *owner, char *title)
{
  OfferRun nested = {0};
  nested.activeRow = -1;
  OfferRun *prev = run;
  run = &nested;

  CollectRecords("setup", owner, false);
  u32 src = FeatureSourceId((Feature*)owner);
  for (u32 i = 0; i < NumFeatures(); i++) {
    if (FeatureAt(i)->source != src) continue;
    CollectRecords("setup", FeatureAt(i), false);
  }
  bool completed = RunEntries(title);

  run = prev;
  return completed;
}
