#include "effect.h"
#include "hooks.h"
#include "kit.h"
#include "spells.h"
#include "stats.h"
#include "views.h"

/*
Effect definitions are 'E' cards, loaded by the card layer (the ROM set —
Concentration, the generic "Spell" tracker, the authored buffs, the 2024
conditions — and scans alike); this module owns the active instances.
*/

static Effect **active = 0;      // vec of instance pointers (stable
                                 // addresses: instances own hooks and state)
static u32 effectsVersion = 0;
static Effect *building = nil;   // instance under construction, for traps
static void (*changedFn)(void) = nil;

// the two defs the removal chokepoint dispatches on, resolved at init
static Card *concentrationDef = nil;
static Card *genericSpellDef = nil;

static u32 hViewdef, hOnAdd, hOnRemove, hOnUse;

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

/*
Dependent effects (design.md "Dependent effects"): a consequence condition
is versioned by the *adding instance's identity*, so the same condition
from independent sources coexists as instances, and removing the source
cascade-removes what it brought. The identity fold below is that version.
*/
static u32 DependentVersion(Effect *e)
{
  return e->version ? e->def->id ^ e->version : e->def->id;
}

// the live instance a dependent version derives from, or nil — a dependent
// never outlives its source (the cascade), so a live dependent resolves
static Effect *SourceOf(u32 version)
{
  for (u32 i = 0; i < VecCount(active); i++) {
    if (DependentVersion(active[i]) == version) return active[i];
  }
  return nil;
}

// "Name (Version)" for versioned instances; the bare def name otherwise.
// A dependent's version is a derived hash with no interned text, so it
// labels by its source's name instead ("Incapacitated (Petrified)").
static char *BuildLabel(Card *def, u32 version)
{
  char *name = GetString(def->id);
  if (!version) return name;
  Effect *src = SourceOf(version);
  char *ver = GetString(src ? src->def->id : version);
  char *label = Alloc(StrLen(name) + StrLen(ver) + 4);
  char *cur = label;
  for (char *p = name; *p; p++) *cur++ = *p;
  *cur++ = ' ';
  *cur++ = '(';
  for (char *p = ver; *p; p++) *cur++ = *p;
  *cur++ = ')';
  *cur = 0;
  return label;
}

static bool quietConc = false;  // ^NoConcentration: skip the sync cascade

// the active Concentration instance, or nil
static Effect *ActiveConcentration(void)
{
  for (u32 i = 0; i < VecCount(active); i++) {
    if (active[i]->def == concentrationDef) return active[i];
  }
  return nil;
}

// the spell being concentrated on, or 0 — the cast flow's replacement
// confirm reads it ("Breaks concentration on Witch Bolt")
u32 ConcentratingOn(void)
{
  Effect *conc = ActiveConcentration();
  return conc ? conc->version : 0;
}

// the rows a cast added for a spell: the authored def's singleton
// instance (it shares the spell's name), or the generic "Spell" tracker
// versioned by it — never a versioned instance from another source
static void RemoveSpellRows(u32 spellId)
{
  bool removed = true;
  while (removed) {  // removals cascade; rescan rather than hold indices
    removed = false;
    for (u32 i = 0; i < VecCount(active); i++) {
      Effect *e = active[i];
      bool authored = e->version == 0 && e->def->id == spellId;
      bool generic = e->def == genericSpellDef && e->version == spellId;
      if (authored || generic) {
        RemoveEffectAt(i);
        removed = true;
        break;
      }
    }
  }
}

void RemoveEffectAt(u32 n)
{
  Assert(n < VecCount(active));
  Effect *effect = active[n];
  Card *def = effect->def;
  u32 version = effect->version;

  RunEffectCode(effect, CardCode(def, hOnRemove));
  UnregisterAllOwned(effect);
  if (effect->view) DestroyView(effect->view);
  if (effect->label != GetString(def->id)) Free(effect->label);
  FreeVec(effect->state);
  Free(effect);

  VecDelete(active, n);
  NotifyEffects();

  /*
  The concentration pair stays in sync from either direction, here at the
  removal chokepoint (see design.md "Concentration"). Ending concentration
  — the failed save, a replacement cast, longrest, the effects page —
  first runs the version spell's onunconcentrate (its custom cleanup),
  then takes the spell's own row with it. And removing the spell's own row
  takes Concentration with it — version-checked, so a leftover row can
  never end an unrelated concentration. Removal of an absent effect is a
  no-op, so the mutual references converge. ^NoConcentration removes
  quietly: no cleanup, no cascade.
  */
  if (def == concentrationDef && version) {
    if (!quietConc) {
      SpellUnconcentrated(version);
      RemoveSpellRows(version);
    }
  } else if (!quietConc) {
    u32 spellId = (def == genericSpellDef) ? version
                : (version == 0 ? def->id : 0);
    Effect *conc = spellId ? ActiveConcentration() : nil;
    if (conc && conc->version == spellId) {
      RemoveEffectNamed(HashStr("Concentration"));
    }
  }

  /*
  The dependent cascade (design.md "Dependent effects"): removing an
  instance removes every instance versioned by its identity, recursively —
  Petrified takes its Incapacitated with it, and each removal here runs the
  full chokepoint again for chains. One-way: removing a dependent never
  touches its source. Concentration and the spell rows keep their own
  bidirectional linkage above, so they're excluded.
  */
  if (!quietConc) {
    u32 depVersion = version ? def->id ^ version : def->id;
    bool cascaded = true;
    while (cascaded) {  // removals shift indices; rescan
      cascaded = false;
      for (u32 i = 0; i < VecCount(active); i++) {
        Effect *e = active[i];
        if (e->version != depVersion) continue;
        if (e->def == concentrationDef || e->def == genericSpellDef) continue;
        RemoveEffectAt(i);
        cascaded = true;
        break;
      }
    }
  }
}

void RemoveEffectNamed(u32 nameHash)
{
  bool removed = true;
  while (removed) {  // removals cascade; rescan rather than hold indices
    removed = false;
    for (u32 i = 0; i < VecCount(active); i++) {
      if (active[i]->def->id == nameHash) {
        RemoveEffectAt(i);
        removed = true;
        break;
      }
    }
  }
}

// re-adding an existing (name, version) instance is a no-op — AddEffect is
// idempotent and the instance keeps its state (re-adding Exhaustion must
// not reset its rank; design.md "Effects")
void AddEffect(u32 nameHash, u32 version)
{
  Card *def = FindCard('E', nameHash);
  Assert(def);

  for (u32 i = 0; i < VecCount(active); i++) {
    if (active[i]->def == def && active[i]->version == version) return;
  }

  Effect *effect = Alloc(sizeof(Effect));
  effect->def = def;
  effect->version = version;
  effect->label = BuildLabel(def, version);
  effect->view = nil;
  effect->state = 0;
  for (u32 i = 0; i < def->numSlots; i++) {
    VecPush(effect->state, def->slots[i].value);
  }
  // in the table first: state resolution treats membership as existence
  VecPush(active, effect);

  char *viewDef = CardCode(def, hViewdef);
  if (viewDef) {
    void *prev = SetCurrentEntity(effect);  // bindings may read state
    building = effect;
    effect->view = (View*)BuildWidgetRow(viewDef);
    building = nil;
    SetCurrentEntity(prev);
  }
  RegisterCardHooks(def, SCOPE_ASSIGNED, effect);
  RunEffectCode(effect, CardCode(def, hOnAdd));
  NotifyEffects();
}

// rebuild an active instance from a save (see save.c): saved version and
// state, hooks by scope, no onadd — its stat deltas are already in the
// restored adjustments.
void RestoreEffect(Card *def, u32 version, i32 *state, u32 stateLen)
{
  Effect *effect = Alloc(sizeof(Effect));
  effect->def = def;
  effect->version = version;
  effect->label = BuildLabel(def, version);
  effect->view = nil;
  effect->state = 0;
  for (u32 i = 0; i < def->numSlots; i++) {
    VecPush(effect->state, i < stateLen ? state[i] : def->slots[i].value);
  }
  VecPush(active, effect);
  char *viewDef = CardCode(def, hViewdef);
  if (viewDef) {
    void *prev = SetCurrentEntity(effect);
    building = effect;
    effect->view = (View*)BuildWidgetRow(viewDef);
    building = nil;
    SetCurrentEntity(prev);
  }
  RegisterCardHooks(def, SCOPE_ASSIGNED, effect);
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
    Card *def = active[i]->def;
    for (u32 n = 0; n < def->numSlots; n++) {
      if (def->slots[n].name == nameHash) return &active[i]->state[n];
    }
    Assert(false);  // the entity is an effect but the slot doesn't exist
  }
  return nil;
}

// the (name, version) instance if it's active, or nil — how the Add Effect
// flow tells an already-active pick from a fresh one
Effect *ActiveEffectNamed(u32 nameHash, u32 version)
{
  for (u32 i = 0; i < VecCount(active); i++) {
    if (active[i]->def->id == nameHash && active[i]->version == version) {
      return active[i];
    }
  }
  return nil;
}

// the effect's Use — its correction affordance (Exhaustion adjusting its
// rank), run from the row's menu; leaves nothing
void RunEffectUse(Effect *effect)
{
  RunEffectCode(effect, CardCode(effect->def, hOnUse));
}

bool EffectHasUse(Card *def)
{
  return CardCode(def, hOnUse) != nil;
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

/*
<name> ^AddDependent: add the named effect versioned by the current
instance's identity — consequences from independent sources coexist, and
removing this instance cascade-removes what it added (see RemoveEffectAt).
An effect adds its implications (Petrified's Incapacitated); a spell's
onuse may add a condition the cast imposes, versioned by the spell.
*/
void TrapAddDependent(CalcState *state)
{
  Assert(state->top >= 1);
  u32 nameHash = (u32)state->stack[--state->top];
  void *entity = CurrentEntity();
  Effect *e = EffectForEntity(entity);
  if (e) {
    AddEffect(nameHash, DependentVersion(e));
    return;
  }
  Card *spell = SpellForEntity(entity);
  Assert(spell);  // dependents come from effects and spells
  AddEffect(nameHash, spell->id);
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
^NoConcentration: the per-cast opt-out. Automatic tracking installs on
every Concentration-attr cast; a spell whose upcast sheds concentration
(Bestow Curse at 5+) calls this from onuse to quietly drop the
just-installed instance — no onunconcentrate, no row cascade; the spell's
own effect row stays.
*/
void TrapNoConcentration(CalcState *state)
{
  Card *spell = SpellForEntity(CurrentEntity());
  Assert(spell);
  bool prevQuiet = quietConc;
  quietConc = true;
  for (u32 i = 0; i < VecCount(active); i++) {
    if (active[i]->def == concentrationDef && active[i]->version == spell->id) {
      RemoveEffectAt(i);
      break;
    }
  }
  quietConc = prevQuiet;
}

/*
<spellId> ^AddSpellEffect: the ongoing-spell row for a cast. An authored
effect def matching the spell's name wins (Mage Armor and its onadd);
otherwise the generic "Spell (Name)" instance tracks it as a label. No-op
for instantaneous spells. The cast flow calls this for every duration
spell, concentration included (see the Spellcasting hook); card code only
needs it off the beaten path.
*/
void TrapAddSpellEffect(CalcState *state)
{
  Assert(state->top >= 1);
  u32 spellId = (u32)state->stack[--state->top];
  Card *spell = GetSpell(spellId);
  if (SpellDuration(spell) == HashStr("Inst")) return;  // no row for instantaneous
  if (FindCard('E', spellId)) AddEffect(spellId, 0);
  else AddEffect(HashStr("Spell"), spellId);
}

void InitEffects(void)
{
  hViewdef = HashStr("viewdef");
  hOnAdd = HashStr("onadd");
  hOnRemove = HashStr("onremove");
  hOnUse = HashStr("onuse");
  concentrationDef = FindCard('E', HashStr("Concentration"));
  genericSpellDef = FindCard('E', HashStr("Spell"));
  Assert(concentrationDef && genericSpellDef);
}
