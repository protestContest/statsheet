#include "feature.h"
#include "kit.h"
#include "calc.h"
#include "hooks.h"
#include "spells.h"
#include "stats.h"
#include "save.h"
#include "views.h"

static FeatureDef **defined = 0;  // vec of definitions
static Feature **granted = 0;     // vec of instance pointers, in grant order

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
  ScanSymbols((u8*)feat->def->viewDef, ObserveDep, feat);
}

void UnobserveFeature(Feature *feat)
{
  ScanSymbols((u8*)feat->def->viewDef, UnobserveDep, feat);
}

static void BuildFeatureView(Feature *feat)
{
  void *prev = SetCurrentEntity(feat);  // bindings may read state at build
  feat->view = (View*)BuildWidgetRow(feat->def->viewDef);
  SetCurrentEntity(prev);
}

void DefineFeature(FeatureDef *def)
{
  VecPush(defined, def);
}

// grant creates a fresh instance; features are singletons for now (version 0),
// so a def already granted is a no-op
void GrantFeature(FeatureDef *def)
{
  for (u32 i = 0; i < VecCount(granted); i++) {
    if (granted[i]->def == def) return;
  }

  Feature *feat = Alloc(sizeof(Feature));
  feat->def = def;
  feat->version = 0;
  feat->view = nil;
  feat->state = 0;
  for (u32 i = 0; i < def->numState; i++) {
    VecPush(feat->state, def->stateDefs[i].value);
  }
  // in the granted list first: state resolution and the view build both
  // treat membership as existence
  VecPush(granted, feat);
  if (def->viewDef) BuildFeatureView(feat);
  RegisterScopeHooks(def->hooks, def->numHooks, SCOPE_ASSIGNED, feat);
  InvalidatePrepared();  // its hooks may contribute prepared spells
}

void RevokeFeature(FeatureDef *def)
{
  for (u32 i = 0; i < VecCount(granted); i++) {
    Feature *feat = granted[i];
    if (feat->def != def) continue;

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

// find a definition by name hash — the save's restore looks defs up this way
FeatureDef *FindFeatureDef(u32 nameHash)
{
  for (u32 i = 0; i < VecCount(defined); i++) {
    if (HashStr(defined[i]->name) == nameHash) return defined[i];
  }
  return nil;
}

// rebuild a granted instance from a save (see save.c): saved version and
// state, hooks by scope, no lifecycle re-run. Features have no onadd, so a
// restore differs from a grant only in using the saved state/version.
void RestoreFeature(FeatureDef *def, u32 version, i32 *state, u32 stateLen)
{
  Feature *feat = Alloc(sizeof(Feature));
  feat->def = def;
  feat->version = version;
  feat->view = nil;
  feat->state = 0;
  for (u32 i = 0; i < def->numState; i++) {
    VecPush(feat->state, i < stateLen ? state[i] : def->stateDefs[i].value);
  }
  VecPush(granted, feat);
  if (def->viewDef) BuildFeatureView(feat);
  RegisterScopeHooks(def->hooks, def->numHooks, SCOPE_ASSIGNED, feat);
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

FeatureDef *GetFeatureDefAt(u32 n)
{
  Assert(n < VecCount(defined));
  return defined[n];
}

bool FeatureGranted(FeatureDef *def)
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
  if (!feat->def->onUse) return;

  void *prev = SetCurrentEntity(feat);
  CalcState state;
  InitCalcState(&state);
  state.pc = (u8*)feat->def->onUse;
  Eval(&state);
  Assert(state.top == 0);
  FreeContext(&state);
  SetCurrentEntity(prev);
}

// the entity's named slot when it's a granted feature, nil otherwise —
// one link of ^State's resolution chain
i32 *FeatureStateSlot(void *entity, u32 nameHash)
{
  for (u32 i = 0; i < VecCount(granted); i++) {
    if (granted[i] != entity) continue;
    Feature *feat = granted[i];
    for (u32 n = 0; n < feat->def->numState; n++) {
      if (HashStr(feat->def->stateDefs[n].name) == nameHash) return &feat->state[n];
    }
    Assert(false);  // the entity is a feature but the slot doesn't exist
  }
  return nil;
}

// ROM-defined features ---------------------------------------------------

/*
Heroic Inspiration: a toggle the DM grants; activating flips it. Its postroll
callback offers "Use Inspiration" while the toggle is set; the action picks a
die, zeroes its slot, expends the toggle, and rerolls.
*/
static StatDef inspState[] = {
  {"Inspiration", 0},
};

static HookDef inspHooks[] = {
  {"postroll",
      "_ _ \"Inspiration\" ^State"
      " [[: ^PickDie : 0 < [_ _ _] ?"
      " \\ : ; 0 ! 0 \"Inspiration\" ^SetState ^DismissModal ^Reroll]"
      " \"Use Inspiration\"] ? 0", SCOPE_ASSIGNED},
};

static FeatureDef heroicInsp = {
  "Heroic Inspiration",
  "Reroll any one die, expending this",
  "\"Heroic Inspiration\" ^Label ^Spacing [\"Inspiration\" ^State] ^Check",
  "1 \"Inspiration\" ^State - \"Inspiration\" ^SetState",
  ArrayCount(inspHooks),
  inspHooks,
  ArrayCount(inspState),
  inspState,
  0, nil,
};

/*
Portent: two foretold d20s, rolled fresh on a long rest. On any D20 Test with
a die unused, preroll offers "Use Portent": the action forces an effective-
normal roll (^SetAdv ^SetDisadv), writes the first unused foretold value into
the test die's slot, marks it used, and rerolls — the nonzero slot survives
the roll step, and group modifiers still apply. Activation expends the first
unused die (foretelling for another player).
*/
static StatDef portentState[] = {
  {"Portent1", 0},
  {"Portent2", 0},
  {"Portent1Used", 0},
  {"Portent2Used", 0},
};

static HookDef portentHooks[] = {
  {"preroll",
      "_ 0 @ 71 & 0 >"
      " \"Portent1\" ^State 1 \"Portent1Used\" ^State - *"
      " \"Portent2\" ^State 1 \"Portent2Used\" ^State - * + 0 > &"
      " [[{\"Portent1\" ^State 1 \"Portent1Used\" ^State - *"
      " \"Portent2\" ^State 1 \"Portent2Used\" ^State - *} ^PickDie"
      " : 0 < [_ _ _] ?"
      " : 0 = [_ ^SetAdv ^SetDisadv : 0 \"Portent1\" ^State !"
      " 1 \"Portent1Used\" ^SetState ^DismissModal ^Reroll] ?"
      " _ ^SetAdv ^SetDisadv : 0 \"Portent2\" ^State !"
      " 1 \"Portent2Used\" ^SetState ^DismissModal ^Reroll]"
      " \"Use Portent\"] ? 0", SCOPE_ASSIGNED},
  {"longrest",
      "20 ^Rand \"Portent1\" ^SetState 20 ^Rand \"Portent2\" ^SetState"
      " 0 \"Portent1Used\" ^SetState 0 \"Portent2Used\" ^SetState", SCOPE_ASSIGNED},
};

static FeatureDef portent = {
  "Portent",
  "Replace a D20 Test with a foretold roll",
  "\"Portent\" ^Label ^Spacing"
  " [\"Portent1\" ^State \"Portent1Used\" ^State] ^Spent"
  " [\"Portent2\" ^State \"Portent2Used\" ^State] ^Spent",
  // spending a foretold roll on another creature's turn: inline selection
  // over the row's Spent widgets, [A] toggling the used state slot
  "{\"Portent1Used\" \"Portent2Used\"} ^ToggleFlags",
  ArrayCount(portentHooks),
  portentHooks,
  ArrayCount(portentState),
  portentState,
  2, nil,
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
  {"preparedspells", "^PreparedList", SCOPE_ASSIGNED},
  {"castoffers", "[^ExpendCast] ^SlotOffers", SCOPE_ASSIGNED},
  // the C attribute begins concentrating on the spell; the E attribute
  // leaves its ongoing row (^AddSpellEffect: a matching def, else the
  // generic reminder). A spell with both gets the pair the removal
  // chokepoint keeps in sync (see effect.c). Each test is its own called
  // quote so a fired guard aborts only that test, not the whole hook.
  {"spellcast",
      "_ \"ScSp\" ^Let ScSp ^SpellAttrs \"ScAt\" ^Let"
      " [ScAt 4 & 0 > [ScSp ^Concentrate] ?] ."
      " [ScAt 16 & 0 > [ScSp ^AddSpellEffect] ?] .", SCOPE_ASSIGNED},
  {"longrest",
      "0 \"L1SlotsUsed\" ^Set 0 \"L2SlotsUsed\" ^Set 0 \"L3SlotsUsed\" ^Set"
      " 0 \"L4SlotsUsed\" ^Set 0 \"L5SlotsUsed\" ^Set 0 \"L6SlotsUsed\" ^Set"
      " 0 \"L7SlotsUsed\" ^Set 0 \"L8SlotsUsed\" ^Set 0 \"L9SlotsUsed\" ^Set", SCOPE_ASSIGNED},
};

static FeatureDef spellcasting = {
  "Spellcasting",
  "Cast or prepare a spell",
  "\"Spellcasting\" ^Label",
  "{\"Cast Spell\" \"Prepare Spell\"} ^Menu"
  " : 0 = [_ ^CastSpell] ? 1 = [^PrepareSpell] ?",
  ArrayCount(spellcastingHooks), spellcastingHooks,
  0, nil,
  1, nil,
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
      " _ {}", SCOPE_ASSIGNED},
};

static FeatureDef ritualAdept = {
  "Ritual Adept",
  "Cast any ritual in the book without a slot",
  "\"Ritual Adept\" ^Label",
  nil,
  ArrayCount(ritualHooks), ritualHooks,
  0, nil,
  0, nil,
};

/*
Arcane Recovery: once per long rest, on a short rest recover expended slots
with a combined level up to half the wizard level rounded up, none above
level 5. Offered on "shortrest" while unused; the action runs the slot-
recovery dialog (rows of label/total/used/cost, cost = the slot's level)
and applies the counts it returns when confirmed.
*/
static StatDef arcaneRecState[] = {
  {"ArcaneRecoveryUsed", 0},
};

static HookDef arcaneRecHooks[] = {
  {"shortrest",
      "1 \"ArcaneRecoveryUsed\" ^State -"
      " [[{\"L1\" L1Slots L1SlotsUsed 1 \"L2\" L2Slots L2SlotsUsed 2"
      " \"L3\" L3Slots L3SlotsUsed 3 \"L4\" L4Slots L4SlotsUsed 4"
      " \"L5\" L5Slots L5SlotsUsed 5}"
      " Level 1 + 2 / 0 ^PickSlots"
      " [: 0 @ \"L1SlotsUsed\" ^Set : 1 @ \"L2SlotsUsed\" ^Set"
      " : 2 @ \"L3SlotsUsed\" ^Set : 3 @ \"L4SlotsUsed\" ^Set"
      " 4 @ \"L5SlotsUsed\" ^Set 1 \"ArcaneRecoveryUsed\" ^SetState] ?"
      " _] \"Arcane Recovery\"] ? 0", SCOPE_ASSIGNED},
  {"longrest", "0 \"ArcaneRecoveryUsed\" ^SetState", SCOPE_ASSIGNED},
};

static FeatureDef arcaneRecovery = {
  "Arcane Recovery",
  "Recover spell slots on a short rest",
  "\"Arcane Recovery\" ^Label ^Spacing"
  " [1 \"ArcaneRecoveryUsed\" ^State -] ^Check",
  nil,
  ArrayCount(arcaneRecHooks), arcaneRecHooks,
  ArrayCount(arcaneRecState), arcaneRecState,
  1, nil,
};

/*
Memorize Spell: on a short rest, replace one prepared level 1+ spell with
another from the book. Always offered — the once-per-rest shape is the
offer itself; the action is the prepare picker in single-swap mode.
*/
static HookDef memorizeHooks[] = {
  {"shortrest", "[^SwapSpell] \"Memorize Spell\"", SCOPE_ASSIGNED},
};

static FeatureDef memorizeSpell = {
  "Memorize Spell",
  "Swap one prepared spell on a short rest",
  "\"Memorize Spell\" ^Label",
  nil,
  ArrayCount(memorizeHooks), memorizeHooks,
  0, nil,
  5, nil,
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
      " _] ? _", SCOPE_ASSIGNED},
};

static FeatureDef expertDivination = {
  "Expert Divination",
  "Regain a slot casting Divination level 2+",
  "\"Expert Divination\" ^Label",
  nil,
  ArrayCount(expertDivHooks), expertDivHooks,
  0, nil,
  6, nil,
};

/*
Scholar: Expertise in one chosen skill. The skill formulas apply PB per
their Prof/Exp flag stats (Stats.txt); activation picks the skill, clears
every Scholar-eligible expertise flag, and sets the chosen one — clearing
all six avoids conditionally referencing the previous claim. The claim stat
records the choice.
*/
static StatDef scholarState[] = {
  {"ScholarSkill", 0},
};

static FeatureDef scholar = {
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
  " : \"ScholarSkill\" ^SetState 1 \\ ^Set",
  0, nil,
  ArrayCount(scholarState), scholarState,
  0, nil,
};

/*
Magic Initiate (one feature per spell list — the feat is repeatable): two
cantrips and a level-1 spell, claimed in private state slots and answered
to "preparedspells", so they're always prepared without counting against
the maximums. The level-1 spell gets one free cast per long rest. Claims
start empty; activation picks a claim slot, then a spell from the book.
*/
static StatDef miWizState[] = {
  {"Cantrip1", 0},
  {"Cantrip2", 0},
  {"Spell", 0},
  {"Used", 0},
};

static HookDef miWizHooks[] = {
  {"preparedspells",
      "{\"Cantrip1\" ^State \"Cantrip2\" ^State \"Spell\" ^State}", SCOPE_ASSIGNED},
  {"castoffers",
      ": \"Spell\" ^State = 1 \"Used\" ^State - &"
      " [_ {[_ 1 \"Used\" ^SetState 0 ^ExpendCast] \"Magic Initiate\" 0}] ?"
      " _ {}", SCOPE_ASSIGNED},
  {"longrest", "0 \"Used\" ^SetState", SCOPE_ASSIGNED},
};

static FeatureDef magicInitWiz = {
  "Magic Initiate (Wizard)",
  "Two cantrips and a spell with one free cast",
  "\"Magic Initiate (Wiz)\" ^Label ^Spacing [1 \"Used\" ^State -] ^Check",
  "{\"Cantrip 1\" \"Cantrip 2\" \"Spell\"} ^Menu"
  " : 0 < [_] ?"
  " {\"Cantrip1\" \"Cantrip2\" \"Spell\"} \\ @"
  " ^PickSpell : 0 = [_ _] ? \\ ^SetState",
  ArrayCount(miWizHooks), miWizHooks,
  ArrayCount(miWizState), miWizState,
  0, nil,
};

// instance scoping is the point: both Magic Initiates use the same slot
// names, and each callback reads its own card's state — the global-name
// mangling (MIWizUsed/MIClrUsed) is gone
static HookDef miClrHooks[] = {
  {"preparedspells",
      "{\"Cantrip1\" ^State \"Cantrip2\" ^State \"Spell\" ^State}", SCOPE_ASSIGNED},
  {"castoffers",
      ": \"Spell\" ^State = 1 \"Used\" ^State - &"
      " [_ {[_ 1 \"Used\" ^SetState 0 ^ExpendCast] \"Magic Initiate\" 0}] ?"
      " _ {}", SCOPE_ASSIGNED},
  {"longrest", "0 \"Used\" ^SetState", SCOPE_ASSIGNED},
};

static FeatureDef magicInitClr = {
  "Magic Initiate (Cleric)",
  "Two cantrips and a spell with one free cast",
  "\"Magic Initiate (Clr)\" ^Label ^Spacing [1 \"Used\" ^State -] ^Check",
  "{\"Cantrip 1\" \"Cantrip 2\" \"Spell\"} ^Menu"
  " : 0 < [_] ?"
  " {\"Cantrip1\" \"Cantrip2\" \"Spell\"} \\ @"
  " ^PickSpell : 0 = [_ _] ? \\ ^SetState",
  ArrayCount(miClrHooks), miClrHooks,
  ArrayCount(miWizState), miWizState,
  0, nil,
};

/*
The per-level features are display and upcast shortcuts only — slot
lifecycle belongs to Spellcasting. Activation runs the picker pinned to the
level: cast a prepared spell of that level or lower with that level's slot.
*/
static FeatureDef spellsL1 = {
  "L1 Spells",
  "Cast a prepared spell with a level 1 slot",
  "\"L1 Spells\" ^Label ^Spacing [L1Slots L1SlotsUsed] ^Charges",
  "1 ^CastLevel",
  0, nil,
  0, nil,
  1, nil,
};

static FeatureDef spellsL2 = {
  "L2 Spells",
  "Cast a prepared spell with a level 2 slot",
  "\"L2 Spells\" ^Label ^Spacing [L2Slots L2SlotsUsed] ^Charges",
  "2 ^CastLevel",
  0, nil,
  0, nil,
  3, nil,
};

static FeatureDef spellsL3 = {
  "L3 Spells",
  "Cast a prepared spell with a level 3 slot",
  "\"L3 Spells\" ^Label ^Spacing [L3Slots L3SlotsUsed] ^Charges",
  "3 ^CastLevel",
  0, nil,
  0, nil,
  5, nil,
};

// the ROM feature set; the seeded grant list (until level-up and card scan
// build a character's real features) is this same list
static FeatureDef *romFeatures[] = {
  &heroicInsp, &portent, &spellcasting, &ritualAdept, &arcaneRecovery,
  &memorizeSpell, &expertDivination, &scholar, &magicInitWiz, &magicInitClr,
  &spellsL1, &spellsL2, &spellsL3,
};

void InitFeatures(void)
{
  for (u32 i = 0; i < ArrayCount(romFeatures); i++) DefineFeature(romFeatures[i]);
  if (HasSave()) return;  // a saved game restores the granted set
  for (u32 i = 0; i < ArrayCount(romFeatures); i++) GrantFeature(romFeatures[i]);
}
