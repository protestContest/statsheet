#include "feature.h"
#include "effect.h"
#include "item.h"
#include "instance.h"
#include "kit.h"
#include "calc.h"
#include "hooks.h"
#include "spells.h"
#include "stats.h"
#include "save.h"
#include "ui.h"
#include "traps.h"
#include "views.h"

/*
Feature definitions are 'F' cards, loaded by the card layer (ROM sets and
scans alike); this module owns the granted instances. Defs are read through
the card accessors by the attribute-name hashes below.
*/

static u32 featuresVersion = 0;  // bumps on any grant, revoke or restore

u32 FeaturesVersion(void) { return featuresVersion; }

u32 NumFeatures(void) { return NumOfKind('F'); }

Feature *FeatureAt(u32 n) { return NthOfKind('F', n); }

static u32 hViewdef, hOnUse, hOnEdit, hOnAdd, hOnRemove;
static u32 hType, hClass, hSubclass, hSpecies, hBackground, hLevel;
static u32 hUniversal, hRepeatLevels;

// the OnFeatureChange observer: the open checklist, notified as grants and
// revokes reshape the granted set mid-sitting (offers.c)
static FeatureChangeFn changeObserver;

void SetFeatureChangeObserver(FeatureChangeFn fn) { changeObserver = fn; }

static void NotifyFeatureChange(Feature *feat, bool granted_)
{
  if (changeObserver) changeObserver(feat, granted_);
}

// background → species → class → other, for the sitting checklist's order
int FeatureAxisOrder(Feature *feat)
{
  if (CardStringHash(feat->def, hBackground)) return 0;
  if (CardStringHash(feat->def, hSpecies)) return 1;
  if (CardStringHash(feat->def, hClass)) return 2;
  return 3;
}

static char *FeatViewDef(Card *def) { return CardCode(def, hViewdef); }

/*
A feature's row observes every stat its view expression references, found by
scanning the expression for symbols, and invalidates itself when one changes
— so its widgets stay current no matter what changed the stat. The features
page drives observation (rows are observed while it's shown); revocation
also unobserves as a safety, which no-ops when the page wasn't showing.
Rows live in the features page's scroll content, so invalidation translates
through the page (InvalFeatureRow).
*/
static void FeatureStatChanged(void *ctx)
{
  Feature *feat = (Feature*)ctx;
  if (!feat->view) return;
  InvalFeatureRow(feat->view);
}

static void ObserveDep(u32 id, void *ctx) { ObserveStat(id, FeatureStatChanged, ctx); }
static void UnobserveDep(u32 id, void *ctx) { UnobserveStat(id, ctx); }

void ObserveFeature(Feature *feat)
{
  ScanSymbols((u8*)FeatViewDef(feat->def), ObserveDep, feat);
}

void UnobserveFeature(Feature *feat)
{
  ScanSymbols((u8*)FeatViewDef(feat->def), UnobserveDep, feat);
}

// Every granted feature owns a row: the card's viewdef, or — for cards
// that declare none (a species, a background) — a plain label of the
// card's name, so the features page can lay out, draw, and select every
// instance uniformly ([Select] reads the card either way). A variant
// labels "Name (Variant)".
static void BuildFeatureView(Feature *feat)
{
  if (!FeatViewDef(feat->def)) {
    feat->view = (View*)NewLabelView(InstanceLabel(feat));
    return;
  }
  void *prev = SetCurrentEntity(feat);  // bindings may read state at build
  feat->view = (View*)BuildWidgetRow(FeatViewDef(feat->def));
  SetCurrentEntity(prev);
}

// state changed: the viewdef is a pure function of state, so rebuild the
// row (a state-bound label refreshes; the page relayouts after). Called
// from ^SetState.
void RebuildFeatureView(Feature *feat)
{
  if (feat->view) DestroyView(feat->view);
  BuildFeatureView(feat);
}

// an instance's id is its source stamp
u32 FeatureSourceId(Feature *feat)
{
  return feat->id;
}

// the live instance of the def with that variant, or nil
static Feature *GrantedVariant(Card *def, u32 variant)
{
  for (u32 i = 0; i < NumInstances(); i++) {
    Feature *f = InstanceAt(i);
    if (f->def == def && f->variant == variant && !f->removing) return f;
  }
  return nil;
}

// the oldest live instance of the def, or nil
static Feature *GrantedOf(Card *def)
{
  for (u32 i = 0; i < NumInstances(); i++) {
    Feature *f = InstanceAt(i);
    if (f->def == def && !f->removing) return f;
  }
  return nil;
}

// the grant itself, without the setup checklist: the silent paths (the
// creation kit, a level's auto-grants) present setup rows instead. The
// instance records who granted it (the current instance): revoking the
// granter cascades through it. A unique feature's existing instance goes
// first (model.md "Instances").
Feature *GrantFeatureQuiet(Card *def, u32 variant)
{
  if (!PolicyMany(def)) {
    Feature *old = GrantedOf(def);
    if (old) RemoveFeatureInstance(old);
  }

  Feature *feat = NewInstance(def, variant, CurrentSourceId());
  featuresVersion++;
  BuildFeatureView(feat);
  RegisterCardHooks(def, SCOPE_ASSIGNED, feat);
  RunInstanceCode(feat, CardCode(def, hOnAdd));
  InvalidatePrepared();  // its hooks may contribute prepared spells
  // fully live now: a sitting checklist folds its setup rows in (the
  // observer no-ops outside a live sitting)
  NotifyFeatureChange(feat, true);
  return feat;
}

// the player-driven grant: onadd, then the card's setup checklist opens
// (a save restore never comes through here)
Feature *GrantFeatureVersion(Card *def, u32 variant)
{
  // a quiet grant: the feat's setup never opens as a nested dialog. Its
  // setup rows surface flattened instead — the OnFeatureChange observer
  // folds them into the open checklist when granted from a checklist item
  // (Human's Versatile), or RunFeatureSetup gathers the granting card's
  // sourced sub-features when granted from onadd (a background's origin
  // feat). So the player does the setup as list items, never a
  // dialog-within-a-dialog.
  return GrantFeatureQuiet(def, variant);
}

void GrantFeature(Card *def)
{
  GrantFeatureVersion(def, 0);
}

/*
The grant sweep (design.md "Leveling Up"): the system — never a card —
grants every feature card whose MEMBERSHIP matches the character and is
not yet granted. A card belongs by one axis — `species:`/`background:`/
`class:` (with optional `subclass:`, empty = base class) — combined with
`level:` (absent = 0, creation-time); a `type:`-marked card is a
pickable ORIGIN, not a grantable member. Catch-up, not exact-level, so
it's idempotent: it grants level <= Level and re-runs harmlessly. No
card fires it — a pick just sets its origin stat (Class, Subclass,
Species, Background) and the change drives the sweep (SweepOnOriginChange
below); it also runs at every level-up and once on load. Fully
declarative: the C holds no feature lists, only the axes and the origin
stats. Grants stay silent; the flows surface the newcomers' pending
setups.
*/
static bool SweepMatches(Card *def, u32 cls, u32 sub, u32 spc, u32 bg)
{
  // a universal card belongs to every character (Heroic Inspiration)
  if (CardInt(def, hUniversal, 0)) return true;
  u32 s = CardStringHash(def, hSpecies);
  if (s && s == spc) return true;
  u32 b = CardStringHash(def, hBackground);
  if (b && b == bg) return true;
  u32 c = CardStringHash(def, hClass);
  if (c && c == cls) {
    u32 sc = CardStringHash(def, hSubclass);
    return !sc || sc == sub;  // no subclass = base class; else must match
  }
  return false;
}

static bool sweepHeld;  // true across a save restore: grants come from the record

void HoldGrantSweep(bool held) { sweepHeld = held; }

/*
The `repeatlevels:` axis (design.md "The Feat slot"): a card lists the
levels it grants a NEW instance at (the Feat slot's `4 8 12 16`),
replacing `level:`. Each listed level <= Level grants an instance
its variant that level's display string ("Level N"), so the row reads
"Feat (Level 4)" and several coexist (the card is `policy: many`). A
level already granted is skipped, so re-runs are idempotent.
The level list is a space-separated attribute string, parsed here.
*/
static void GrantRepeatLevels(Card *def, char *text, i32 level)
{
  for (char *p = text; *p; ) {
    while (*p == ' ') p++;
    if (*p < '0' || *p > '9') { if (*p) p++; continue; }
    i32 n = 0;
    while (*p >= '0' && *p <= '9') { n = n * 10 + (*p - '0'); p++; }
    if (n > level) continue;
    char buf[20] = "Level ";  // + up to 11 digits
    char *e = NumToString(n, buf + 6);
    u32 variant = InternString(buf, (u32)(e - buf));
    if (!GrantedVariant(def, variant)) GrantFeatureQuiet(def, variant);
  }
}

void RunGrantSweep(void)
{
  if (sweepHeld) return;
  i32 level = StatValue("Level");
  u32 cls = (u32)StatValue("Class");
  u32 sub = (u32)StatValue("Subclass");
  u32 spc = (u32)StatValue("Species");
  u32 bg = (u32)StatValue("Background");
  for (u32 i = 0; i < NumCardsOfType('F'); i++) {
    Card *def = CardOfTypeAt('F', i);
    if (CardStringHash(def, hType)) continue;  // a pickable, not a member
    u32 rl = CardStringHash(def, hRepeatLevels);
    if (rl) {  // a per-listed-level grant, not the grant-once path
      if (!SweepMatches(def, cls, sub, spc, bg)) continue;
      GrantRepeatLevels(def, GetString(rl), level);
      continue;
    }
    if (CardInt(def, hLevel, 0) > level) continue;
    if (!SweepMatches(def, cls, sub, spc, bg)) continue;
    if (FeatureGranted(def)) continue;
    GrantFeatureQuiet(def, 0);
  }
}

static void SweepOnOriginChange(void *ctx) { RunGrantSweep(); }

/*
The claimed-flag multi-select (a class's skill proficiencies): choose up
to numSlots of the labels; each chosen sets its `flags[i]` stat to 1 and
records the flag in a claim slot, so a later edit preselects the current
picks and clears only what THIS feature set (never another source's
proficiency). Used both from the creation rail (direct call) and the
card's setup via ^ChooseProfs.
*/
#define MAX_PROF 32
void RunChooseProfs(void *entity, char *title, char *noun,
    char **labels, char **flags, u32 num, char **slots, u32 numSlots)
{
  Assert(num <= MAX_PROF && numSlots <= MAX_PROF);
  i32 *slotPtr[MAX_PROF];
  for (u32 k = 0; k < numSlots; k++) {
    Feature *feat = FeatureForEntity(entity);
    slotPtr[k] = feat ? InstanceSlot(feat, HashStr(slots[k])) : nil;
    Assert(slotPtr[k]);
  }
  bool checked[MAX_PROF + 1];
  for (u32 i = 0; i <= num; i++) checked[i] = false;
  for (u32 i = 0; i < num; i++) {
    u32 fh = HashStr(flags[i]);
    for (u32 k = 0; k < numSlots; k++) {
      if ((u32)*slotPtr[k] == fh) checked[i] = true;
    }
  }

  // [B] cancels: keep the standing claims untouched
  if (!RunMultiChoose(title, noun, labels, num, numSlots, checked, nil)) {
    return;
  }

  // clear the old claims (only flags this feature set), then set the new
  for (u32 k = 0; k < numSlots; k++) {
    if (*slotPtr[k]) {
      UpdateStat(GetStatByID((u32)*slotPtr[k]), 0);
      *slotPtr[k] = 0;
    }
  }
  u32 s = 0;
  for (u32 i = 0; i < num && s < numSlots; i++) {
    if (!checked[i]) continue;
    UpdateStat(GetStat(flags[i]), 1);
    *slotPtr[s++] = (i32)HashStr(flags[i]);
  }
}

/*
<title> <noun> <labels> <flags> <prechecked> <count> ^ChooseProfs: the
PURE Choose-N multi-select over label hashes (the Wizard's Skills).
`flags` is the parallel list of the labels' flag-stat name hashes: a row
whose flag is already set but ISN'T among the prechecked picks lists
DISABLED — proficiency from another source (a background's onadd) can't
be picked again. Pre-checked from prechecked (a list id, 0 = none),
capped at count; the info line reads "Choose N noun". Returns the picked
label hashes as a list, or 0 when there are no labels. NO flag stats set
— the action maps picks to its flag stats (clear old, set new).
*/
void TrapChooseProfs(CalcState *state)
{
  Assert(state->top >= 6);
  u32 count = (u32)state->stack[--state->top];
  u32 preId = (u32)state->stack[--state->top];
  // borrowed, not claimed: the action's choices input doubles as
  // prechecked and is read again after the dialog (the clear-old pass)
  i32 *flags = GetList(state, (u32)state->stack[--state->top]);
  i32 *labels = GetList(state, (u32)state->stack[--state->top]);
  u32 noun = (u32)state->stack[--state->top];
  u32 title = (u32)state->stack[--state->top];
  i32 *prechecked = preId ? GetList(state, preId) : 0;  // 0 = none
  u32 num = VecCount(labels);
  Assert(num <= MAX_PROF && VecCount(flags) == num);

  if (num == 0) {
    state->stack[state->top++] = 0;
    return;
  }

  char *labelStrs[MAX_PROF];
  bool checked[MAX_PROF + 1];
  bool disabled[MAX_PROF];
  for (u32 i = 0; i < num; i++) {
    labelStrs[i] = GetString((u32)labels[i]);
    checked[i] = false;
    for (u32 k = 0; k < VecCount(prechecked); k++) {
      if (prechecked[k] == labels[i]) checked[i] = true;
    }
    Stat *flag = GetStatByID((u32)flags[i]);
    disabled[i] = !checked[i] && flag && StatEffective(flag) > 0;
  }

  bool committed = RunMultiChoose(GetString(title), GetString(noun),
      labelStrs, num, count, checked, disabled);

  if (!committed) {  // [B] cancels: the action's lone-0 path
    state->stack[state->top++] = 0;
    return;
  }
  i32 *picks = 0;
  VecMakeRoom(picks, 1);  // a committed empty selection is still a list
  for (u32 i = 0; i < num; i++) {
    if (checked[i]) VecPush(picks, labels[i]);
  }
  state->stack[state->top++] = AddList(state, picks);
}

// <name> ^GrantFeature: grant a defined feature by name, variant 0 (a
// unique feature already granted is replaced) — a background's origin
// feat. An undefined name alerts rather than silently dropping the gain.
void TrapGrantFeature(CalcState *state)
{
  Assert(state->top >= 1);
  u32 name = (u32)state->stack[--state->top];
  Card *def = FindCard('F', name);
  if (!def) {
    Alert("That feat isn't in the app yet - track it at the table");
    return;
  }
  GrantFeatureVersion(def, 0);
}

// <variant> <name> ^GrantFeatureVersion: grant an instance with a variant
// — a background granting Magic Initiate (Cleric), where the variant is
// the class name's hash; the same alert covers an undefined name.
void TrapGrantFeatureVersion(CalcState *state)
{
  Assert(state->top >= 2);
  u32 name = (u32)state->stack[--state->top];
  u32 variant = (u32)state->stack[--state->top];
  Card *def = FindCard('F', name);
  if (!def) {
    Alert("That feat isn't in the app yet - track it at the table");
    return;
  }
  GrantFeatureVersion(def, variant);
}

// ^RevokeGrants: unassign everything the CURRENT entity sourced — a
// changeable feat pick (Versatile) unwinding its earlier grant before a
// different one. The unified cascade removes the granted features (and
// their footprints), plus any effects/spells the entity applied directly.
void TrapRevokeGrants(CalcState *state)
{
  CascadeBySource(CurrentSourceId());
}

// <variant> <name> ^Granted: is the instance granted? — a feat offer's
// remembered-check seed
void TrapGranted(CalcState *state)
{
  Assert(state->top >= 2);
  u32 name = (u32)state->stack[--state->top];
  u32 variant = (u32)state->stack[--state->top];
  Card *def = FindCard('F', name);
  state->stack[state->top++] = def && GrantedVariant(def, variant) ? 1 : 0;
}

// <variant> <name> ^RevokeFeatureVersion: revoke a specific instance —
// Versatile re-picking its origin feat removes the one it granted
void TrapRevokeFeatureVersion(CalcState *state)
{
  Assert(state->top >= 2);
  u32 name = (u32)state->stack[--state->top];
  u32 variant = (u32)state->stack[--state->top];
  Card *def = FindCard('F', name);
  if (!def) return;
  RevokeFeatureVersion(def, variant);
}

// removes a specific instance of the def, running its onremove
void RevokeFeatureVersion(Card *def, u32 variant)
{
  Feature *feat = GrantedVariant(def, variant);
  if (feat) RemoveFeatureInstance(feat);
}

// two-phase (model.md "Execution rules"); the cascade takes everything it
// granted, applied or learned
void RemoveFeatureInstance(Feature *feat)
{
  if (feat->removing) return;
  feat->removing = true;
  // still fully valid: a sitting checklist drops its rows before the
  // instance and its footprint go (the observer no-ops outside a sitting)
  NotifyFeatureChange(feat, false);
  RunInstanceCode(feat, CardCode(feat->def, hOnRemove));
  UnobserveFeature(feat);
  FinishRemove(feat);
  featuresVersion++;
  InvalidatePrepared();
}

void RevokeFeature(Card *def)
{
  Feature *feat = GrantedOf(def);
  if (feat) RemoveFeatureInstance(feat);
}

// a restored instance (save.c): the row and hooks by scope; no onadd re-run
// (its deltas are in the restored adjustments)
void RestoreFeature(Feature *feat)
{
  featuresVersion++;
  BuildFeatureView(feat);
  RegisterCardHooks(feat->def, SCOPE_ASSIGNED, feat);
  InvalidatePrepared();
}

bool FeatureGranted(Card *def)
{
  return GrantedOf(def) != nil;
}

Feature *FeatureById(u32 id)
{
  Instance *inst = InstanceById(id);
  return inst && inst->def->type == 'F' ? inst : nil;
}

// the entity when it's a granted feature — one link of the kind chain
Feature *FeatureForEntity(void *entity)
{
  Instance *inst = InstanceForEntity(entity);
  return inst && inst->def->type == 'F' ? inst : nil;
}

void UseFeature(Feature *feat)
{
  RunInstanceCode(feat, CardCode(feat->def, hOnUse));
}

static bool CardHasSetup(Card *def)
{
  for (u32 i = 0; i < def->numHooks; i++) {
    if (CardHookId(def, i) == HashStr("setup")) return true;
  }
  return false;
}

// The correction affordance: a card with "setup" records opens its EDIT
// MENU — the setup rows plus any "editactions" extras, random access, no
// Done (editing is revisiting, not completing); otherwise onedit runs.
// [A] dispatches between use and edit.
void EditFeature(Feature *feat)
{
  if (CardHasSetup(feat->def)) {
    RunFeatureEditMenu(feat, GetString(feat->def->id));
    return;
  }
  RunInstanceCode(feat, CardCode(feat->def, hOnEdit));
}

bool FeatureHasUse(Card *def)  { return CardCode(def, hOnUse) != nil; }

bool FeatureHasEdit(Card *def)
{
  return CardCode(def, hOnEdit) != nil || CardHasSetup(def);
}

void InitFeatures(void)
{
  hViewdef = HashStr("viewdef");
  hOnUse = HashStr("onuse");
  hOnEdit = HashStr("onedit");
  hOnAdd = HashStr("onadd");
  hOnRemove = HashStr("onremove");
  hType = HashStr("type");
  hClass = HashStr("class");
  hSubclass = HashStr("subclass");
  hSpecies = HashStr("species");
  hBackground = HashStr("background");
  hLevel = HashStr("level");
  hUniversal = HashStr("universal");
  hRepeatLevels = HashStr("repeatlevels");

  // the sweep is driven by its origin stats: a pick just sets one, the
  // change grants what it now owes (design.md "Leveling Up"). Level is
  // NOT observed — its sweep runs explicitly in RunLevelUp, after the
  // level's onlevelup, so a same-level grant carries no onlevelup.
  ObserveStat(HashStr("Class"), SweepOnOriginChange, nil);
  ObserveStat(HashStr("Subclass"), SweepOnOriginChange, nil);
  ObserveStat(HashStr("Species"), SweepOnOriginChange, nil);
  ObserveStat(HashStr("Background"), SweepOnOriginChange, nil);
}
