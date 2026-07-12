#include "feature.h"
#include "kit.h"
#include "calc.h"
#include "hooks.h"
#include "spells.h"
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
  ScanSymbols((u8*)feat->viewDef, ObserveDep, feat);
}

void UnobserveFeature(Feature *feat)
{
  ScanSymbols((u8*)feat->viewDef, UnobserveDep, feat);
}

static void BuildFeatureView(Feature *feat)
{
  feat->view = (View*)BuildWidgetRow(feat->viewDef);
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
  InvalidatePrepared();  // its hooks may contribute prepared spells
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
  InvalidatePrepared();
}

Feature **GrantedFeatures(void)
{
  return granted;
}

u32 NumFeatureDefs(void)
{
  return VecCount(defined);
}

Feature *GetFeatureDefAt(u32 n)
{
  Assert(n < VecCount(defined));
  return defined[n];
}

bool FeatureGranted(Feature *feat)
{
  for (u32 i = 0; i < VecCount(granted); i++) {
    if (granted[i] == feat) return true;
  }
  return false;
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
  // spending a foretold roll on another creature's turn: inline selection
  // over the row's Spent widgets, [A] toggling the used flag
  "{\"Portent1Used\" \"Portent2Used\"} ^ToggleFlags",
  ArrayCount(portentHooks),
  portentHooks,
  ArrayCount(portentStats),
  portentStats,
  nil,
};

/*
Spellcasting: owns the prepared list and the casting flow. Activation is a
menu of Cast Spell (the picker; spell first, then the offer) and Prepare
Spell (the prepare picker). It answers "preparedspells" with the user-edited
list, offers every castable slot level on "castoffers" (one action quote
serves all the offers; the offer's data is the slot level), and restores
every slot on "longrest". Slots stay in Stats.txt as core sheet values.
*/
static HookDef spellcastingHooks[] = {
  {"preparedspells", "^PreparedList"},
  {"castoffers", "[^ExpendCast] ^SlotOffers"},
  // casting a Concentration spell begins concentrating on it (the
  // Concentration row is its tracking); any other ongoing spell gets its
  // effect row. Part of the rules of casting, so Spellcasting owns both.
  {"spellcast", "_ : ^SpellAttrs 4 & 0 > [^Concentrate] ? ^AddSpellEffect"},
  {"longrest",
      "0 \"L1SlotsUsed\" ^Set 0 \"L2SlotsUsed\" ^Set 0 \"L3SlotsUsed\" ^Set"
      " 0 \"L4SlotsUsed\" ^Set 0 \"L5SlotsUsed\" ^Set 0 \"L6SlotsUsed\" ^Set"
      " 0 \"L7SlotsUsed\" ^Set 0 \"L8SlotsUsed\" ^Set 0 \"L9SlotsUsed\" ^Set"},
};

static Feature spellcasting = {
  "Spellcasting",
  "Cast or prepare a spell",
  "\"Spellcasting\" ^Label",
  "{\"Cast Spell\" \"Prepare Spell\"} ^Menu"
  " : 0 = [_ ^CastSpell] ? 1 = [^PrepareSpell] ?",
  ArrayCount(spellcastingHooks), spellcastingHooks,
  0, nil,
  nil,
};

/*
Ritual Adept: offers "Ritual" on "castoffers" for any KNOWN spell with the
Ritual attribute, prepared or not ("if that spell has the Ritual tag and
the spell is in your spellbook"). The cast expends nothing — the action
casts with slot level 0.
*/
static HookDef ritualHooks[] = {
  {"castoffers",
      ": ^SpellKnown \\ : ^SpellAttrs 8 & 0 > ; &"
      " [_ {[_ 0 ^ExpendCast] \"Ritual\" 0}] ?"
      " _ {}"},
};

static Feature ritualAdept = {
  "Ritual Adept",
  "Cast any ritual in the book without a slot",
  "\"Ritual Adept\" ^Label",
  nil,
  ArrayCount(ritualHooks), ritualHooks,
  0, nil,
  nil,
};

/*
Arcane Recovery: once per long rest, on a short rest recover expended slots
with a combined level up to half the wizard level rounded up, none above
level 5. Offered on "shortrest" while unused; the action runs the slot-
recovery dialog (rows of label/total/used/cost, cost = the slot's level)
and applies the counts it returns when confirmed.
*/
static StatDef arcaneRecStats[] = {
  {"ArcaneRecoveryUsed", 0},
};

static HookDef arcaneRecHooks[] = {
  {"shortrest",
      "1 ArcaneRecoveryUsed -"
      " [[{\"L1\" L1Slots L1SlotsUsed 1 \"L2\" L2Slots L2SlotsUsed 2"
      " \"L3\" L3Slots L3SlotsUsed 3 \"L4\" L4Slots L4SlotsUsed 4"
      " \"L5\" L5Slots L5SlotsUsed 5}"
      " Level 1 + 2 / 0 ^PickSlots"
      " [: 0 @ \"L1SlotsUsed\" ^Set : 1 @ \"L2SlotsUsed\" ^Set"
      " : 2 @ \"L3SlotsUsed\" ^Set : 3 @ \"L4SlotsUsed\" ^Set"
      " 4 @ \"L5SlotsUsed\" ^Set 1 \"ArcaneRecoveryUsed\" ^Set] ?"
      " _] \"Arcane Recovery\"] ? 0"},
  {"longrest", "0 \"ArcaneRecoveryUsed\" ^Set"},
};

static Feature arcaneRecovery = {
  "Arcane Recovery",
  "Recover spell slots on a short rest",
  "\"Arcane Recovery\" ^Label ^Spacing [1 ArcaneRecoveryUsed -] ^Check",
  nil,
  ArrayCount(arcaneRecHooks), arcaneRecHooks,
  ArrayCount(arcaneRecStats), arcaneRecStats,
  nil,
};

/*
Memorize Spell: on a short rest, replace one prepared level 1+ spell with
another from the book. Always offered — the once-per-rest shape is the
offer itself; the action is the prepare picker in single-swap mode.
*/
static HookDef memorizeHooks[] = {
  {"shortrest", "[^SwapSpell] \"Memorize Spell\""},
};

static Feature memorizeSpell = {
  "Memorize Spell",
  "Swap one prepared spell on a short rest",
  "\"Memorize Spell\" ^Label",
  nil,
  ArrayCount(memorizeHooks), memorizeHooks,
  0, nil,
  nil,
};

/*
Expert Divination: casting a Divination spell with a level 2+ slot regains
one expended slot below the cast's level and no higher than 5. Not rest-
limited — it fires on every qualifying cast. The cap (cast level - 1) is
parked in a context variable so the row expressions can reference it
(quotes don't capture their environment); ineligible levels get a zero
total, which hides them from the recovery dialog.
*/
static HookDef expertDivHooks[] = {
  {"spellcast",
      "\\ ^SpellSchool \"Divination\" = \\ : 1 > ; &"
      " [1 - \"EDCap\" ^Let"
      " {\"L1\" L1Slots EDCap 0 > * L1SlotsUsed 1"
      " \"L2\" L2Slots EDCap 1 > * L2SlotsUsed 1"
      " \"L3\" L3Slots EDCap 2 > * L3SlotsUsed 1"
      " \"L4\" L4Slots EDCap 3 > * L4SlotsUsed 1"
      " \"L5\" L5Slots EDCap 4 > * L5SlotsUsed 1}"
      " 1 \"Expert Divination: regain one slot\" ^Format ^PickSlots"
      " [: 0 @ \"L1SlotsUsed\" ^Set : 1 @ \"L2SlotsUsed\" ^Set"
      " : 2 @ \"L3SlotsUsed\" ^Set : 3 @ \"L4SlotsUsed\" ^Set"
      " 4 @ \"L5SlotsUsed\" ^Set] ?"
      " _] ? _"},
};

static Feature expertDivination = {
  "Expert Divination",
  "Regain a slot casting Divination level 2+",
  "\"Expert Divination\" ^Label",
  nil,
  ArrayCount(expertDivHooks), expertDivHooks,
  0, nil,
  nil,
};

/*
Scholar: Expertise in one chosen skill. The skill formulas apply PB per
their Prof/Exp flag stats (Stats.txt); activation picks the skill, clears
every Scholar-eligible expertise flag, and sets the chosen one — clearing
all six avoids conditionally referencing the previous claim. The claim stat
records the choice.
*/
static StatDef scholarStats[] = {
  {"ScholarSkill", 0},
};

static Feature scholar = {
  "Scholar",
  "Expertise in a chosen skill",
  "\"Scholar\" ^Label",
  "{\"Arcana\" \"History\" \"Investigation\""
  " \"Medicine\" \"Nature\" \"Religion\"} ^Menu"
  " : 0 < [_] ?"
  " 0 \"ArcanaExp\" ^Set 0 \"HistoryExp\" ^Set 0 \"InvestigationExp\" ^Set"
  " 0 \"MedicineExp\" ^Set 0 \"NatureExp\" ^Set 0 \"ReligionExp\" ^Set"
  " {\"ArcanaExp\" \"HistoryExp\" \"InvestigationExp\""
  " \"MedicineExp\" \"NatureExp\" \"ReligionExp\"} \\ @"
  " : \"ScholarSkill\" ^Set 1 \\ ^Set",
  0, nil,
  ArrayCount(scholarStats), scholarStats,
  nil,
};

/*
Magic Initiate (one feature per spell list — the feat is repeatable): two
cantrips and a level-1 spell, claimed in owned stats and answered to
"preparedspells", so they're always prepared without counting against the
maximums. The level-1 spell gets one free cast per long rest. Claims start
empty; activation picks a claim slot, then a spell from the book.
*/
static StatDef miWizStats[] = {
  {"MIWizCantrip1", 0},
  {"MIWizCantrip2", 0},
  {"MIWizSpell", 0},
  {"MIWizUsed", 0},
};

static HookDef miWizHooks[] = {
  {"preparedspells", "{MIWizCantrip1 MIWizCantrip2 MIWizSpell}"},
  {"castoffers",
      ": MIWizSpell = 1 MIWizUsed - &"
      " [_ {[_ 1 \"MIWizUsed\" ^Set 0 ^ExpendCast] \"Magic Initiate\" 0}] ?"
      " _ {}"},
  {"longrest", "0 \"MIWizUsed\" ^Set"},
};

static Feature magicInitWiz = {
  "Magic Initiate (Wizard)",
  "Two cantrips and a spell with one free cast",
  "\"Magic Initiate (Wiz)\" ^Label ^Spacing [1 MIWizUsed -] ^Check",
  "{\"Cantrip 1\" \"Cantrip 2\" \"Spell\"} ^Menu"
  " : 0 < [_] ?"
  " {\"MIWizCantrip1\" \"MIWizCantrip2\" \"MIWizSpell\"} \\ @"
  " ^PickSpell : 0 = [_ _] ? \\ ^Set",
  ArrayCount(miWizHooks), miWizHooks,
  ArrayCount(miWizStats), miWizStats,
  nil,
};

static StatDef miClrStats[] = {
  {"MIClrCantrip1", 0},
  {"MIClrCantrip2", 0},
  {"MIClrSpell", 0},
  {"MIClrUsed", 0},
};

static HookDef miClrHooks[] = {
  {"preparedspells", "{MIClrCantrip1 MIClrCantrip2 MIClrSpell}"},
  {"castoffers",
      ": MIClrSpell = 1 MIClrUsed - &"
      " [_ {[_ 1 \"MIClrUsed\" ^Set 0 ^ExpendCast] \"Magic Initiate\" 0}] ?"
      " _ {}"},
  {"longrest", "0 \"MIClrUsed\" ^Set"},
};

static Feature magicInitClr = {
  "Magic Initiate (Cleric)",
  "Two cantrips and a spell with one free cast",
  "\"Magic Initiate (Clr)\" ^Label ^Spacing [1 MIClrUsed -] ^Check",
  "{\"Cantrip 1\" \"Cantrip 2\" \"Spell\"} ^Menu"
  " : 0 < [_] ?"
  " {\"MIClrCantrip1\" \"MIClrCantrip2\" \"MIClrSpell\"} \\ @"
  " ^PickSpell : 0 = [_ _] ? \\ ^Set",
  ArrayCount(miClrHooks), miClrHooks,
  ArrayCount(miClrStats), miClrStats,
  nil,
};

/*
The per-level features are display and upcast shortcuts only — slot
lifecycle belongs to Spellcasting. Activation runs the picker pinned to the
level: cast a prepared spell of that level or lower with that level's slot.
*/
static Feature spellsL1 = {
  "L1 Spells",
  "Cast a prepared spell with a level 1 slot",
  "\"L1 Spells\" ^Label ^Spacing [L1Slots L1SlotsUsed] ^Charges",
  "1 ^CastLevel",
  0, nil,
  0, nil,
  nil,
};

static Feature spellsL2 = {
  "L2 Spells",
  "Cast a prepared spell with a level 2 slot",
  "\"L2 Spells\" ^Label ^Spacing [L2Slots L2SlotsUsed] ^Charges",
  "2 ^CastLevel",
  0, nil,
  0, nil,
  nil,
};

static Feature spellsL3 = {
  "L3 Spells",
  "Cast a prepared spell with a level 3 slot",
  "\"L3 Spells\" ^Label ^Spacing [L3Slots L3SlotsUsed] ^Charges",
  "3 ^CastLevel",
  0, nil,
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
  DefineFeature(&ritualAdept);
  GrantFeature(&ritualAdept);
  DefineFeature(&arcaneRecovery);
  GrantFeature(&arcaneRecovery);
  DefineFeature(&memorizeSpell);
  GrantFeature(&memorizeSpell);
  DefineFeature(&expertDivination);
  GrantFeature(&expertDivination);
  DefineFeature(&scholar);
  GrantFeature(&scholar);
  DefineFeature(&magicInitWiz);
  GrantFeature(&magicInitWiz);
  DefineFeature(&magicInitClr);
  GrantFeature(&magicInitClr);
  DefineFeature(&spellsL1);
  GrantFeature(&spellsL1);
  DefineFeature(&spellsL2);
  GrantFeature(&spellsL2);
  DefineFeature(&spellsL3);
  GrantFeature(&spellsL3);
}
