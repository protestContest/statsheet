#include "effect.h"
#include "hooks.h"
#include "kit.h"
#include "spells.h"
#include "stats.h"
#include "views.h"

static EffectDef **defined = 0;  // vec of definitions
static Effect **active = 0;      // vec of instance pointers (stable
                                 // addresses: instances own hooks and state)
static u32 effectsVersion = 0;
static Effect *building = nil;   // instance under construction, for traps
static void (*changedFn)(void) = nil;

// The effects page observes existence changes the way stat rows observe
// values: adds and removes push a notification, so the page stays current
// even when the change happens under an open dialog (a mid-roll removal).
void ObserveEffects(void (*fn)(void))
{
  changedFn = fn;
}

static void NotifyEffects(void)
{
  effectsVersion++;
  if (changedFn) changedFn();
}

// state changed under a page or dialog: repaint rows bound to it
void NotifyEffectState(void)
{
  NotifyEffects();
}

void DefineEffect(EffectDef *def)
{
  VecPush(defined, def);
}

u32 NumEffectDefs(void)
{
  return VecCount(defined);
}

EffectDef *GetEffectDefAt(u32 n)
{
  Assert(n < VecCount(defined));
  return defined[n];
}

EffectDef *FindEffectDef(u32 nameHash)
{
  for (u32 i = 0; i < VecCount(defined); i++) {
    if (HashStr(defined[i]->name) == nameHash) return defined[i];
  }
  return nil;
}

u32 NumActiveEffects(void)
{
  return VecCount(active);
}

Effect *ActiveEffectAt(u32 n)
{
  Assert(n < VecCount(active));
  return active[n];
}

u32 EffectsVersion(void)
{
  return effectsVersion;
}

Effect *BuildingEffect(void)
{
  return building;
}

// lifecycle expressions run with the instance as the current entity
static void RunEffectCode(Effect *effect, char *code)
{
  if (!code) return;
  void *prev = SetCurrentEntity(effect);
  CalcState st;
  InitCalcState(&st);
  st.pc = (u8*)code;
  Eval(&st);
  Assert(st.top == 0);
  FreeContext(&st);
  SetCurrentEntity(prev);
}

// "Name (Version)" for versioned instances; the bare def name otherwise
static char *BuildLabel(EffectDef *def, u32 version)
{
  if (!version) return def->name;
  char *ver = GetString(version);
  char *label = Alloc(StrLen(def->name) + StrLen(ver) + 4);
  char *cur = label;
  for (char *p = def->name; *p; p++) *cur++ = *p;
  *cur++ = ' ';
  *cur++ = '(';
  for (char *p = ver; *p; p++) *cur++ = *p;
  *cur++ = ')';
  *cur = 0;
  return label;
}

static EffectDef concentration;

void RemoveEffectAt(u32 n)
{
  Assert(n < VecCount(active));
  Effect *effect = active[n];
  EffectDef *def = effect->def;
  u32 version = effect->version;

  RunEffectCode(effect, def->onRemove);
  for (u32 i = 0; i < def->numHooks; i++) {
    UnregisterOwnedHook(def->hooks[i].name, def->hooks[i].action, effect);
  }
  if (effect->view) DestroyView(effect->view);
  if (effect->label != def->name) Free(effect->label);
  FreeVec(effect->state);
  Free(effect);

  VecDelete(active, n);
  NotifyEffects();

  // every path that ends concentration funnels through here — the failed
  // save, a replacement cast, longrest, the effects page — and the version
  // spell's onunconcentrate then removes whatever effects its cast added
  if (def == &concentration && version) SpellUnconcentrated(version);
}

void RemoveEffectNamed(u32 nameHash)
{
  for (u32 i = VecCount(active); i > 0; i--) {
    if (HashStr(active[i-1]->def->name) == nameHash) RemoveEffectAt(i - 1);
  }
}

// replaces an existing (name, version) instance: re-adding is idempotent
// and starts fresh, like a feature regrant
void AddEffect(u32 nameHash, u32 version)
{
  EffectDef *def = FindEffectDef(nameHash);
  Assert(def);

  for (u32 i = 0; i < VecCount(active); i++) {
    if (active[i]->def == def && active[i]->version == version) {
      RemoveEffectAt(i);
      break;
    }
  }

  Effect *effect = Alloc(sizeof(Effect));
  effect->def = def;
  effect->version = version;
  effect->label = BuildLabel(def, version);
  effect->view = nil;
  effect->state = 0;
  for (u32 i = 0; i < def->numState; i++) {
    VecPush(effect->state, def->stateDefs[i].value);
  }
  // in the table first: state resolution treats membership as existence
  VecPush(active, effect);

  if (def->viewDef) {
    void *prev = SetCurrentEntity(effect);  // bindings may read state
    building = effect;
    effect->view = (View*)BuildWidgetRow(def->viewDef);
    building = nil;
    SetCurrentEntity(prev);
  }
  for (u32 i = 0; i < def->numHooks; i++) {
    RegisterOwnedHook(def->hooks[i].name, def->hooks[i].action, effect);
  }
  RunEffectCode(effect, def->onAdd);
  NotifyEffects();
}

// the entity when it's an active instance — one link of the kind chain
Effect *EffectForEntity(void *entity)
{
  for (u32 i = 0; i < VecCount(active); i++) {
    if (active[i] == (Effect*)entity) return active[i];
  }
  return nil;
}

// the entity's named slot when it's an active instance, nil otherwise —
// one link of ^State's resolution chain
i32 *EffectStateSlot(void *entity, u32 nameHash)
{
  for (u32 i = 0; i < VecCount(active); i++) {
    if (active[i] != (Effect*)entity) continue;
    EffectDef *def = active[i]->def;
    for (u32 n = 0; n < def->numState; n++) {
      if (HashStr(def->stateDefs[n].name) == nameHash) return &active[i]->state[n];
    }
    Assert(false);  // the entity is an effect but the slot doesn't exist
  }
  return nil;
}

// traps -------------------------------------------------------------------

// <version> <name> ^AddEffect
void TrapAddEffect(CalcState *state)
{
  Assert(state->top >= 2);
  u32 nameHash = (u32)state->stack[--state->top];
  u32 version = (u32)state->stack[--state->top];
  AddEffect(nameHash, version);
}

// <name> ^RemoveEffect: removes every instance of the name; no-op when none
void TrapRemoveEffect(CalcState *state)
{
  Assert(state->top >= 1);
  RemoveEffectNamed((u32)state->stack[--state->top]);
}

// <spellId> ^Concentrate: one concentration at a time — any existing
// instance drops, and the new one's version is the spell that asked
void TrapConcentrate(CalcState *state)
{
  Assert(state->top >= 1);
  u32 spellId = (u32)state->stack[--state->top];
  u32 conc = HashStr("Concentration");
  RemoveEffectNamed(conc);
  AddEffect(conc, spellId);
}

/*
<spellId> ^AddSpellEffect: the ongoing-spell row for a cast. An authored
effect def matching the spell's name wins (Mage Armor and its onAdd);
otherwise the generic "Spell (Name)" instance tracks it as a label. No-op
for instantaneous spells; concentration spells never reach here — the
Concentration row is their tracking (see the Spellcasting hook).
*/
void TrapAddSpellEffect(CalcState *state)
{
  Assert(state->top >= 1);
  u32 spellId = (u32)state->stack[--state->top];
  Spell *spell = GetSpell(spellId);
  if (spell->duration == HashStr("Instantaneous")) return;
  if (FindEffectDef(spellId)) AddEffect(spellId, 0);
  else AddEffect(HashStr("Spell"), spellId);
}

// ROM-defined effects ------------------------------------------------------

/*
Concentration: a singleton, installed by Spellcasting's "spellcast" hook
through ^Concentrate whenever a cast spell has the Concentration attribute.
On damage it rolls the CON save — DC = max(10, half the damage) — through
the roll dialog (so Portent and Inspiration offers apply). The roll is
judged: the dialog offers Fail/Pass with the suggestion pre-selected, the
player decides (their table's nat rules included), and a Fail verdict
drops the effect. Sleep ends it: it removes itself on "longrest". A
dismissed save changes nothing.
*/
static HookDef concentrationHooks[] = {
  {"damage",
      "{2 {1 20 SaveCON}} {0} ;"
      " 2 / : 10 > \\ 10 - * 10 +"
      " : \"CON Save\" \\"
      " \"Concentration: CON save DC %d on damage\" ^Format"
      " ^Roll"
      " : 0 < [_] ?"
      " 0 = [\"Concentration\" ^RemoveEffect"
      " \"Concentration broken\" ^Alert] ?"},
  {"longrest", "\"Concentration\" ^RemoveEffect"},
};

static EffectDef concentration = {  // forward-declared for RemoveEffectAt
  "Concentration",
  "Maintaining a spell; ends on damage (CON save), incapacitation, or sleep",
  nil, nil, nil,
  ArrayCount(concentrationHooks), concentrationHooks,
  0, nil,
};

// the ongoing-spell tracker: one generic def, instanced per casting, the
// spell name as the version and its duration read at build time
static EffectDef genericSpell = {
  "Spell",
  "An ongoing spell",
  "^Spacing ^SpellDuration",
  nil, nil,
  0, nil,
  0, nil,
};

/*
Buff spells cast on the player by others, added from the Add Effect menu.
Each offers its die on the preroll hook for the roll types it applies to;
one-roll effects remove themselves in the action.
*/
static HookDef blessHooks[] = {
  // gated by a flow variable: the action sets BlessApplied in the flow
  // context, the ^Reopen continuation inherits it, and the re-collected
  // offer stays silent — "once per roll" is the variable's lifetime
  {"preroll",
      "_ 0 @ 6 & 0 >"
      " 0 \"BlessApplied\" ^Var 1 < &"
      " [[1 4 0 ^AddGroup 1 \"BlessApplied\" ^Let ^DismissModal ^Reopen]"
      " \"Bless\"] ? 0"},
};

static EffectDef bless = {
  "Bless",
  "Add 1d4 to attack rolls and saving throws",
  "^Spacing \"1min\" ^Label",
  nil, nil,
  ArrayCount(blessHooks), blessHooks,
  0, nil,
};

static HookDef guidanceHooks[] = {
  {"preroll",
      "_ 0 @ 1 & 0 >"
      " [[1 4 0 ^AddGroup \"Guidance\" ^RemoveEffect ^DismissModal ^Reopen]"
      " \"Guidance\"] ? 0"},
};

static EffectDef guidance = {
  "Guidance",
  "Add 1d4 to one ability check; the spell then ends",
  "^Spacing \"1min\" ^Label",
  nil, nil,
  ArrayCount(guidanceHooks), guidanceHooks,
  0, nil,
};

static HookDef resistanceHooks[] = {
  {"preroll",
      "_ 0 @ 2 & 0 >"
      " [[1 4 0 ^AddGroup \"Resistance\" ^RemoveEffect ^DismissModal ^Reopen]"
      " \"Resistance\"] ? 0"},
};

static EffectDef resistance = {
  "Resistance",
  "Add 1d4 to one saving throw; the spell then ends",
  "^Spacing \"1min\" ^Label",
  nil, nil,
  ArrayCount(resistanceHooks), resistanceHooks,
  0, nil,
};

/*
Mage Armor: an authored spell effect (it outranks the generic row when
cast). Stat-touching effects apply DELTAS in onAdd and reverse them in
onRemove — never absolute values — so any combination of effects on the
same stat composes, removes in any order, and preserves manual adjustments
underneath. (13 + DEX is +3 over the unarmored base for this character.)
*/
static EffectDef mageArmor = {
  "Mage Armor",
  "AC 13 + DEX while unarmored",
  "^Spacing \"8hr\" ^Label",
  "AC 3 + \"AC\" ^Set",
  "AC 3 - \"AC\" ^Set",
  0, nil,
  0, nil,
};

/*
Witch Bolt's arc: added by the spell's cast action (the arc forms even on
a miss) and removed by its onunconcentrate when concentration ends. While
active it offers the reactivation on the attack list — "On each of your
subsequent turns, you can take a Bonus Action to deal 1d12 Lightning
damage to the target automatically" — automatic, so the action is a plain
damage roll, no attack roll. The label differs from the spell's own cast
offer, so both list.
*/
static HookDef witchBoltHooks[] = {
  {"listattacks",
      "[{8 {1 12 0}} {0} 0 \"Witch Bolt Arc\" 0 ^Roll _]"
      " \"Witch Bolt Arc\" \"1d12 Lightning\" ^Format"},
};

static EffectDef witchBolt = {
  "Witch Bolt",
  "The arc persists: a Bonus Action deals 1d12 Lightning automatically",
  "^Spacing \"1min\" ^Label",
  nil, nil,
  ArrayCount(witchBoltHooks), witchBoltHooks,
  0, nil,
};

/*
Fire Resistance: the predamage pattern — when the entered type matches,
halve the Damage flow variable, once per event (the Resisted flag is the
no-stacking rule: later instances see it and stand down).
*/
static HookDef fireResistHooks[] = {
  {"predamage",
      "\\ _ \"Fire\" = 0 \"Resisted\" ^Var 1 < &"
      " [1 \"Resisted\" ^Let Damage 2 / \"Damage\" ^Let] ?"},
};

static EffectDef fireResist = {
  "Fire Resistance",
  "Fire damage is halved",
  nil, nil, nil,
  ArrayCount(fireResistHooks), fireResistHooks,
  0, nil,
};

// the 2024 conditions, as name-only definitions until descriptions land
static EffectDef conditions[] = {
  {"Blinded", "", nil, nil, nil, 0, nil, 0, nil},
  {"Charmed", "", nil, nil, nil, 0, nil, 0, nil},
  {"Deafened", "", nil, nil, nil, 0, nil, 0, nil},
  {"Exhaustion", "", nil, nil, nil, 0, nil, 0, nil},
  {"Frightened", "", nil, nil, nil, 0, nil, 0, nil},
  {"Grappled", "", nil, nil, nil, 0, nil, 0, nil},
  {"Incapacitated", "", nil, nil, nil, 0, nil, 0, nil},
  {"Invisible", "", nil, nil, nil, 0, nil, 0, nil},
  {"Paralyzed", "", nil, nil, nil, 0, nil, 0, nil},
  {"Petrified", "", nil, nil, nil, 0, nil, 0, nil},
  {"Poisoned", "", nil, nil, nil, 0, nil, 0, nil},
  {"Prone", "", nil, nil, nil, 0, nil, 0, nil},
  {"Restrained", "", nil, nil, nil, 0, nil, 0, nil},
  {"Stunned", "", nil, nil, nil, 0, nil, 0, nil},
  {"Unconscious", "", nil, nil, nil, 0, nil, 0, nil},
};

void InitEffects(void)
{
  DefineEffect(&concentration);
  DefineEffect(&genericSpell);
  DefineEffect(&bless);
  DefineEffect(&guidance);
  DefineEffect(&resistance);
  DefineEffect(&mageArmor);
  DefineEffect(&witchBolt);
  DefineEffect(&fireResist);
  for (u32 i = 0; i < ArrayCount(conditions); i++) {
    DefineEffect(&conditions[i]);
  }
}
