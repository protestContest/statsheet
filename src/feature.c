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
  nil,
};

void InitFeatures(void)
{
  DefineFeature(&heroicInsp);
  GrantFeature(&heroicInsp);
  DefineFeature(&portent);
  GrantFeature(&portent);
}
