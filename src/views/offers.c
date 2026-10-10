#include "kit.h"
#include "calc.h"
#include "hooks.h"
#include "feature.h"
#include "instance.h"
#include "context.h"
#include "stats.h"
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

A row hook (setup, shortrest.rows, longrest.rows, levelup.rows) evaluates, per callback,
to a LIST of rows (card authoring.md §E.3):

    {label action detail enabled {slots}}

The action (`-- done`) runs as the owning card and writes its slots itself
with ^SetState. A row is CHECKED when all its slots are set (nonzero, or a
non-empty list); a slotless row checks once its action returns 1 in the
sitting. detail is the row's right column: a string, or a quote `-- text`.
Rest rows' slots are cleared when the rest starts. Completing an unchecked
row checks it and advances; a cancel (0) changes nothing.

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
  bool (*builtin)(void);  // a flow's built-in step (Spend Hit Dice): done
  u32 *slots;             // vec of slot-name hashes (owned); nil/empty slotless
  i32 detail;             // the row's detail: a string hash, a quote, or 0
  bool disabled;
  u32 label;              // label hash, for same-label collapse
  char *hook;             // the hook its record came from, or nil
  bool isDone;            // the closing row
  i32 pool;               // an Edit menu pool entry: its slot + 1, or 0
  bool onedit;            // an Edit menu entry that runs the card's onedit
  bool price;             // an Edit menu entry: an item's own price
  bool info;              // a tree's info row: a card's header, a stat
  bool passive;           // the tree's Passive features row: [A] lists them
  bool heading;           // an info row that heads rows: a card, "Stats",
                          // "Passive effects" (the lines under them are to
                          // read: dimmed, never checked)
  bool collapsed;         // a finished subtree folded into its card's row
  char text[40];          // the row label (owned)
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
static i32 treeLevel;      // the level whose tree is open, or 0 (a flat list)
static Feature **expanded; // vec: finished subtrees the player opened again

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
  treeLevel = 0;
  FreeVec(expanded);
  expanded = 0;
}

// a flow's own built-in step, ahead of the collected records
void OfferPushStep(char *label, bool (*fn)(void))
{
  OfferEntry e = {0};
  e.builtin = fn;
  SetEntryText(&e, label);
  VecPush(run->entries, e);
}

// a row's slots: set when nonzero (a list slot holds its vec, nil when empty)
static bool AllSlotsSet(OfferEntry *e)
{
  if (!VecCount(e->slots)) return false;
  for (u32 s = 0; s < VecCount(e->slots); s++) {
    i32 *sp = OwnerSlot(e->owner, e->slots[s]);
    if (!sp || !*sp) return false;
  }
  return true;
}

// a rest row's slot, cleared as the rest starts
static void ClearSlot(void *owner, u32 slot)
{
  Instance *inst = InstanceForEntity(owner);
  i32 index = inst ? SlotIndex(inst, slot) : -1;
  if (index < 0) return;
  if (CardSlots(inst->def)[index].vtype == VALUE_LIST) SetSlotList(inst, (u32)index, nil);
  else inst->state[index] = 0;
}

static char *EvalValue(void *owner, u8 *quote);

// the row's detail: a string, or a quote evaluated as its owner
static char *DetailText(void *owner, i32 detail)
{
  if (!detail) return nil;
  if (LookupString((u32)detail)) return GetString((u32)detail);
  return IsQuote(detail) ? EvalValue(owner, (u8*)detail) : nil;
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
static void CollectRecords(char *hook, void *only, bool collapse, bool clear)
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
        OfferEntry e = {0};
        e.owner = snap[n].owner;
        e.hook = hook;
        e.action = rec[1] ? (u8*)rec[1] : nil;
        e.detail = VecCount(rec) >= 3 ? rec[2] : 0;
        e.disabled = VecCount(rec) >= 4 && !rec[3];
        e.label = label;
        SetEntryText(&e, GetString(label));
        i32 *slotList = VecCount(rec) >= 5 && rec[4] ? GetList(&st, (u32)rec[4]) : nil;
        for (u32 s = 0; s < VecCount(slotList); s++) {
          VecPush(e.slots, (u32)slotList[s]);
          if (clear) ClearSlot(e.owner, (u32)slotList[s]);
        }
        e.checked = AllSlotsSet(&e);
        e.value = DetailText(e.owner, e.detail);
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
  bool rest = HashStr(hook) == HashStr("shortrest.rows") || HashStr(hook) == HashStr("longrest.rows");
  CollectRecords(hook, nil, true, rest);
}

static void PushInfo(void *owner, char *text, char *value, u32 depth);
static void PushHeading(void *owner, char *text, u32 depth);

/*
A rest's checklist (model.md "Resting"): the cards' rows that act come first,
before the flow's built-in steps, so a meal cooked first counts for the Hit
Dice; the Passive effects node closes it (PushRestPassive, after the
built-in steps), what finishing the rest will do: the engine's own lines,
then the cards' info rows (`enabled` 0: "Concentration (Bless) ends"). With
nothing to list, there's no node.
*/
static OfferEntry *restInfo;  // the cards' info rows, held for the node

void CollectRestRows(char *hook)
{
  u32 first = VecCount(run->entries);
  CollectOffers(hook);
  OfferEntry *rows = 0;
  for (u32 i = first; i < VecCount(run->entries); i++) VecPush(rows, run->entries[i]);
  VecTrunc(run->entries, first);
  for (u32 i = 0; i < VecCount(rows); i++) {
    if (rows[i].disabled) VecPush(restInfo, rows[i]);  // an info row, for the node
    else VecPush(run->entries, rows[i]);
  }
  FreeVec(rows);
}

void PushRestPassive(char **lines, u32 numLines)
{
  if (numLines || VecCount(restInfo)) PushHeading(nil, "Passive effects", 0);
  for (u32 i = 0; i < numLines; i++) PushInfo(nil, lines[i], nil, 1);
  for (u32 i = 0; i < VecCount(restInfo); i++) {
    bool dup = false;  // a card saying what the engine's line already does
    for (u32 k = 0; k < numLines; k++) dup = dup || StrEq(lines[k], restInfo[i].text);
    char text[40];
    StrAppend(text, text + sizeof text - 1, restInfo[i].text);
    if (!dup) PushInfo(restInfo[i].owner, text, restInfo[i].value, 1);
    FreeVec(restInfo[i].slots);
  }
  FreeVec(restInfo);
  restInfo = 0;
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
    CollectRecords("setup", pend[i], false, false);
  }
  for (u32 i = 0; i < VecCount(recurring); i++) {
    VecPush(run->entries, recurring[i]);
  }
  FreeVec(recurring);
  FreeVec(pend);
}

/*
A level's checklist is a tree (model.md "The checklist is a tree"): the
features granted at that level, down the Source chain (one whose parent came
at another level heads its own branch; the Character root shows no node),
each card a header (an info row, done) with its setup rows beneath and the
cards it granted at that level nested under it;
a card with a single row folds its header into the row ("Feat (Level 4)"). A
Stats node can lead it: the headline stats the level changed.
*/
static u32 numStatRows;
static char statLabels[16][20];
static char statValues[16][16];

static void Indent(OfferEntry *e, char *text, u32 depth)
{
  char buf[64];
  u32 n = 0;
  for (u32 i = 0; i < depth * 2 && n < sizeof buf - 1; i++) buf[n++] = ' ';
  for (char *c = text; c && *c && n < sizeof buf - 1; c++) buf[n++] = *c;
  buf[n] = 0;
  SetEntryText(e, buf);
}

// "Feat (Level 4)": the card's name and its variant
static char *DisplayName(Feature *f)
{
  static char buf[40];
  char *end = buf + sizeof buf - 1;
  char *c = StrAppend(buf, end, GetString(f->def->id));
  if (f->variant && GetString(f->variant)) {
    c = StrAppend(c, end, " (");
    c = StrAppend(c, end, GetString(f->variant));
    StrAppend(c, end, ")");
  }
  return buf;
}

static void PushInfo(void *owner, char *text, char *value, u32 depth)
{
  OfferEntry e = {0};
  e.owner = owner;
  e.info = true;
  e.checked = true;
  e.value = value;
  Indent(&e, text, depth);
  VecPush(run->entries, e);
}

static void PushHeading(void *owner, char *text, u32 depth)
{
  PushInfo(owner, text, nil, depth);
  run->entries[VecCount(run->entries) - 1].heading = true;
}

// f belongs under node (nil: the tree's top) in the open level's tree; the
// Character root's core rules have nothing to choose and their own section
// on the Features page, so no level's tree lists them
static bool InTree(Feature *f, Feature *node)
{
  if (f->removing || f->level != treeLevel || IsCharacterRoot(f) || FromCharacter(f)
      || IsRulesCard(f->def)) return false;
  if (node) return f->source == node->id;
  Feature *parent = f->source ? FeatureById(f->source) : nil;
  return !parent || parent->level != treeLevel || IsCharacterRoot(parent);
}

/*
A card with nothing to choose (no setup rows, none under it) isn't a node:
it's listed under the tree's Passive features row instead, so the checklist
holds only what asks something of the player.
*/
static Feature **passiveCards;  // vec: the open tree's cards with no rows

static void PushSubtree(Feature *node, u32 depth)
{
  // the top level reads origin cards first (background, species, class);
  // deeper, grant order
  for (int ax = 0; ax <= 3; ax++) {
    for (u32 i = 0; i < NumFeatures(); i++) {
      Feature *f = FeatureAt(i);
      if (!InTree(f, node)) continue;
      if (depth == 0 ? FeatureAxisOrder(f) != ax : ax != 0) continue;
      u32 header = VecCount(run->entries);
      PushHeading(f, DisplayName(f), depth);
      CollectRecords("setup", f, false, false);
      u32 rows = VecCount(run->entries) - header - 1;
      if (rows == 1) {  // fold the header into its only row
        OfferEntry row = run->entries[header + 1];
        Indent(&row, DisplayName(f), depth);
        VecDelete(run->entries, header + 1);
        run->entries[header] = row;
      } else {
        for (u32 k = header + 1; k < VecCount(run->entries); k++) {
          char text[40];
          StrAppend(text, text + sizeof text - 1, run->entries[k].text);
          Indent(&run->entries[k], text, depth + 1);
        }
      }
      PushSubtree(f, depth + 1);
      if (VecCount(run->entries) == header + 1 && run->entries[header].heading) {
        VecTrunc(run->entries, header);  // nothing to choose: a passive feature
        VecPush(passiveCards, f);
        continue;
      }
      // a finished subtree collapses to its card's row, its value the first
      // row's; [A] opens it again
      bool done = true, open = false;
      for (u32 k = header; k < VecCount(run->entries); k++) done = done && run->entries[k].checked;
      for (u32 k = 0; k < VecCount(expanded); k++) open = open || expanded[k] == f;
      if (done && !open && VecCount(run->entries) > header + 1) {
        OfferEntry e = {0};
        e.owner = f;
        e.collapsed = true;
        e.checked = true;
        for (u32 k = header; k < VecCount(run->entries) && !e.value; k++) e.value = run->entries[k].value;
        Indent(&e, DisplayName(f), depth);
        for (u32 k = header; k < VecCount(run->entries); k++) FreeVec(run->entries[k].slots);
        VecTrunc(run->entries, header);
        VecPush(run->entries, e);
      }
    }
  }
}

static void PushStatsNode(void)
{
  if (!numStatRows) return;
  PushHeading(nil, "Stats", 0);
  for (u32 i = 0; i < numStatRows; i++) PushInfo(nil, statLabels[i], statValues[i], 1);
}

/*
The headline stats a level-up shows: before the increment the flow notes
them (LevelStatsBefore), and the tree lists the ones that changed.
*/
static char *headline[][2] = {
  {"PB", "Proficiency Bonus"}, {"MaxHP", "Max HP"},
  {"L1Slots", "Level 1 Slots"}, {"L2Slots", "Level 2 Slots"},
  {"L3Slots", "Level 3 Slots"}, {"L4Slots", "Level 4 Slots"},
  {"L5Slots", "Level 5 Slots"}, {"L6Slots", "Level 6 Slots"},
  {"L7Slots", "Level 7 Slots"}, {"L8Slots", "Level 8 Slots"},
  {"L9Slots", "Level 9 Slots"}, {"PreparedSpells", "Prepared Spells"},
  {"KnownCantrips", "Cantrips"},
};
static i32 headlineBefore[ArrayCount(headline)];

void LevelStatsBefore(void)
{
  for (u32 i = 0; i < ArrayCount(headline); i++) headlineBefore[i] = StatValue(headline[i][0]);
}

static void NoteChangedStats(void)
{
  numStatRows = 0;
  for (u32 i = 0; i < ArrayCount(headline) && numStatRows < ArrayCount(statLabels); i++) {
    i32 now = StatValue(headline[i][0]);
    if (now == headlineBefore[i]) continue;
    StrAppend(statLabels[numStatRows], statLabels[numStatRows] + 19, headline[i][1]);
    char *c = NumToString(headlineBefore[i], statValues[numStatRows]);
    c = StrAppend(c, statValues[numStatRows] + 15, " to ");
    *NumToString(now, c) = 0;
    numStatRows++;
  }
}

/*
A level checklist's rows from the cards held (model.md "Levels"):
`levelup.rows`, each card's under its heading, after the level's own
features, in every level checklist (creation's, a level-up's, a reopened
one), for each level after a feature was gained. They run with "Level"
^Context, the checklist's level, so a row names that level's slot and its
check reads it; nothing is cleared.
*/
static Frame *OpenLevelFrame(void)
{
  if (treeLevel <= 0) return nil;
  Frame *frame = OpenFrame(false);
  SetField(frame, HashStr("Level"), treeLevel);
  return frame;
}

static void CloseLevelFrame(Frame *frame)
{
  if (frame) CloseFrame(frame);
}

static void PushLevelUpRows(void)
{
  for (u32 i = 0; i < NumInstances(); i++) {
    Instance *inst = InstanceAt(i);
    if (inst->removing) continue;
    // a feature's rows are for the levels after it was gained ("whenever you
    // gain a new level"); its own level's choices are its setup rows
    if (inst->def->type == 'F' && treeLevel <= inst->level) continue;
    u32 header = VecCount(run->entries);
    PushHeading(inst, InstanceLabel(inst), 0);
    CollectRecords("levelup.rows", inst, false, false);
    if (VecCount(run->entries) == header + 1) {
      VecTrunc(run->entries, header);  // no rows from this card
      continue;
    }
    for (u32 k = header + 1; k < VecCount(run->entries); k++) {
      char text[40];
      StrAppend(text, text + sizeof text - 1, run->entries[k].text);
      Indent(&run->entries[k], text, 1);
    }
  }
}

static void BuildTree(void)
{
  Frame *frame = OpenLevelFrame();
  VecTrunc(passiveCards, 0);
  PushStatsNode();
  PushSubtree(nil, 0);
  PushLevelUpRows();
  if (VecCount(passiveCards)) {
    static char count[8];
    *NumToString((i32)VecCount(passiveCards), count) = 0;
    PushHeading(nil, "Passive features", 0);
    run->entries[VecCount(run->entries) - 1].passive = true;
    run->entries[VecCount(run->entries) - 1].value = count;
  }
  CloseLevelFrame(frame);
}

// the Passive features row: the cards with nothing to choose, each card's
// detail on [A] or [Select]
static void PassiveSelect(Menu *menu, i32 index)
{
  (void)menu;
  ShowCardDetail(passiveCards[index]);
}

static void RunPassiveList(void)
{
  u32 n = VecCount(passiveCards);
  MenuItem *items = NewMenuItems(n);
  for (u32 i = 0; i < n; i++) {
    items[i].label = GetString(InternString(DisplayName(passiveCards[i]), StrLen(DisplayName(passiveCards[i]))));
  }
  Menu menu;
  InitMenuTitled(&menu, "Passive features", items, n);
  menu.onSelect = PassiveSelect;
  for (;;) {
    i32 pick = RunMenu(&menu);
    if (pick < 0) break;
    ShowCardDetail(passiveCards[pick]);
  }
  Free(items);
}

void PushLevelTree(i32 level, bool withStats)
{
  treeLevel = level;
  numStatRows = 0;
  if (withStats) NoteChangedStats();
  if (level) BuildTree();
}

static void *focusOwner;  // the feature whose first row the cursor starts on

// the owner, or a feature it granted (down its Source chain)
static bool UnderFocus(void *owner)
{
  Instance *inst = InstanceForEntity(owner);
  for (u32 guard = 0; inst && guard < 32; guard++) {
    if (inst == focusOwner) return true;
    inst = InstanceById(inst->source);
  }
  return false;
}

static bool HasSetup(Instance *inst)
{
  u32 setup = HashStr("setup");
  for (u32 i = 0; i < inst->def->numHooks; i++) {
    if (CardHookId(inst->def, i) == setup) return true;
  }
  for (u32 i = 0; i < NumFeatures(); i++) {
    if (FeatureAt(i)->source == inst->id && HasSetup(FeatureAt(i))) return true;
  }
  return false;
}

void OpenFeatureSetup(void *feat)
{
  Feature *f = FeatureForEntity(feat);
  if (!f || !HasSetup(f)) return;
  focusOwner = f;
  RunLevelChecklist(f->level);
  focusOwner = nil;
}

// [A] on a level's header: its checklist again, every choice remembered
void RunLevelChecklist(i32 level)
{
  static char title[16];
  char *c = StrAppend(title, title + sizeof title - 1, "Level ");
  *NumToString(level, c) = 0;
  OfferReset();
  PushLevelTree(level, false);
  RunOfferChecklist(title);
}

// a grant or revoke mid-sitting: rebuild the tree in place, keeping the
// sitting's checks and the running row
static void RebuildTree(void)
{
  OfferEntry *old = run->entries;
  i32 oldActive = run->activeRow;
  run->activeRow = -1;
  run->entries = 0;
  BuildTree();
  for (u32 i = 0; i < VecCount(run->entries); i++) {
    OfferEntry *e = &run->entries[i];
    for (u32 k = 0; k < VecCount(old); k++) {
      if (old[k].isDone || old[k].owner != e->owner || old[k].label != e->label || old[k].info) continue;
      if (!VecCount(e->slots)) e->checked = old[k].checked;
      if ((i32)k == oldActive) run->activeRow = (i32)i;
    }
  }
  OfferEntry doneE = {0};
  doneE.isDone = true;
  SetEntryText(&doneE, "Done");
  VecPush(run->entries, doneE);
  for (u32 k = 0; k < VecCount(old); k++) FreeVec(old[k].slots);
  FreeVec(old);
}

// run a row's action as its owning card: `-- done` (1 completed, 0 cancelled)
static bool RunRecordAction(void *owner, u8 *action)
{
  void *prev = SetCurrentEntity(owner);
  CalcState st;
  InitCalcState(&st);
  st.pc = action;
  Eval(&st);
  Assert(st.top == 1 && st.auxTop == 0);
  bool done = st.stack[0] != 0;
  st.top = 0;
  FreeContext(&st);
  SetCurrentEntity(prev);
  // a pick commits: a subclass picked at level 3 grants its level-3
  // features now, and their rows join this sitting
  RunPendingLevelChange();
  return done;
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
  if (e->value || e->info) return e->value;
  if (treeLevel) return nil;  // a tree's rows sit under their card already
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
  if (treeLevel && (VecCount(run->added) || VecCount(run->removed))) {
    // the running row is matched by owner and label; a revoked one is gone
    RebuildTree();
    FreeVec(run->added);   run->added = 0;
    FreeVec(run->removed); run->removed = 0;
    return;
  }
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
    CollectRecords("setup", feat, false, false);  // appends past Done
    MoveDoneToEnd();
  }
  FreeVec(run->added);   run->added = 0;
  FreeVec(run->removed); run->removed = 0;
}

/*
A row's look: a heading (a card, "Stats", "Passive effects") plain and
unchecked, the cursor passing it by (done); a line under one (a stat that
changed, a rest's effect) dimmed and unchecked, to read; any other row
checked once done.
*/
static void MarkItem(u32 i)
{
  OfferEntry *e = &run->entries[i];
  bool line = e->info && !e->heading;
  run->items[i].heading = e->heading;
  run->items[i].disabled = e->disabled || line;
  run->done[i] = e->checked && !line;
}

// rebuild the menu arrays from the entries (values, checks, and any
// add/remove) and relayout the open window in place
static void RebuildAndGrow(void)
{
  u32 n = VecCount(run->entries);
  Free(run->items);
  Free(run->done);
  run->items = NewMenuItems(n);
  run->done = Alloc(n * sizeof(bool));
  for (u32 i = 0; i < n; i++) {
    run->items[i].label = run->entries[i].text;
    run->items[i].handler = nil;
    run->items[i].detail = EntryDetail(&run->entries[i]);
    MarkItem(i);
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

/*
A row's enabled flag and value can change with what another row did (Magic
Initiate's spell rows wait on its ability): read each card's records again
and refresh the rows they match, so the advance sees what's open now.
*/
static void RefreshRows(void)
{
  OfferEntry *kept = run->entries;
  run->entries = 0;
  for (u32 i = 0; i < VecCount(kept); i++) {
    OfferEntry *k = &kept[i];
    if (!k->hook || !k->owner) continue;
    bool seen = false;
    for (u32 j = 0; j < i; j++) seen = seen || (kept[j].owner == k->owner && kept[j].hook == k->hook);
    if (!seen) CollectRecords(k->hook, k->owner, false, false);
  }
  for (u32 f = 0; f < VecCount(run->entries); f++) {
    OfferEntry *e = &run->entries[f];
    for (u32 i = 0; i < VecCount(kept); i++) {
      OfferEntry *k = &kept[i];
      if (k->owner != e->owner || k->hook != e->hook || k->label != e->label || k->info) continue;
      k->disabled = e->disabled;
      k->value = e->value;
    }
    FreeVec(e->slots);
  }
  FreeVec(run->entries);
  run->entries = kept;
}

static void RunEntryIn(u32 i);

// a level checklist's row runs with its level ("Level" ^Context)
static void RunEntry(u32 i)
{
  Frame *frame = OpenLevelFrame();
  RunEntryIn(i);
  CloseLevelFrame(frame);
}

static void RunEntryIn(u32 i)
{
  Checklist *cl = &run->cl;
  if (run->entries[i].isDone) {
    CloseRunningChecklist();
    return;
  }

  if (run->entries[i].collapsed) {  // open the finished subtree to edit it
    VecPush(expanded, (Feature*)run->entries[i].owner);
    RebuildTree();
    RebuildAndGrow();
    run->cl.selected = i;
    return;
  }
  if (run->entries[i].passive) {
    RunPassiveList();
    return;
  }
  if (run->entries[i].info) {  // a header or a stat: read its card
    if (run->entries[i].owner) ShowCardDetail(run->entries[i].owner);
    return;
  }

  bool wasChecked = run->entries[i].checked;
  bool builtin = run->entries[i].builtin != nil;
  bool completed = true;

  run->activeRow = (i32)i;
  if (builtin) {
    completed = run->entries[i].builtin();
  } else if (run->entries[i].action) {
    completed = RunRecordAction(run->entries[i].owner, run->entries[i].action);
  }

  // fold in this action's mid-sitting grants/revokes; the running row's
  // index survives the reshape as run->activeRow
  ApplyFeatureChanges();
  RefreshRows();
  if (run->activeRow < 0) {  // the action revoked its own row's card
    RebuildAndGrow();
    if (cl->selected >= VecCount(run->entries)) cl->selected = VecCount(run->entries) - 1;
    return;
  }
  u32 j = (u32)run->activeRow;
  run->activeRow = -1;
  OfferEntry *e = &run->entries[j];

  // a row with slots is checked when they're all set; a slotless or
  // built-in row checks within the sitting on completion
  bool nowChecked;
  if (VecCount(e->slots)) nowChecked = AllSlotsSet(e);
  else nowChecked = completed ? true : wasChecked;
  if (!builtin) e->value = DetailText(e->owner, e->detail);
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

  run->items = NewMenuItems(num);
  run->done = Alloc(num * sizeof(bool));
  for (u32 i = 0; i < num; i++) {
    run->items[i].label = run->entries[i].text;
    run->items[i].handler = nil;
    // the dimmed right column is the row's remembered VALUE (design.md
    // "Leveling Up"), updated live by the action; until chosen it shows
    // the originating card's name (EntryDetail)
    run->items[i].detail = EntryDetail(&run->entries[i]);
  }
  InitChecklist(&run->cl, title, run->items, run->done, num, RunEntry);
  // after init, which zeroes done[]: seed the remembered checks
  for (u32 i = 0; i < num; i++) MarkItem(i);
  run->cl.manualAdvance = true;
  run->cl.onSelect = EntrySelect;
  // the cursor starts on the first row to do (a tree leads with info rows),
  // or on a just-added feature's first row
  for (u32 i = 0; i < num; i++) {
    if (!run->entries[i].checked && !run->entries[i].info) { run->cl.selected = i; break; }
  }
  for (u32 i = 0; focusOwner && i < num; i++) {
    if (!run->entries[i].info && UnderFocus(run->entries[i].owner)) { run->cl.selected = i; break; }
  }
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
  treeLevel = 0;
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
  if (e->price) {
    i32 n = RunNumberPrompt("Price (GP)", (i32)inst->price, 0, 999999);
    if (n >= 0) { inst->price = (u32)n; InstanceChanged(inst); }
  } else if (e->pool) {
    u32 slot = (u32)e->pool - 1;
    i32 n = RunNumberPrompt(e->text, PoolRemaining(inst, slot), 0, PoolMax(inst, slot));
    if (n >= 0) SetPoolRemaining(inst, slot, n);
  } else if (e->onedit) {
    u32 id = inst->id;
    RunInstanceCode(inst, CardCode(inst->def, hOnEdit));
    if (InstanceById(id)) InstanceChanged(inst);
  } else if (e->action) {
    RunRecordAction(e->owner, e->action);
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
    CollectRecords("setup", inst, true, false);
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
    if (inst->def->type == 'I') {  // its own worth: a 50 GP diamond, a 300 GP one
      OfferEntry e = {0};
      static char gp[16];
      e.owner = inst;
      e.price = true;
      SetEntryText(&e, "Price");
      StrAppend(NumToString((i32)inst->price, gp), gp + sizeof gp - 1, " GP");
      e.value = gp;
      VecPush(run->entries, e);
    }
    run = prev;
    OfferEntry *entries = build.entries;
    u32 num = VecCount(entries);
    if (num == 0) return;

    i32 choice = 0;
    MenuItem *items = nil;
    if (num > 1) {
      items = NewMenuItems(num);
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

  CollectRecords("setup", owner, false, false);
  u32 src = FeatureSourceId((Feature*)owner);
  for (u32 i = 0; i < NumFeatures(); i++) {
    if (FeatureAt(i)->source != src) continue;
    CollectRecords("setup", FeatureAt(i), false, false);
  }
  bool completed = RunEntries(title);

  run = prev;
  return completed;
}
