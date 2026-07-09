#include "feature.h"
#include "kit.h"
#include "calc.h"
#include "hooks.h"
#include "stats.h"
#include "views.h"

static Feature **defined = 0;  // vec of definitions
static Feature **granted = 0;  // vec, in grant order

/*
A feature's row observes every stat its view expression references, found by
scanning the expression for symbols, and invalidates itself when one changes
— so its widgets stay current no matter what changed the stat. The features
page drives observation (rows are observed while it's shown); revocation
also unobserves as a safety, which no-ops when the page wasn't showing.
*/
static void FeatureStatChanged(void *ctx)
{
  Feature *feat = (Feature*)ctx;
  if (!feat->view) return;
  Rect *r = &feat->view->bounds;
  if (r->right <= r->left || r->bottom <= r->top) return;  // not laid out yet
  InvalRect(r);
}

static void ObserveDep(u32 id, void *ctx) { ObserveStat(id, FeatureStatChanged, ctx); }
static void UnobserveDep(u32 id, void *ctx) { UnobserveStat(id, ctx); }

void ObserveFeature(Feature *feat)
{
  ScanSymbols((u8*)feat->viewDef, ObserveDep, feat);
}

void UnobserveFeature(Feature *feat)
{
  ScanSymbols((u8*)feat->viewDef, UnobserveDep, feat);
}

// Runs the feature's view expression: widget traps build views and leave
// them on the stack, and they become the children of the feature's row.
static void BuildFeatureView(Feature *feat)
{
  CalcState state;
  InitCalcState(&state);
  state.pc = (u8*)feat->viewDef;
  Eval(&state);

  HStack *row = NewHStack(0);
  for (u32 i = 0; i < state.top; i++) {
    HStackAdd(row, (View*)state.stack[i]);
  }
  state.top = 0;
  FreeContext(&state);

  feat->view = (View*)row;
}

void DefineFeature(Feature *feat)
{
  VecPush(defined, feat);
}

void GrantFeature(Feature *feat)
{
  for (u32 i = 0; i < VecCount(granted); i++) {
    if (granted[i] == feat) return;
  }

  for (u32 i = 0; i < feat->numStats; i++) {
    DefineStat(feat->stats[i].name, feat->stats[i].value);
  }
  if (!feat->view) BuildFeatureView(feat);
  for (u32 i = 0; i < feat->numHooks; i++) {
    RegisterHook(feat->hooks[i].name, feat->hooks[i].action);
  }
  VecPush(granted, feat);
}

void RevokeFeature(Feature *feat)
{
  for (u32 i = 0; i < VecCount(granted); i++) {
    if (granted[i] == feat) {
      VecDelete(granted, i);
      break;
    }
  }

  for (u32 i = 0; i < feat->numHooks; i++) {
    UnregisterHook(feat->hooks[i].name, feat->hooks[i].action);
  }
  UnobserveFeature(feat);
  if (feat->view) {
    DestroyView(feat->view);
    feat->view = nil;
  }
  // owned stats go with the feature; a regrant starts fresh
  for (u32 i = 0; i < feat->numStats; i++) {
    RemoveStat(feat->stats[i].name);
  }
}

Feature **GrantedFeatures(void)
{
  return granted;
}

void ActivateFeature(Feature *feat)
{
  if (!feat->onActivate) return;

  CalcState state;
  InitCalcState(&state);
  state.pc = (u8*)feat->onActivate;
  Eval(&state);
  Assert(state.top == 0);
  FreeContext(&state);
}

// ROM-defined features ---------------------------------------------------

/*
Heroic Inspiration: a toggle the DM grants; activating flips it. Its postroll
callback offers "Use Inspiration" while the toggle is set; the action picks a
die, zeroes its slot, expends the toggle, and rerolls.
*/
static StatDef inspStats[] = {
  {"Inspiration", 0},
};

static HookDef inspHooks[] = {
  {"postroll",
      "_ _ Inspiration"
      " [[: ^PickDie : 0 < [_ _ _] ?"
      " \\ : ; 0 ! 0 \"Inspiration\" ^Set ^DismissModal ^Reroll]"
      " \"Use Inspiration\"] ? 0"},
};

static Feature heroicInsp = {
  "Heroic Inspiration",
  "Reroll any one die, expending this",
  "\"Heroic Inspiration\" ^Label ^Spacing [Inspiration] ^Check",
  "1 Inspiration - \"Inspiration\" ^Set",
  ArrayCount(inspHooks),
  inspHooks,
  ArrayCount(inspStats),
  inspStats,
  nil,
};

/*
Portent: two foretold d20s, rolled fresh on a long rest. On any D20 Test with
a die unused, preroll offers "Use Portent": the action forces an effective-
normal roll (^SetAdv ^SetDisadv), writes the first unused foretold value into
the test die's slot, marks it used, and rerolls — the nonzero slot survives
the roll step, and group modifiers still apply. Activation expends the first
unused die (foretelling for another player).
*/
static StatDef portentStats[] = {
  {"Portent1", 0},
  {"Portent2", 0},
  {"Portent1Used", 0},
  {"Portent2Used", 0},
};

static HookDef portentHooks[] = {
  {"preroll",
      "_ 0 @ 71 & 0 >"
      " Portent1 1 Portent1Used - * Portent2 1 Portent2Used - * + 0 > &"
      " [[{Portent1 1 Portent1Used - * Portent2 1 Portent2Used - *} ^PickDie"
      " : 0 < [_ _ _] ?"
      " : 0 = [_ ^SetAdv ^SetDisadv : 0 Portent1 !"
      " 1 \"Portent1Used\" ^Set ^DismissModal ^Reroll] ?"
      " _ ^SetAdv ^SetDisadv : 0 Portent2 !"
      " 1 \"Portent2Used\" ^Set ^DismissModal ^Reroll]"
      " \"Use Portent\"] ? 0"},
  {"longrest",
      "20 ^Rand \"Portent1\" ^Set 20 ^Rand \"Portent2\" ^Set"
      " 0 \"Portent1Used\" ^Set 0 \"Portent2Used\" ^Set"},
};

static Feature portent = {
  "Portent",
  "Replace a D20 Test with a foretold roll",
  "\"Portent\" ^Label ^Spacing"
  " [Portent1 Portent1Used] ^Spent [Portent2 Portent2Used] ^Spent",
  nil,
  ArrayCount(portentHooks),
  portentHooks,
  ArrayCount(portentStats),
  portentStats,
  nil,
};

/*
Spellcasting: the main casting flow — activation runs the spell picker
(spell first, then the slot). The per-level features are the upcast
shortcuts: activation casts a prepared spell of that level or lower using
that level's slot, and each clears its own pool on a long rest. Slots stay
in Stats.txt as core sheet values.
*/
static Feature spellcasting = {
  "Spellcasting",
  "Cast a prepared spell",
  "\"Spellcasting\" ^Label",
  "^CastSpell",
  0, nil,
  0, nil,
  nil,
};

static HookDef spellsL1Hooks[] = {{"longrest", "0 \"L1SlotsUsed\" ^Set"}};
static HookDef spellsL2Hooks[] = {{"longrest", "0 \"L2SlotsUsed\" ^Set"}};
static HookDef spellsL3Hooks[] = {{"longrest", "0 \"L3SlotsUsed\" ^Set"}};

static Feature spellsL1 = {
  "L1 Spells",
  "Cast a prepared spell with a level 1 slot",
  "\"L1 Spells\" ^Label ^Spacing [L1Slots L1SlotsUsed] ^Charges",
  "1 ^CastLevel",
  ArrayCount(spellsL1Hooks), spellsL1Hooks,
  0, nil,
  nil,
};

static Feature spellsL2 = {
  "L2 Spells",
  "Cast a prepared spell with a level 2 slot",
  "\"L2 Spells\" ^Label ^Spacing [L2Slots L2SlotsUsed] ^Charges",
  "2 ^CastLevel",
  ArrayCount(spellsL2Hooks), spellsL2Hooks,
  0, nil,
  nil,
};

static Feature spellsL3 = {
  "L3 Spells",
  "Cast a prepared spell with a level 3 slot",
  "\"L3 Spells\" ^Label ^Spacing [L3Slots L3SlotsUsed] ^Charges",
  "3 ^CastLevel",
  ArrayCount(spellsL3Hooks), spellsL3Hooks,
  0, nil,
  nil,
};

void InitFeatures(void)
{
  DefineFeature(&heroicInsp);
  GrantFeature(&heroicInsp);
  DefineFeature(&portent);
  GrantFeature(&portent);
  DefineFeature(&spellcasting);
  GrantFeature(&spellcasting);
  DefineFeature(&spellsL1);
  GrantFeature(&spellsL1);
  DefineFeature(&spellsL2);
  GrantFeature(&spellsL2);
  DefineFeature(&spellsL3);
  GrantFeature(&spellsL3);
}
