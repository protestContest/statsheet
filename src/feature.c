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

static Feature **granted = 0;  // vec of instance pointers, in grant order
static u32 featuresVersion = 0;  // bumps on any grant, revoke or restore

u32 FeaturesVersion(void) { return featuresVersion; }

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

// "Name (Version)" for a versioned instance (a Feat slot's "Feat (Level
// 4)"); the version hash interns its display text at the grant sweep, so
// GetString resolves it. Interned once so the label pointer is permanent —
// NewLabelView borrows, never copies.
static char *VersionedName(Card *def, u32 version)
{
  char *name = GetString(def->id);
  char *ver = GetString(version);
  char buf[64];
  char *e = buf;
  for (char *p = name; *p && e < buf + sizeof(buf) - 4; p++) *e++ = *p;
  *e++ = ' ';
  *e++ = '(';
  for (char *p = ver; *p && e < buf + sizeof(buf) - 2; p++) *e++ = *p;
  *e++ = ')';
  return GetString(InternString(buf, (u32)(e - buf)));
}

// Every granted feature owns a row: the card's viewdef, or — for cards
// that declare none (a species, a background) — a plain label of the
// card's name, so the features page can lay out, draw, and select every
// instance uniformly ([Select] reads the card either way). A versioned
// instance labels "Name (Version)".
static void BuildFeatureView(Feature *feat)
{
  if (!FeatViewDef(feat->def)) {
    char *label = feat->version ? VersionedName(feat->def, feat->version)
                                : GetString(feat->def->id);
    feat->view = (View*)NewLabelView(label);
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

// lifecycle expressions run with the instance as the current entity
static void RunFeatureCode(Feature *feat, char *code)
{
  if (!code) return;
  void *prev = SetCurrentEntity(feat);
  CalcState st;
  InitCalcState(&st);
  st.pc = (u8*)code;
  Eval(&st);
  Assert(st.top == 0);
  Assert(st.auxTop == 0);
  FreeContext(&st);
  SetCurrentEntity(prev);
}

// grant creates a fresh instance and runs onadd. An instance is (def,
// version): ordinary features are singletons (version 0), and a
// repeatable feat held twice is two instances of one def, versioned by
// what distinguishes them (Magic Initiate by class-name hash; design.md
// "Features"). Re-granting an existing (def, version) is a no-op.
// an instance's id is its source stamp — identity is the id, never derived
// from name or version (design.md "The instance model")
u32 FeatureSourceId(Feature *feat)
{
  return feat->id;
}

// the current entity's instance id, whatever kind it is (0 when it has no
// instance identity — a manual action, or a spell card mid-cast, whose
// applied effects are managed by concentration/duration, not the cascade)
u32 CurrentSourceId(void)
{
  void *entity = CurrentEntity();
  if (!entity) return 0;
  Feature *feat = FeatureForEntity(entity);
  if (feat) return feat->id;
  Effect *effect = EffectForEntity(entity);
  if (effect) return effect->id;
  Item *item = ItemForEntity(entity);
  if (item) return item->id;
  return 0;
}

// the grant itself, without the setup checklist: the silent paths (the
// creation kit, a level's auto-grants) present setup rows instead.
// The instance records WHO granted it (the current entity, when that is
// a feature): revoking the granter cascades through it.
Feature *GrantFeatureQuiet(Card *def, u32 version)
{
  for (u32 i = 0; i < VecCount(granted); i++) {
    if (granted[i]->def == def && granted[i]->version == version
        && !granted[i]->removing) {
      return granted[i];
    }
  }

  Feature *feat = Alloc(sizeof(Feature));
  feat->def = def;
  feat->id = NewInstanceId();
  feat->version = version;
  feat->source = CurrentSourceId();
  feat->view = nil;
  feat->state = 0;
  feat->removing = false;
  for (u32 i = 0; i < def->numSlots; i++) {
    VecPush(feat->state, CardSlots(def)[i].value);
  }
  // in the granted list first: state resolution and the view build both
  // treat membership as existence
  VecPush(granted, feat);
  featuresVersion++;
  BuildFeatureView(feat);
  RegisterCardHooks(def, SCOPE_ASSIGNED, feat);
  RunFeatureCode(feat, CardCode(def, hOnAdd));
  InvalidatePrepared();  // its hooks may contribute prepared spells
  // fully live now: a sitting checklist folds its setup rows in (the
  // observer no-ops outside a live sitting)
  NotifyFeatureChange(feat, true);
  return feat;
}

// the player-driven grant: onadd, then the card's setup checklist opens
// (a save restore never comes through here)
Feature *GrantFeatureVersion(Card *def, u32 version)
{
  // a quiet grant: the feat's setup never opens as a nested dialog. Its
  // setup rows surface flattened instead — the OnFeatureChange observer
  // folds them into the open checklist when granted from a checklist item
  // (Human's Versatile), or RunFeatureSetup gathers the granting card's
  // sourced sub-features when granted from onadd (a background's origin
  // feat). So the player does the setup as list items, never a
  // dialog-within-a-dialog.
  return GrantFeatureQuiet(def, version);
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
versioned by that level's display string ("Level N"), so the standard
"Name (Version)" row reads "Feat (Level 4)" and several coexist.
GrantFeatureQuiet dedups per (def, version), so re-runs are idempotent.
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
    GrantFeatureQuiet(def, InternString(buf, (u32)(e - buf)));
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
    slotPtr[k] = FeatureStateSlot(entity, HashStr(slots[k]));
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

// <name> ^GrantFeature: grant a defined feature by name (version 0; a
// no-op when already granted) — a background's origin feat granting
// itself from its checklist offer. An undefined name alerts rather than
// silently dropping the gain.
void TrapGrantFeature(CalcState *state)
{
  Assert(state->top >= 1);
  u32 name = (u32)state->stack[--state->top];
  Card *def = FindCard('F', name);
  if (!def) {
    Alert("That feat isn't in the app yet - track it at the table");
    return;
  }
  // grant-or-fetch; GrantFeatureVersion opens the setup checklist for
  // new AND existing instances alike (an existing one re-opens to edit)
  GrantFeatureVersion(def, 0);
}

// <version> <name> ^GrantFeatureVersion: grant a versioned instance — a
// background granting Magic Initiate (Cleric), where the version is the
// class name's hash; the same alert covers an undefined name. An
// existing instance re-opens its setup checklist for editing; a new
// grant runs it from the grant itself.
void TrapGrantFeatureVersion(CalcState *state)
{
  Assert(state->top >= 2);
  u32 name = (u32)state->stack[--state->top];
  u32 version = (u32)state->stack[--state->top];
  Card *def = FindCard('F', name);
  if (!def) {
    Alert("That feat isn't in the app yet - track it at the table");
    return;
  }
  GrantFeatureVersion(def, version);
}

// ^RevokeGrants: unassign everything the CURRENT entity sourced — a
// changeable feat pick (Versatile) unwinding its earlier grant before a
// different one. The unified cascade removes the granted features (and
// their footprints), plus any effects/spells the entity applied directly.
void TrapRevokeGrants(CalcState *state)
{
  CascadeBySource(CurrentSourceId());
}

// <version> <name> ^Granted: is the instance granted? — a feat offer's
// remembered-check seed
void TrapGranted(CalcState *state)
{
  Assert(state->top >= 2);
  u32 name = (u32)state->stack[--state->top];
  u32 version = (u32)state->stack[--state->top];
  Card *def = FindCard('F', name);
  i32 yes = 0;
  if (def) {
    for (u32 i = 0; i < VecCount(granted); i++) {
      if (granted[i]->def == def && granted[i]->version == version
          && !granted[i]->removing) yes = 1;
    }
  }
  state->stack[state->top++] = yes;
}

// <version> <name> ^RevokeFeatureVersion: revoke a specific instance —
// Versatile re-picking its origin feat removes the one it granted
void TrapRevokeFeatureVersion(CalcState *state)
{
  Assert(state->top >= 2);
  u32 name = (u32)state->stack[--state->top];
  u32 version = (u32)state->stack[--state->top];
  Card *def = FindCard('F', name);
  if (!def) return;
  RevokeFeatureVersion(def, version);
}

// <version> ^SetVersion: re-version the current feature instance in place.
// Identity is the id (design.md "The instance model"), so the footprint and
// source tags survive untouched; refused with an alert when that (name,
// version) is already granted — the uniqueness backstop (the choosing row
// disables taken versions via ^Granted first). Its user is a feat's first
// setup row (Magic Initiate's Spell List) picking its own variant.
void TrapSetVersion(CalcState *state)
{
  Assert(state->top >= 1);
  u32 version = (u32)state->stack[--state->top];
  Feature *feat = FeatureForEntity(CurrentEntity());
  if (!feat) return;  // only features version themselves today
  if (feat->version == version) return;
  for (u32 i = 0; i < VecCount(granted); i++) {
    if (granted[i] != feat && granted[i]->def == feat->def
        && granted[i]->version == version && !granted[i]->removing) {
      static char msg[80];
      msg[0] = 0;
      char *cur = StrCat(msg, "You already have ");
      *cur = 0;
      cur = StrCat(cur, version ? VersionedName(feat->def, version)
                                : GetString(feat->def->id));
      *cur = 0;
      Alert(msg);
      return;
    }
  }
  feat->version = version;
  // the row's label and viewdef read the version, so rebuild and repaint
  if (feat->view) DestroyView(feat->view);
  BuildFeatureView(feat);
  RefreshFeatureRow(feat);
  InvalidatePrepared();  // claim filters key on the version
}

static void RevokeAt(u32 i);

// removes a specific instance of the def, running its onremove
void RevokeFeatureVersion(Card *def, u32 version)
{
  for (u32 i = 0; i < VecCount(granted); i++) {
    Feature *feat = granted[i];
    if (feat->def != def || feat->version != version || feat->removing) continue;
    RevokeAt(i);
    return;
  }
}

// removes the first instance of the def — with versioned instances the
// caller picks by version when it matters (nothing does yet)
// two-phase, like effect removal (see RemoveEffectAt)
static void RevokeAt(u32 i)
{
  Feature *feat = granted[i];
  if (feat->removing) return;
  feat->removing = true;
  u32 id = feat->id;
  // still fully valid: a sitting checklist drops its rows before the
  // instance and its footprint go (the observer no-ops outside a sitting)
  NotifyFeatureChange(feat, false);
  RunFeatureCode(feat, CardCode(feat->def, hOnRemove));
  UnregisterAllOwned(feat);
  UnobserveFeature(feat);
  for (i = 0; i < VecCount(granted) && granted[i] != feat; i++) {}
  Assert(i < VecCount(granted));
  VecDelete(granted, i);
  featuresVersion++;
  if (feat->view) DestroyView(feat->view);
  FreeVec(feat->state);  // state goes with the instance; a regrant starts fresh
  Free(feat);
  InvalidatePrepared();
  // the instance's whole footprint goes with it: effects it applied,
  // spells it learned, and features it granted — the one cascade rule,
  // keyed on this instance's id (design.md "The instance model")
  CascadeBySource(id);
}

void RevokeBySource(u32 source)
{
  bool revoked = true;
  while (revoked) {  // revokes cascade and shift indices; rescan
    revoked = false;
    for (u32 i = 0; i < VecCount(granted); i++) {
      if (granted[i]->source == source && !granted[i]->removing) {
        RevokeAt(i);
        revoked = true;
        break;
      }
    }
  }
}

void RevokeFeature(Card *def)
{
  for (u32 i = 0; i < VecCount(granted); i++) {
    if (granted[i]->def != def || granted[i]->removing) continue;
    RevokeAt(i);
    return;
  }
}

// rebuild a granted instance from a save (see save.c): saved version and
// state, hooks by scope, no onadd re-run (its deltas are in the restored
// adjustments).
void RestoreFeature(Card *def, u32 id, u32 version, u32 source, i32 *state,
    u32 stateLen)
{
  Feature *feat = Alloc(sizeof(Feature));
  feat->def = def;
  feat->id = id;
  feat->version = version;
  feat->source = source;
  feat->view = nil;
  feat->state = 0;
  feat->removing = false;
  // slot-count drift policy: a def revision may add or drop slots since
  // the record was written — saved values fill what still exists, new
  // slots take their defaults, surplus saved values drop
  for (u32 i = 0; i < def->numSlots; i++) {
    VecPush(feat->state, i < stateLen ? state[i] : CardSlots(def)[i].value);
  }
  VecPush(granted, feat);
  featuresVersion++;
  BuildFeatureView(feat);
  RegisterCardHooks(def, SCOPE_ASSIGNED, feat);
  InvalidatePrepared();
}

Feature **GrantedFeatures(void)
{
  return granted;
}

bool FeatureGranted(Card *def)
{
  for (u32 i = 0; i < VecCount(granted); i++) {
    if (granted[i]->def == def && !granted[i]->removing) return true;
  }
  return false;
}

Feature *FeatureById(u32 id)
{
  for (u32 i = 0; i < VecCount(granted); i++) {
    if (granted[i]->id == id) return granted[i]->removing ? nil : granted[i];
  }
  return nil;
}

// the entity when it's a granted feature — one link of the kind chain
Feature *FeatureForEntity(void *entity)
{
  for (u32 i = 0; i < VecCount(granted); i++) {
    if (granted[i] == (Feature*)entity) return granted[i];
  }
  return nil;
}

void UseFeature(Feature *feat)
{
  RunFeatureCode(feat, CardCode(feat->def, hOnUse));
}

static bool CardHasSetup(Card *def)
{
  for (u32 i = 0; i < def->numHooks; i++) {
    if (CardHooks(def)[i].name == HashStr("setup")) return true;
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
  RunFeatureCode(feat, CardCode(feat->def, hOnEdit));
}

bool FeatureHasUse(Card *def)  { return CardCode(def, hOnUse) != nil; }

bool FeatureHasEdit(Card *def)
{
  return CardCode(def, hOnEdit) != nil || CardHasSetup(def);
}

// the entity's named slot when it's a granted feature, nil otherwise —
// one link of ^State's resolution chain
i32 *FeatureStateSlot(void *entity, u32 nameHash)
{
  for (u32 i = 0; i < VecCount(granted); i++) {
    if (granted[i] != entity) continue;
    Feature *feat = granted[i];
    for (u32 n = 0; n < feat->def->numSlots; n++) {
      if (CardSlots(feat->def)[n].name == nameHash) return &feat->state[n];
    }
    Assert(false);  // the entity is a feature but the slot doesn't exist
  }
  return nil;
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
