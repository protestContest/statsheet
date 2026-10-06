#include "effect.h"
#include "feature.h"
#include "instance.h"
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
static void (*changedFn)(void) = nil;

// the two defs the removal chokepoint dispatches on, resolved at init
static Card *concentrationDef = nil;
static Card *genericSpellDef = nil;

static u32 hViewdef, hOnAdd, hOnRemove, hOnUse, hOnEdit;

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
  Assert(st.auxTop == 0);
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
    if (active[i]->removing) continue;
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
      if (e->removing) continue;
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

/*
Removal is two-phase (support/model.md "Execution rules"): the instance is
marked removing, so its onremove — and anything that code triggers — can't
find it, remove it again or fire its hooks; then it's found again by pointer
(its index may have moved) and deleted.
*/
void RemoveEffectAt(u32 n)
{
  Assert(n < VecCount(active));
  Effect *effect = active[n];
  if (effect->removing) return;
  effect->removing = true;
  Card *def = effect->def;
  u32 version = effect->version;
  u32 id = effect->id;

  RunEffectCode(effect, CardCode(def, hOnRemove));
  UnregisterAllOwned(effect);
  for (n = 0; n < VecCount(active) && active[n] != effect; n++) {}
  Assert(n < VecCount(active));
  VecDelete(active, n);
  if (effect->view) DestroyView(effect->view);
  if (effect->label != GetString(def->id)) Free(effect->label);
  FreeVec(effect->state);
  Free(effect);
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
  The one cascade rule (design.md "The instance model"): removing an
  instance removes everything whose Source is this instance's id,
  recursively — Petrified takes its Incapacitated, a feature's applied
  effects go with the feature, and each removal re-enters the cascade for
  chains. One-way: removing a dependent never touches its source.
  Concentration and the spell rows keep their own bidirectional linkage
  above; ^NoConcentration skips the whole unwind.
  */
  if (!quietConc) CascadeBySource(id);
}

void RemoveEffectNamed(u32 nameHash)
{
  bool removed = true;
  while (removed) {  // removals cascade; rescan rather than hold indices
    removed = false;
    for (u32 i = 0; i < VecCount(active); i++) {
      if (active[i]->def->id == nameHash && !active[i]->removing) {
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
// condition immunity rides the "preadd" hook: before a new instance is
// created, fire preadd with the name; a handler vetoes with ^Prevent after
// confirming with the player (design.md "Effects"). A module-static flag,
// saved/restored around the fire so a nested add (a handler that adds an
// effect) can't clobber an outer veto.
static bool addPrevented;

void TrapPrevent(CalcState *state)
{
  (void)state;
  addPrevented = true;
}

static bool PreAddVetoed(u32 nameHash)
{
  bool saved = addPrevented;
  addPrevented = false;
  FireHook1("preadd", (i32)nameHash);
  bool vetoed = addPrevented;
  addPrevented = saved;
  return vetoed;
}

// (re)build the row from the def's viewdef as this instance
static void BuildEffectView(Effect *effect)
{
  effect->view = nil;
  // the generic "Spell (Name)" tracker has no viewdef: its row is the
  // spell's live duration, keyed by the instance's version (the spell id),
  // built in C — the labeled companion rows build the same from statlang
  // ("<Name>" ^SpellDuration ^Label).
  if (effect->def == genericSpellDef && effect->version) {
    HStack *row = NewHStack(0);
    HStackAdd(row, NewSpacer());
    Card *spell = GetSpell(effect->version);
    HStackAdd(row, (View*)NewLabelView(GetString(SpellDuration(spell))));
    effect->view = (View*)row;
    return;
  }
  char *viewDef = CardCode(effect->def, hViewdef);
  if (!viewDef) return;
  void *prev = SetCurrentEntity(effect);
  effect->view = (View*)BuildWidgetRow(viewDef);
  SetCurrentEntity(prev);
}

// state changed: the viewdef is a pure function of state, so rebuild the
// row (the page relayouts and repaints after). Called from ^SetState.
void RebuildEffectView(Effect *effect)
{
  if (effect->view) DestroyView(effect->view);
  BuildEffectView(effect);
}

void AddEffect(u32 nameHash, u32 version)
{
  Card *def = FindCard('E', nameHash);
  Assert(def);

  for (u32 i = 0; i < VecCount(active); i++) {
    if (active[i]->def == def && active[i]->version == version
        && !active[i]->removing) return;
  }

  // who applied it — the current instance (0 = manual add / spell-cast /
  // system); captured before preadd, which fires other cards' callbacks
  u32 source = CurrentSourceId();

  // fires on every add but save-restore (which rebuilds via RestoreEffect);
  // idempotence above means only genuinely new instances reach here
  if (PreAddVetoed(nameHash)) return;

  Effect *effect = Alloc(sizeof(Effect));
  effect->def = def;
  effect->id = NewInstanceId();
  effect->version = version;
  effect->source = source;
  effect->label = BuildLabel(def, version);
  effect->view = nil;
  effect->state = 0;
  effect->removing = false;
  for (u32 i = 0; i < def->numSlots; i++) {
    VecPush(effect->state, CardSlots(def)[i].value);
  }
  // in the table first: state resolution treats membership as existence
  VecPush(active, effect);

  BuildEffectView(effect);
  RegisterCardHooks(def, SCOPE_ASSIGNED, effect);
  RunEffectCode(effect, CardCode(def, hOnAdd));
  NotifyEffects();
}

// rebuild an active instance from a save (see save.c): saved version and
// state, hooks by scope, no onadd — its stat deltas are already in the
// restored adjustments.
void RestoreEffect(Card *def, u32 id, u32 version, u32 source, i32 *state,
    u32 stateLen)
{
  Effect *effect = Alloc(sizeof(Effect));
  effect->def = def;
  effect->id = id;
  effect->version = version;
  effect->source = source;
  effect->label = BuildLabel(def, version);
  effect->view = nil;
  effect->state = 0;
  effect->removing = false;
  for (u32 i = 0; i < def->numSlots; i++) {
    VecPush(effect->state, i < stateLen ? state[i] : CardSlots(def)[i].value);
  }
  VecPush(active, effect);
  BuildEffectView(effect);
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
      if (CardSlots(def)[n].name == nameHash) return &active[i]->state[n];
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
    if (active[i]->def->id == nameHash && active[i]->version == version
        && !active[i]->removing) {
      return active[i];
    }
  }
  return nil;
}

Effect *EffectById(u32 id)
{
  for (u32 i = 0; i < VecCount(active); i++) {
    if (active[i]->id == id) return active[i]->removing ? nil : active[i];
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

// the correction affordance — onedit; surfaced as Edit on the row's menu
void RunEffectEdit(Effect *effect)
{
  RunEffectCode(effect, CardCode(effect->def, hOnEdit));
}

bool EffectHasEdit(Card *def)
{
  return CardCode(def, hOnEdit) != nil;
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

// the version a dependent takes from its source — the current entity's
// identity fold. An effect's is DependentVersion; a feature's is the same
// name^version fold (def->id for a singleton); a spell's is its id (spells
// carry no version). This is the stamp AddDependent writes and
// RemoveDependent matches, so a source removes exactly what it added.
static u32 EntityDependentVersion(void *entity)
{
  Effect *e = EffectForEntity(entity);
  if (e) return DependentVersion(e);
  Feature *f = FeatureForEntity(entity);
  if (f) return f->version ? f->def->id ^ f->version : f->def->id;
  Card *spell = SpellForEntity(entity);
  Assert(spell);  // dependents come from effects, features, and spells
  return spell->id;
}

/*
<name> ^AddDependent: add the named effect versioned by the current
instance's identity — consequences from independent sources coexist, and
removing this instance cascade-removes what it added (see RemoveEffectAt).
An effect adds its implications (Petrified's Incapacitated); a spell's
onuse may add a condition the cast imposes; a feature grants a shared
sense (The Third Eye's Darkvision), told apart from another source's copy.
*/
void TrapAddDependent(CalcState *state)
{
  Assert(state->top >= 1);
  u32 nameHash = (u32)state->stack[--state->top];
  AddEffect(nameHash, EntityDependentVersion(CurrentEntity()));
}

// remove the single instance matching (name, version); cascades to its own
// dependents through RemoveEffectAt. No-op when absent.
void RemoveEffectVersioned(u32 nameHash, u32 version)
{
  for (u32 i = 0; i < VecCount(active); i++) {
    if (active[i]->def->id == nameHash && active[i]->version == version
        && !active[i]->removing) {
      RemoveEffectAt(i);
      return;
    }
  }
}

// remove every effect a source applied — part of the unified cascade, run
// when the source instance leaves (a revoked feature, a removed effect; see
// instance.c). Keyed on the Source id; 0 is "no source" and never cascades.
void RemoveEffectsBySource(u32 sourceId)
{
  if (!sourceId) return;
  bool removed = true;
  while (removed) {  // removals shift indices; rescan
    removed = false;
    for (u32 i = 0; i < VecCount(active); i++) {
      if (active[i]->source == sourceId && !active[i]->removing) {
        RemoveEffectAt(i);
        removed = true;
        break;
      }
    }
  }
}

/*
The single-reactor rule (design.md "The instance model"): among assigned
effects sharing (name, version), only the OLDEST live instance's hooks
fire — the same instance the display widgets bind to — so two Darkvisions
never double-offer and a duplicated condition can't fire twice. The rest
are inert until the reactor is removed and the next in line takes over.
The hook runtime consults this at firing time (SetHookOwnerFilter);
lifecycle expressions (onadd/onremove) are NOT filtered — they run per
instance. Non-effect owners (features, spells, items) are never inert.
*/
bool EffectOwnerInert(void *owner)
{
  Effect *e = EffectForEntity(owner);
  if (!e) return false;
  if (e->removing) return true;  // a leaving instance no longer reacts
  for (u32 i = 0; i < VecCount(active); i++) {
    if (active[i]->removing) continue;
    if (active[i]->def == e->def && active[i]->version == e->version) {
      return active[i] != e;  // the first (oldest) of the group reacts
    }
  }
  return false;
}

// the hook firing filter: an owner that's leaving doesn't react, and among
// same-(name, version) effects only the oldest does
static bool OwnerInert(void *owner)
{
  Feature *feat = FeatureForEntity(owner);
  if (feat) return feat->removing;
  return EffectOwnerInert(owner);
}

// <name> ^RemoveEffect: removes every instance of the name; no-op when none
void TrapRemoveEffect(CalcState *state)
{
  Assert(state->top >= 1);
  RemoveEffectNamed((u32)state->stack[--state->top]);
}

/*
<name> ^RemoveDependent: the source-scoped inverse of ^AddDependent —
removes only the instance *this* entity added (matched by name and the same
identity fold), leaving another source's same-named instance alone. For
removing a granted effect early, before the source itself leaves (The Third
Eye clearing its sense on a rest while the feature stays granted). No-op
when absent.
*/
void TrapRemoveDependent(CalcState *state)
{
  Assert(state->top >= 1);
  u32 nameHash = (u32)state->stack[--state->top];
  RemoveEffectVersioned(nameHash, EntityDependentVersion(CurrentEntity()));
}

// <spellId> ^Concentrate: one concentration at a time — any existing
// instance drops, and the new one's version is the spell that asked
// install concentration on a spell, replacing any in force (its cleanup
// fires as the old instance drops). The cast flow calls this for every
// Concentration-attr cast; ^Concentrate exposes it to card code.
void Concentrate(u32 spellId)
{
  u32 conc = HashStr("Concentration");
  RemoveEffectNamed(conc);
  AddEffect(conc, spellId);
}

void TrapConcentrate(CalcState *state)
{
  Assert(state->top >= 1);
  Concentrate((u32)state->stack[--state->top]);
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
    if (active[i]->def == concentrationDef && active[i]->version == spell->id
        && !active[i]->removing) {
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
// seed the (name, version) instance's CastLevel slot, if it declares one,
// so an upcast-scaling ongoing effect can read its cast level (Magic
// Weapon +2/+3). Never lowers an existing seed: a recast at a lower level
// keeps the higher one — "the most potent effect applies while their
// durations overlap." A no-op when the effect has no such slot.
static void SeedCastLevel(u32 nameHash, u32 version, i32 level)
{
  u32 slotName = HashStr("CastLevel");
  for (u32 i = 0; i < VecCount(active); i++) {
    Effect *e = active[i];
    if (e->def->id != nameHash || e->version != version) continue;
    for (u32 s = 0; s < e->def->numSlots; s++) {
      if (CardSlots(e->def)[s].name == slotName) {
        if (level > e->state[s]) e->state[s] = level;
        return;
      }
    }
    return;
  }
}

// the ongoing-spell row for a duration cast: an effect def matching the
// spell's name wins (authored mechanics apply, seeded with the cast level),
// else the generic labeled row. No-op for instantaneous. The cast flow
// calls this for every E-attr cast; ^AddSpellEffect exposes it to card code.
void ApplySpellEffect(u32 spellId, i32 level)
{
  Card *spell = GetSpell(spellId);
  if (SpellDuration(spell) == HashStr("Inst")) return;  // no row for instantaneous
  if (FindCard('E', spellId)) {
    AddEffect(spellId, 0);
    // clamp to the spell's own level so a free cast (level 0) seeds right
    SeedCastLevel(spellId, 0, Max(level, (i32)SpellLevel(spell)));
  } else {
    AddEffect(HashStr("Spell"), spellId);
  }
}

void TrapAddSpellEffect(CalcState *state)
{
  Assert(state->top >= 1);
  // a manual add almost always runs inside a cast (onuse), where the last
  // cast level is current; outside one the clamp above floors it anyway
  ApplySpellEffect((u32)state->stack[--state->top], LastCastLevel());
}

void InitEffects(void)
{
  hViewdef = HashStr("viewdef");
  hOnAdd = HashStr("onadd");
  hOnRemove = HashStr("onremove");
  hOnUse = HashStr("onuse");
  hOnEdit = HashStr("onedit");
  concentrationDef = FindCard('E', HashStr("Concentration"));
  genericSpellDef = FindCard('E', HashStr("Spell"));
  Assert(concentrationDef && genericSpellDef);
  SetHookOwnerFilter(OwnerInert);
}
