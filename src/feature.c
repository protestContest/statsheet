#include "feature.h"
#include "context.h"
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

static u32 hViewdef, hOnUse, hOnEdit, hOnAdd, hOnRemove, hLevel;

// the OnFeatureChange observer: the open checklist, notified as grants and
// revokes reshape the granted set mid-sitting (offers.c)
static FeatureChangeFn changeObserver;

void SetFeatureChangeObserver(FeatureChangeFn fn) { changeObserver = fn; }

static void NotifyFeatureChange(Feature *feat, bool granted_)
{
  if (changeObserver) changeObserver(feat, granted_);
}

// background → species → class → other, for the sitting checklist's order:
// a feature reads as its root's (the card at the top of its Source chain)
int FeatureAxisOrder(Feature *feat)
{
  for (u32 guard = 0; guard < 32; guard++) {
    Feature *up = feat->source ? FeatureById(feat->source) : nil;
    if (!up) break;
    feat = up;
  }
  u32 c = CardStringHash(feat->def, HashStr("category"));
  if (c == HashStr("Background")) return 0;
  if (c == HashStr("Species")) return 1;
  if (c == HashStr("Class")) return 2;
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
// a feature's row: its name, then its viewdef's widgets (or its pools')
static void BuildFeatureView(Feature *feat)
{
  char *label = InstanceLabel(feat);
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

/*
Granting (model.md "Granting"): cards grant cards. A feature with `levels`
gets one instance per listed level the character has reached, each
recording its level; one without takes its parent's level (a root is level
1's, a hand-added card the current Level's). It's idempotent per (card, variant,
parent, level), so a parent grants its list in onadd and levelup.after alike.
*/

// what this parent already granted of the card at that level (-1: any), or
// nil. A grant asked with no variant matches whatever variant the instance
// has taken since (Wizard Subclass becomes "Abjurer")
static Feature *GrantedBy(Card *def, u32 variant, u32 source, i32 level)
{
  for (u32 i = 0; i < NumFeatures(); i++) {
    Feature *f = FeatureAt(i);
    if (f->def == def && (!variant || f->variant == variant) && f->source == source
        && !f->removing && (level < 0 || f->level == level)) return f;
  }
  return nil;
}

// the level a card is granted at (its `level`), or 0 for none
static i32 GrantLevel(Card *def) { return CardInt(def, hLevel, 0); }

static i32 CurrentLevel(void) { return Max(1, StatValue("Level")); }

static Feature *GrantAt(Card *def, u32 variant, u32 source, i32 level)
{
  if (!PolicyMany(def)) {
    Feature *old = GrantedOf(def);
    if (old) RemoveFeatureInstance(old);
  }

  Feature *feat = NewInstance(def, variant, source);
  feat->level = (u8)level;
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

/*
The level a grant records: the card's `level`; else a level checklist's
("Level" ^Context: a feat picked on the Wizard's level-8 row is a level-8
feature); else its parent's; a root (Character, a creation pick) level 1's,
a card added by hand the current level's.
*/
static i32 GrantedLevel(Card *def, u32 source)
{
  i32 level = GrantLevel(def);
  if (level) return level;
  if (ChainField(HashStr("Level"), &level) && level > 0) return level;
  Instance *parent = source ? InstanceById(source) : nil;
  bool root = IsOriginCard(def) || def->id == HashStr("Character");
  return parent && parent->level ? parent->level : root ? 1 : CurrentLevel();
}

// the instance granted or already there (per card, variant, source and
// level: a repeatable feat taken at 4 and 8 is two); nil when its level
// hasn't come yet
Feature *GrantFeatureFrom(Card *def, u32 variant, u32 source)
{
  i32 level = GrantedLevel(def, source);
  if (level > CurrentLevel()) return nil;
  Feature *had = GrantedBy(def, variant, source, level);
  return had ? had : GrantAt(def, variant, source, level);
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

// the creation picks: a class, background or species card (its category)
bool IsOriginCard(Card *def)
{
  u32 c = CardStringHash(def, HashStr("category"));
  return c == HashStr("Class") || c == HashStr("Background") || c == HashStr("Species");
}

/*
Levels (model.md "Levels"): lowering the Level removes every feature granted
above it, with what it brought; the change marks this pending, and the flow
that made it applies it at its next boundary, never inside the notification.
A level-up gives a parentless `levels` feature (a scan, Add Feature) its new
level's instance; parents grant their own children in levelup.after.
*/
static bool levelPending;

static void DropFeaturesAbove(i32 level)
{
  for (bool more = true; more; ) {
    more = false;
    for (u32 i = 0; i < NumFeatures(); i++) {
      Feature *f = FeatureAt(i);
      if (f->removing || f->level <= level) continue;
      RemoveFeatureInstance(f);
      more = true;
      break;
    }
  }
}

/*
`leveldown` for one lost level, run by each card that has it, but a feature
only for the levels after it was gained (it never chose anything before)
*/
static void FireLevelDown(i32 lost)
{
  u32 hook = HashStr("leveldown");
  u32 *ids = 0;  // the card code may remove instances: walk by id
  for (u32 i = 0; i < NumInstances(); i++) VecPush(ids, InstanceAt(i)->id);
  for (u32 n = 0; n < VecCount(ids); n++) {
    Instance *inst = InstanceById(ids[n]);
    if (!inst || inst->removing) continue;
    if (inst->def->type == 'F' && lost <= inst->level) continue;
    for (u32 h = 0; h < inst->def->numHooks; h++) {
      if (CardHookId(inst->def, h) != hook) continue;
      void *prev = SetCurrentEntity(inst);
      Frame *frame = OpenFrame(false);  // "Level" ^Context: the lost level
      SetField(frame, HashStr("Level"), lost);
      CalcState st;
      InitCalcState(&st);
      st.stack[st.top++] = lost;
      st.pc = (u8*)CardHookCode(inst->def, h);
      Eval(&st);
      Assert(st.top == 0 && st.auxTop == 0);
      FreeContext(&st);
      CloseFrame(frame);
      SetCurrentEntity(prev);
    }
  }
  FreeVec(ids);
}

/*
The level's fall (model.md "Levels"): `leveldown` fires once per level lost,
highest first, with that level, so a card undoes what it chose there (its
per-level slots); then the features above the new level go. A rise is
noted at once, so a later fall knows the levels it crosses.
*/
static i32 lastLevel;

static void LevelChanged(void *ctx)
{
  levelPending = true;
  lastLevel = Max(lastLevel, StatValue("Level"));
}

void RunPendingLevelChange(void)
{
  if (!levelPending) return;
  levelPending = false;
  i32 level = StatValue("Level");
  for (i32 lost = lastLevel; lost > level; lost--) FireLevelDown(lost);
  lastLevel = level;
  DropFeaturesAbove(level);
}

void ForgetLevel(void) { lastLevel = 0; }

// the root: the engine card every character has (model.md "Granting")
Feature *GrantCharacter(void)
{
  Card *def = FindCard('F', HashStr("Character"));
  return def ? GrantFeatureFrom(def, 0, 0) : nil;
}

bool IsCharacterRoot(Feature *f) { return f && f->def->id == HashStr("Character"); }

bool IsRulesCard(Card *def)
{
  return CardStringHash(def, HashStr("category")) == HashStr("Rules");
}

bool FromCharacter(Feature *f)
{
  for (u32 guard = 0; f && guard < 32; guard++) {
    Feature *up = f->source ? FeatureById(f->source) : nil;
    if (IsCharacterRoot(up)) return true;
    f = up;
  }
  return false;
}

// <variant> <name> ^GrantFeature: grant a defined feature by name, owned by
// Self, with a variant (0 for none): a class's features, a background's
// origin feat, Sage's Magic Initiate (Wizard). Idempotent and per level
// (GrantFeatureFrom); an undefined name alerts rather than silently
// dropping the gain.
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

/*
variant name ^RevokeFeature: revoke the one feature Self granted with that
name and variant at this level ("Level" ^Context: a level row's re-pick, a
leveldown), or at any level without one; the cascade takes what it granted
*/
void TrapRevokeFeature(CalcState *state)
{
  Assert(state->top >= 2);
  u32 name = (u32)state->stack[--state->top];
  u32 variant = (u32)state->stack[--state->top];
  Card *def = FindCard('F', name);
  i32 level = -1;
  if (!ChainField(HashStr("Level"), &level) || level <= 0) level = -1;
  Feature *f = def ? GrantedBy(def, variant, CurrentSourceId(), level) : nil;
  if (f) RemoveFeatureInstance(f);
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

// a feature's Use, from its row: done (it spends nothing; what takes an
// action is in the turn lists)
bool UseFeature(Feature *feat)
{
  return RunInstanceUse(feat, CardCode(feat->def, hOnUse));
}

// [A] dispatches between Use and Edit: the Edit menu holds the card's
// setup rows, its pools and its onedit
void EditFeature(Feature *feat)
{
  RunInstanceEdit(feat);
}

bool FeatureHasUse(Card *def)  { return CardCode(def, hOnUse) != nil; }

bool FeatureHasEdit(Card *def) { return InstanceHasEdit(def); }

void InitFeatures(void)
{
  hViewdef = HashStr("viewdef");
  hOnUse = HashStr("onuse");
  hOnEdit = HashStr("onedit");
  hOnAdd = HashStr("onadd");
  hOnRemove = HashStr("onremove");
  hLevel = HashStr("level");
  // a lowered Level drops what came above it, at the flow's next boundary
  ObserveStat(HashStr("Level"), LevelChanged, nil);
}
