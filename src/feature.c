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
static u32 hClass, hSubclass, hLevel;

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
  u32 c = CardStringHash(feat->def, HashStr("category"));
  if (c == HashStr("Background")) return 0;
  if (c == HashStr("Species")) return 1;
  if (c == HashStr("Class") || CardStringHash(feat->def, hClass)) return 2;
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
// a feature's row: its name, then its viewdef's widgets (or its pools'); a
// Level's reads "Level 4"
static void BuildFeatureView(Feature *feat)
{
  char *label = InstanceLabel(feat);
  static char levelLabel[16];
  if (IsLevelInstance(feat)) {
    char *e = StrAppend(StrAppend(levelLabel, levelLabel + sizeof levelLabel - 1, "Level "),
        levelLabel + sizeof levelLabel - 1, GetString(feat->variant));
    label = GetString(InternString(levelLabel, (u32)(e - levelLabel)));  // a lasting copy
  }
  if (!FeatViewDef(feat->def)) {
    feat->view = HasPools(feat->def) ? PoolRow(feat, label) : (View*)NewLabelView(label);
    return;
  }
  void *prev = SetCurrentEntity(feat);  // bindings may read state at build
  feat->view = (View*)BuildWidgetRow(label, FeatViewDef(feat->def));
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
  return GrantFeatureFrom(def, variant, CurrentSourceId());
}

Feature *GrantFeatureFrom(Card *def, u32 variant, u32 source)
{
  if (!PolicyMany(def)) {
    Feature *old = GrantedOf(def);
    if (old) RemoveFeatureInstance(old);
  }

  Feature *feat = NewInstance(def, variant, source);
  if (CardInt(def, HashStr("pinned"), 0)) feat->flags |= INST_PINNED;  // a default pin
  featuresVersion++;
  BuildFeatureView(feat);
  RegisterCardHooks(def, SCOPE_ASSIGNED, feat);
  RunInstanceCode(feat, CardCode(def, hOnAdd));
  FillPools(feat);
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
Species, Background) and the flow that set it runs the sweep at its next
boundary (RunPendingSweep); it also runs at every level-up and once on load. Fully
declarative: the C holds no feature lists, only the axes and the origin
stats. Grants stay silent; the flows surface the newcomers' pending
setups.
*/
static bool SweepMatches(Card *def, u32 cls, u32 sub)
{
  u32 c = CardStringHash(def, hClass);
  // a level and no class: every character's (Heroic Inspiration)
  if (!c) return CardInt(def, hLevel, -1) >= 0 || CardList(def, hLevel, &(u32){0});
  if (c == cls) {
    u32 sc = CardStringHash(def, hSubclass);
    return !sc || sc == sub;  // no subclass = base class; else must match
  }
  return false;
}

// the creation picks: a class, background or species card (its category)
bool IsOriginCard(Card *def)
{
  u32 c = CardStringHash(def, HashStr("category"));
  return c == HashStr("Class") || c == HashStr("Background") || c == HashStr("Species");
}

static bool sweepHeld;  // true across a save restore: grants come from the record
static bool sweepPending;  // an origin stat or Level changed since the last sweep

void HoldGrantSweep(bool held) { sweepHeld = held; }

/*
Levels as instances (model.md "Levels as instances"): each level is an
instance of the Level card, its variant the number ("4"), and everything the
level brings has it as its Source, so revoking it takes them along.
*/
static Card *levelDef;

static i32 LevelNumber(Feature *f)
{
  i32 n = 0;
  for (char *c = GetString(f->variant); c && *c >= '0' && *c <= '9'; c++) n = n*10 + (*c - '0');
  return n;
}

u32 LevelSourceId(i32 n)
{
  if (!levelDef || n < 1) return 0;
  char buf[12];
  char *e = NumToString(n, buf);
  u32 variant = InternString(buf, (u32)(e - buf));
  Feature *f = GrantedVariant(levelDef, variant);
  if (!f) f = GrantFeatureFrom(levelDef, variant, 0);
  return f->id;
}

bool IsLevelInstance(Feature *f) { return f && f->def == levelDef; }

i32 LevelNumberOf(Feature *level) { return LevelNumber(level); }

// the Level a feature came with: up its Source chain; nil when none
Feature *LevelOf(Feature *f)
{
  for (u32 guard = 0; f && guard < 32; guard++) {
    if (f->def == levelDef) return f;
    f = f->source ? InstanceById(f->source) : nil;
  }
  return nil;
}

Feature *LevelInstance(i32 n)
{
  for (u32 i = 0; i < NumInstances(); i++) {
    Feature *f = InstanceAt(i);
    if (f->def == levelDef && !f->removing && LevelNumber(f) == n) return f;
  }
  return nil;
}

// the levels above Level go, with everything they brought (lowering a level)
static void DropLevelsAbove(i32 level)
{
  for (bool more = true; more; ) {
    more = false;
    for (u32 i = 0; i < NumInstances(); i++) {
      Feature *f = InstanceAt(i);
      if (f->def == levelDef && !f->removing && LevelNumber(f) > level) {
        RemoveFeatureInstance(f);
        more = true;
        break;
      }
    }
  }
}

/*
A `level:` list (the Feat slot's `4 8 12 16`) grants a new instance at each
listed level <= Level, its variant that level's display string ("Level N"),
so the row reads "Feat (Level 4)" and several coexist (the card is `policy:
many`). A level already granted is skipped, so re-runs are idempotent.
*/
static void GrantListedLevels(Card *def, i32 *levels, u32 n, i32 level)
{
  for (u32 i = 0; i < n; i++) {
    if (levels[i] > level) continue;
    char buf[20] = "Level ";  // + up to 11 digits
    char *e = NumToString(levels[i], buf + 6);
    u32 variant = InternString(buf, (u32)(e - buf));
    if (!GrantedVariant(def, variant)) GrantFeatureFrom(def, variant, LevelSourceId(levels[i]));
  }
}

// a level's class or subclass feature that no longer matches goes (a
// re-picked subclass): the sweep's members are exactly what it would grant
static void DropStaleMembers(u32 cls, u32 sub)
{
  for (bool more = true; more; ) {
    more = false;
    for (u32 i = 0; i < NumInstances(); i++) {
      Feature *f = InstanceAt(i);
      if (f->removing || f->def->type != 'F' || !CardStringHash(f->def, hClass)) continue;
      if (IsOriginCard(f->def) || SweepMatches(f->def, cls, sub)) continue;
      Feature *src = f->source ? InstanceById(f->source) : nil;
      if (!IsLevelInstance(src)) continue;
      RemoveFeatureInstance(f);
      more = true;
      break;
    }
  }
}

void RunGrantSweep(void)
{
  if (sweepHeld) return;
  sweepPending = false;
  i32 level = StatValue("Level");
  DropLevelsAbove(level);
  for (i32 n = 1; n <= level; n++) LevelSourceId(n);
  u32 cls = (u32)StatValue("Class");
  u32 sub = (u32)StatValue("Subclass");
  DropStaleMembers(cls, sub);
  for (u32 i = 0; i < NumCardsOfType('F'); i++) {
    Card *def = CardOfTypeAt('F', i);
    if (IsOriginCard(def)) continue;  // a pickable, not a member
    if (!SweepMatches(def, cls, sub)) continue;
    u32 n;
    i32 *levels = CardList(def, hLevel, &n);
    if (levels) {
      GrantListedLevels(def, levels, n, level);
      continue;
    }
    i32 at = CardInt(def, hLevel, 0);
    if (at > level || level < 1) continue;
    if (FeatureGranted(def)) continue;
    GrantFeatureFrom(def, CardVariant(def), LevelSourceId(Max(at, 1)));
  }
}

// never inside a stat notification: the change marks the sweep pending, and
// the flow that made it runs it at its next boundary
static void SweepOnOriginChange(void *ctx) { sweepPending = true; }

void RunPendingSweep(void)
{
  if (sweepPending) RunGrantSweep();
}

// <variant> <name> ^GrantFeature: grant a defined feature by name, with a
// variant (0 for none): a background's origin feat, Sage's Magic Initiate
// (Wizard). A unique feature already granted is replaced; an undefined
// name alerts rather than silently dropping the gain.
void TrapGrantFeature(CalcState *state)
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

// a Level's Use reopens its checklist, every choice remembered
void UseFeature(Feature *feat)
{
  if (feat->def == levelDef) RunLevelChecklist(feat);
  else RunInstanceCode(feat, CardCode(feat->def, hOnUse));
}

// [A] dispatches between Use and Edit: the Edit menu holds the card's
// setup rows, its pools and its onedit
void EditFeature(Feature *feat)
{
  RunInstanceEdit(feat);
}

bool FeatureHasUse(Card *def)  { return def == levelDef || CardCode(def, hOnUse) != nil; }

bool FeatureHasEdit(Card *def) { return InstanceHasEdit(def); }

void InitFeatures(void)
{
  hViewdef = HashStr("viewdef");
  hOnUse = HashStr("onuse");
  hOnEdit = HashStr("onedit");
  hOnAdd = HashStr("onadd");
  hOnRemove = HashStr("onremove");
  hClass = HashStr("class");
  hSubclass = HashStr("subclass");
  hLevel = HashStr("level");

  // the sweep is owed when an origin stat or Level changes; flows run it
  // at their boundaries (RunPendingSweep)
  levelDef = FindCard('F', HashStr("Level"));
  ObserveStat(HashStr("Level"), SweepOnOriginChange, nil);
  ObserveStat(HashStr("Class"), SweepOnOriginChange, nil);
  ObserveStat(HashStr("Subclass"), SweepOnOriginChange, nil);
}
