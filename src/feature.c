#include "feature.h"
#include "effect.h"
#include "kit.h"
#include "calc.h"
#include "hooks.h"
#include "spells.h"
#include "stats.h"
#include "save.h"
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

static void BuildFeatureView(Feature *feat)
{
  void *prev = SetCurrentEntity(feat);  // bindings may read state at build
  feat->view = (View*)BuildWidgetRow(FeatViewDef(feat->def));
  SetCurrentEntity(prev);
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
void GrantFeatureVersion(Card *def, u32 version)
{
  for (u32 i = 0; i < VecCount(granted); i++) {
    if (granted[i]->def == def && granted[i]->version == version) return;
  }

  Feature *feat = Alloc(sizeof(Feature));
  feat->def = def;
  feat->version = version;
  feat->view = nil;
  feat->state = 0;
  for (u32 i = 0; i < def->numSlots; i++) {
    VecPush(feat->state, def->slots[i].value);
  }
  // in the granted list first: state resolution and the view build both
  // treat membership as existence
  VecPush(granted, feat);
  if (FeatViewDef(def)) BuildFeatureView(feat);
  RegisterCardHooks(def, SCOPE_ASSIGNED, feat);
  RunFeatureCode(feat, CardCode(def, hOnAdd));
  InvalidatePrepared();  // its hooks may contribute prepared spells
}

void GrantFeature(Card *def)
{
  GrantFeatureVersion(def, 0);
}

// removes the first instance of the def — with versioned instances the
// caller picks by version when it matters (nothing does yet)
void RevokeFeature(Card *def)
{
  for (u32 i = 0; i < VecCount(granted); i++) {
    Feature *feat = granted[i];
    if (feat->def != def) continue;

    RunFeatureCode(feat, CardCode(def, hOnRemove));
    // a feature revoked mid-effect takes its dependents with it (The Third
    // Eye's granted sense), matching the effect-source cascade
    RemoveEffectsBySource(feat->version ? feat->def->id ^ feat->version
                                        : feat->def->id);
    UnregisterAllOwned(feat);
    UnobserveFeature(feat);
    if (feat->view) DestroyView(feat->view);
    FreeVec(feat->state);  // state goes with the instance; a regrant starts fresh
    Free(feat);
    VecDelete(granted, i);
    InvalidatePrepared();
    return;
  }
}

// rebuild a granted instance from a save (see save.c): saved version and
// state, hooks by scope, no onadd re-run (its deltas are in the restored
// adjustments).
void RestoreFeature(Card *def, u32 version, i32 *state, u32 stateLen)
{
  Feature *feat = Alloc(sizeof(Feature));
  feat->def = def;
  feat->version = version;
  feat->view = nil;
  feat->state = 0;
  for (u32 i = 0; i < def->numSlots; i++) {
    VecPush(feat->state, i < stateLen ? state[i] : def->slots[i].value);
  }
  VecPush(granted, feat);
  if (FeatViewDef(def)) BuildFeatureView(feat);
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

// the correction affordance — onedit; [A] dispatches between use and edit
void EditFeature(Feature *feat)
{
  RunFeatureCode(feat, CardCode(feat->def, hOnEdit));
}

bool FeatureHasUse(Card *def)  { return CardCode(def, hOnUse) != nil; }
bool FeatureHasEdit(Card *def) { return CardCode(def, hOnEdit) != nil; }

// the entity's named slot when it's a granted feature, nil otherwise —
// one link of ^State's resolution chain
i32 *FeatureStateSlot(void *entity, u32 nameHash)
{
  for (u32 i = 0; i < VecCount(granted); i++) {
    if (granted[i] != entity) continue;
    Feature *feat = granted[i];
    for (u32 n = 0; n < feat->def->numSlots; n++) {
      if (feat->def->slots[n].name == nameHash) return &feat->state[n];
    }
    Assert(false);  // the entity is a feature but the slot doesn't exist
  }
  return nil;
}

// the seeded grant set, in page order (until level-up and card scanning
// build a character's real features) — every def is in the ROM card set.
// A versioned entry seeds one instance of a repeatable def: the two Magic
// Initiates are (def, Hash(class)) instances of one definition.
static struct { char *name; char *version; } seedGrants[] = {
  {"Heroic Inspiration", nil}, {"Wizard Subclass", nil}, {"Portent", nil},
  {"Spellcasting", nil}, {"Ritual Adept", nil}, {"Arcane Recovery", nil},
  {"Memorize Spell", nil}, {"Expert Divination", nil}, {"Scholar", nil},
  {"Magic Initiate", "Wizard"}, {"Magic Initiate", "Cleric"},
  {"L1 Spells", nil}, {"L2 Spells", nil}, {"L3 Spells", nil},
};

void InitFeatures(void)
{
  hViewdef = HashStr("viewdef");
  hOnUse = HashStr("onuse");
  hOnEdit = HashStr("onedit");
  hOnAdd = HashStr("onadd");
  hOnRemove = HashStr("onremove");

  if (HasSave()) return;  // a saved game restores the granted set
  for (u32 i = 0; i < ArrayCount(seedGrants); i++) {
    Card *def = FindCard('F', HashStr(seedGrants[i].name));
    Assert(def);
    char *ver = seedGrants[i].version;
    GrantFeatureVersion(def, ver ? HashStr(ver) : 0);
  }
}
