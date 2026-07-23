#include "feature.h"
#include "effect.h"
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

static u32 hViewdef, hOnUse, hOnEdit, hOnAdd, hOnRemove;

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
// instance uniformly ([Select] reads the card either way).
static void BuildFeatureView(Feature *feat)
{
  if (!FeatViewDef(feat->def)) {
    feat->view = (View*)NewLabelView(GetString(feat->def->id));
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
  FreeContext(&st);
  SetCurrentEntity(prev);
}

// grant creates a fresh instance and runs onadd. An instance is (def,
// version): ordinary features are singletons (version 0), and a
// repeatable feat held twice is two instances of one def, versioned by
// what distinguishes them (Magic Initiate by class-name hash; design.md
// "Features"). Re-granting an existing (def, version) is a no-op.
u32 FeatureSourceId(Feature *feat)
{
  return feat->version ? feat->def->id ^ feat->version : feat->def->id;
}

u32 CurrentSourceId(void)
{
  Feature *feat = FeatureForEntity(CurrentEntity());
  return feat ? FeatureSourceId(feat) : 0;
}

// the grant itself, without the setup checklist: the silent paths (the
// creation kit, a level's auto-grants) present setup rows instead.
// The instance records WHO granted it (the current entity, when that is
// a feature): revoking the granter cascades through it.
Feature *GrantFeatureQuiet(Card *def, u32 version)
{
  for (u32 i = 0; i < VecCount(granted); i++) {
    if (granted[i]->def == def && granted[i]->version == version) {
      return granted[i];
    }
  }

  Feature *feat = Alloc(sizeof(Feature));
  feat->def = def;
  feat->version = version;
  feat->source = CurrentSourceId();
  feat->view = nil;
  feat->state = 0;
  for (u32 i = 0; i < def->numSlots; i++) {
    VecPush(feat->state, CardSlots(def)[i].value);
  }
  // in the granted list first: state resolution and the view build both
  // treat membership as existence
  VecPush(granted, feat);
  BuildFeatureView(feat);
  RegisterCardHooks(def, SCOPE_ASSIGNED, feat);
  RunFeatureCode(feat, CardCode(def, hOnAdd));
  InvalidatePrepared();  // its hooks may contribute prepared spells
  return feat;
}

// the player-driven grant: onadd, then the card's setup checklist opens
// (a save restore never comes through here)
Feature *GrantFeatureVersion(Card *def, u32 version)
{
  // a quiet grant: the feat's setup never opens as a nested dialog. It
  // surfaces as a pending-setup ROW instead — appended to the open
  // checklist when granted from a checklist item (Human's Versatile,
  // offers.c AppendPendingSetup), or led by the granting card's own
  // setup checklist when granted from onadd (a background's origin feat,
  // RunFeatureSetup pushes rows for features it sourced). So the player
  // does the setup as a list item, never a dialog-within-a-dialog.
  return GrantFeatureQuiet(def, version);
}

void GrantFeature(Card *def)
{
  GrantFeatureVersion(def, 0);
}

/*
<category> ^GrantClassFeatures: the class card's grant engine — quietly
grant every defined feature of the category whose level has arrived
(a `level:` attribute <= Level, subclass empty or matching, not already
granted). Catch-up rather than exact-level, so it's idempotent: the
class card fires it on levelup AND onadd (a class card added to a
leveled character pulls in everything owed), and the subclass card
fires it after a pick — "each of your subclass's features that are of
your Wizard level or lower." Grants stay silent; the levelup flow
surfaces the newcomers' pending setups (design.md "Leveling Up").
*/
void TrapGrantClassFeatures(CalcState *state)
{
  Assert(state->top >= 1);
  u32 category = (u32)state->stack[--state->top];
  i32 level = StatValue("Level");
  for (u32 i = 0; i < NumCardsOfType('F'); i++) {
    Card *def = CardOfTypeAt('F', i);
    if (CardStringHash(def, HashStr("category")) != category) continue;
    i32 at = CardInt(def, HashStr("level"), 0);
    if (at < 1 || at > level) continue;
    u32 subclass = CardStringHash(def, HashStr("subclass"));
    if (subclass && subclass != (u32)StatValue("Subclass")) continue;
    if (FeatureGranted(def)) continue;
    GrantFeatureQuiet(def, 0);
  }
}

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

  RunMultiChoose(title, noun, labels, num, numSlots, checked);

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

// <labels> <flags> <slots> <title> <noun> ^ChooseProfs: the card-facing
// wrapper (the Wizard's Skills setup). Lists of display names, flag stat
// names, and claim-slot names; runs on the current feature entity.
void TrapChooseProfs(CalcState *state)
{
  Assert(state->top >= 5);
  u32 noun = (u32)state->stack[--state->top];
  u32 title = (u32)state->stack[--state->top];
  i32 *slots = ClaimList(state, (u32)state->stack[--state->top]);
  i32 *flags = ClaimList(state, (u32)state->stack[--state->top]);
  i32 *labels = ClaimList(state, (u32)state->stack[--state->top]);
  u32 num = VecCount(labels);
  u32 numSlots = VecCount(slots);
  Assert(num <= MAX_PROF && numSlots <= MAX_PROF);

  char *labelStrs[MAX_PROF], *flagStrs[MAX_PROF], *slotStrs[MAX_PROF];
  for (u32 i = 0; i < num; i++) {
    labelStrs[i] = GetString((u32)labels[i]);
    flagStrs[i] = GetString((u32)flags[i]);
  }
  for (u32 k = 0; k < numSlots; k++) slotStrs[k] = GetString((u32)slots[k]);

  RunChooseProfs(CurrentEntity(), GetString(title), GetString(noun),
      labelStrs, flagStrs, num, slotStrs, numSlots);
  FreeVec(labels);
  FreeVec(flags);
  FreeVec(slots);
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

// ^RevokeGrants: revoke everything the CURRENT entity granted — a
// changeable feat pick (Versatile) unwinding its earlier grant before a
// different one; the engine's source cascade does the removal
void TrapRevokeGrants(CalcState *state)
{
  RevokeBySource(CurrentSourceId());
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
      if (granted[i]->def == def && granted[i]->version == version) yes = 1;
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

static void RevokeAt(u32 i);

// removes a specific instance of the def, running its onremove
void RevokeFeatureVersion(Card *def, u32 version)
{
  for (u32 i = 0; i < VecCount(granted); i++) {
    Feature *feat = granted[i];
    if (feat->def != def || feat->version != version) continue;
    RevokeAt(i);
    return;
  }
}

// removes the first instance of the def — with versioned instances the
// caller picks by version when it matters (nothing does yet)
static void RevokeAt(u32 i)
{
  Feature *feat = granted[i];
  u32 source = FeatureSourceId(feat);
  RunFeatureCode(feat, CardCode(feat->def, hOnRemove));
  // the instance's whole footprint goes with it: effects it applied,
  // spells it learned, and features it granted — one source id ties
  // them all (design.md "Cards")
  RemoveEffectsBySource(source);
  ForgetSpellsBySource(source);
  UnregisterAllOwned(feat);
  UnobserveFeature(feat);
  if (feat->view) DestroyView(feat->view);
  FreeVec(feat->state);  // state goes with the instance; a regrant starts fresh
  Free(feat);
  VecDelete(granted, i);
  InvalidatePrepared();
  RevokeBySource(source);
}

void RevokeBySource(u32 source)
{
  for (u32 i = 0; i < VecCount(granted); ) {
    if (granted[i]->source == source) RevokeAt(i);
    else i++;
  }
}

void RevokeFeature(Card *def)
{
  for (u32 i = 0; i < VecCount(granted); i++) {
    if (granted[i]->def != def) continue;
    RevokeAt(i);
    return;
  }
}

// rebuild a granted instance from a save (see save.c): saved version and
// state, hooks by scope, no onadd re-run (its deltas are in the restored
// adjustments).
void RestoreFeature(Card *def, u32 version, u32 source, i32 *state,
    u32 stateLen)
{
  Feature *feat = Alloc(sizeof(Feature));
  feat->def = def;
  feat->version = version;
  feat->source = source;
  feat->view = nil;
  feat->state = 0;
  // slot-count drift policy: a def revision may add or drop slots since
  // the record was written — saved values fill what still exists, new
  // slots take their defaults, surplus saved values drop
  for (u32 i = 0; i < def->numSlots; i++) {
    VecPush(feat->state, i < stateLen ? state[i] : CardSlots(def)[i].value);
  }
  VecPush(granted, feat);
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
    if (granted[i]->def == def) return true;
  }
  return false;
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

// The correction affordance: a card with "setup" offers opens its EDIT
// MENU — the setup rows plus any "editoffers" extras, random access, no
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

}
