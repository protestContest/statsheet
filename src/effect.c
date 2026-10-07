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
Concentration, the generic "Spell" row, the authored buffs, the 2024
conditions — and scans alike); the active effects are the store's 'E'
instances.
*/

static u32 effectsVersion = 0;
static void (*changedFn)(void) = nil;

// the two defs the removal path dispatches on, resolved at init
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

u32 NumActiveEffects(void) { return NumOfKind('E'); }

Effect *ActiveEffectAt(u32 n) { return NthOfKind('E', n); }

u32 EffectsVersion(void)
{
  return effectsVersion;
}

// the active Concentration instance, or nil
static Effect *ActiveConcentration(void)
{
  for (u32 i = 0; i < NumInstances(); i++) {
    Effect *e = InstanceAt(i);
    if (e->def == concentrationDef && !e->removing) return e;
  }
  return nil;
}

// the spell being concentrated on, or 0 — the cast flow's replacement
// confirm reads it ("Breaks concentration on Witch Bolt")
u32 ConcentratingOn(void)
{
  Effect *conc = ActiveConcentration();
  return conc ? conc->variant : 0;
}

static bool quietConc = false;  // ^NoConcentration: skip the sync cascade

// the rows a cast added for a spell: the authored def's variant-0 instance
// (it shares the spell's name), or the generic "Spell" row whose variant
// is the spell
static void RemoveSpellRows(u32 spellId)
{
  for (bool more = true; more; ) {  // removals cascade; rescan
    more = false;
    for (u32 i = 0; i < NumInstances(); i++) {
      Effect *e = InstanceAt(i);
      if (e->def->type != 'E' || e->removing) continue;
      bool authored = e->variant == 0 && e->def->id == spellId;
      bool generic = e->def == genericSpellDef && e->variant == spellId;
      if (authored || generic) {
        RemoveEffectInstance(e);
        more = true;
        break;
      }
    }
  }
}

/*
Removal is two-phase (model.md "Execution rules"): marked removing, so its
onremove — and anything that code triggers — can't find it, remove it again
or fire its hooks; then FinishRemove unregisters, cascades and frees it.
*/
void RemoveEffectInstance(Effect *effect)
{
  if (effect->removing) return;
  effect->removing = true;
  Card *def = effect->def;
  u32 variant = effect->variant;

  RunInstanceCode(effect, CardCode(def, hOnRemove));
  if (quietConc) {
    // ^NoConcentration: no cleanup and no cascade; children become plain
    // facts (their Source is gone)
    u32 id = effect->id;
    for (u32 i = 0; i < NumInstances(); i++) {
      if (InstanceAt(i)->source == id) InstanceAt(i)->source = 0;
    }
  }
  FinishRemove(effect);
  NotifyEffects();

  /*
  The concentration pair stays in sync from either direction. Ending
  concentration first runs the spell's onunconcentrate, then takes the
  spell's own row with it; removing the spell's own row takes Concentration
  with it — checked against the spell, so a leftover row never ends an
  unrelated concentration. ^NoConcentration removes quietly.
  */
  if (quietConc) return;
  if (def == concentrationDef && variant) {
    SpellUnconcentrated(variant);
    RemoveSpellRows(variant);
  } else {
    u32 spellId = def == genericSpellDef ? variant
                : variant == 0 ? def->id : 0;
    Effect *conc = spellId ? ActiveConcentration() : nil;
    if (conc && conc->variant == spellId) RemoveEffectInstance(conc);
  }
}

void RemoveEffectAt(u32 n)
{
  RemoveEffectInstance(ActiveEffectAt(n));
}

// every instance of the name
void RemoveEffectNamed(u32 nameHash)
{
  for (bool more = true; more; ) {  // removals cascade; rescan
    more = false;
    for (u32 i = 0; i < NumInstances(); i++) {
      Effect *e = InstanceAt(i);
      if (e->def->type == 'E' && e->def->id == nameHash && !e->removing) {
        RemoveEffectInstance(e);
        more = true;
        break;
      }
    }
  }
}

/*
effect.before vetoes an add (condition immunity): before a new instance is
created it fires with (name, variant), and a handler vetoes with ^Prevent
after confirming with the player. The flag is saved and restored around the
fire, so a nested add (a handler that adds an effect) can't clobber an outer
veto. An add that's already running for the same name is refused, so a
handler adding that same effect can't recurse.
*/
static bool addPrevented;
static u32 *adding = 0;  // vec: names whose effect.before is firing

void TrapPrevent(CalcState *state)
{
  (void)state;
  addPrevented = true;
}

static bool AddVetoed(u32 nameHash, u32 variant)
{
  for (u32 i = 0; i < VecCount(adding); i++) {
    if (adding[i] == nameHash) return true;
  }
  bool saved = addPrevented;
  addPrevented = false;
  VecPush(adding, nameHash);
  FireHook2("effect.before", (i32)nameHash, (i32)variant);
  VecPop(adding);
  bool vetoed = addPrevented;
  addPrevented = saved;
  return vetoed;
}

// (re)build the row from the def's viewdef as this instance
static void BuildEffectView(Effect *effect)
{
  effect->view = nil;
  // the generic "Spell (Name)" row has no viewdef: its row is the spell's
  // live duration, keyed by the instance's variant (the spell id), built in
  // C. A spell that's no longer in the database shows no duration.
  if (effect->def == genericSpellDef && effect->variant) {
    Card *spell = FindSpell(effect->variant);
    if (!spell) return;
    HStack *row = NewHStack(0);
    HStackAdd(row, NewSpacer());
    HStackAdd(row, (View*)NewLabelView(GetString(SpellDuration(spell))));
    effect->view = (View*)row;
    return;
  }
  char *viewDef = CardCode(effect->def, hViewdef);
  if (!viewDef) {
    if (HasPools(effect->def)) effect->view = PoolRow(effect, nil);
    return;
  }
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

// the oldest live instance of the def, or nil
static Effect *ActiveOf(Card *def)
{
  for (u32 i = 0; i < NumInstances(); i++) {
    Effect *e = InstanceAt(i);
    if (e->def == def && !e->removing) return e;
  }
  return nil;
}

/*
The gain flow (model.md "Conditions and effects"): effect.before (a veto),
the instance policy (a unique effect's existing instance ends first), the
new instance's onadd, its hooks, then effect.after. Returns the instance,
or nil when vetoed.
*/
Effect *AddEffect(u32 nameHash, u32 variant, u32 source)
{
  Card *def = FindCard('E', nameHash);
  Assert(def);
  if (AddVetoed(nameHash, variant)) return nil;
  if (!PolicyMany(def)) {
    Effect *old = ActiveOf(def);
    if (old) RemoveEffectInstance(old);
  }
  Effect *effect = NewInstance(def, variant, source);
  u32 id = effect->id;
  BuildEffectView(effect);
  RunInstanceCode(effect, CardCode(def, hOnAdd));
  // onadd can end the instance it belongs to (Dodging at Speed 0)
  if (!EffectById(id)) return nil;
  RegisterCardHooks(def, SCOPE_ASSIGNED, effect);
  NotifyEffects();
  FireHook2("effect.after", (i32)nameHash, (i32)variant);
  return EffectById(id);
}

// a restored instance (save.c): the row and hooks; no onadd — its stat
// deltas are already in the restored adjustments
void RestoreEffect(Effect *effect)
{
  BuildEffectView(effect);
  RegisterCardHooks(effect->def, SCOPE_ASSIGNED, effect);
  NotifyEffects();
}

Effect *EffectForEntity(void *entity)
{
  Instance *inst = InstanceForEntity(entity);
  return inst && inst->def->type == 'E' ? inst : nil;
}

// the live (name, variant) instance, or nil — the Add Effect flow's
// already-active test
Effect *ActiveEffectNamed(u32 nameHash, u32 variant)
{
  for (u32 i = 0; i < NumInstances(); i++) {
    Effect *e = InstanceAt(i);
    if (e->def->type == 'E' && e->def->id == nameHash && e->variant == variant
        && !e->removing) {
      return e;
    }
  }
  return nil;
}

Effect *EffectById(u32 id)
{
  Instance *inst = InstanceById(id);
  return inst && inst->def->type == 'E' ? inst : nil;
}

// how many live instances of the name, any variant
u32 EffectCount(u32 nameHash)
{
  u32 count = 0;
  for (u32 i = 0; i < NumInstances(); i++) {
    Effect *e = InstanceAt(i);
    if (e->def->type == 'E' && e->def->id == nameHash && !e->removing) count++;
  }
  return count;
}

// the effect's Use, run from the row's menu; leaves nothing
void RunEffectUse(Effect *effect)
{
  RunInstanceCode(effect, CardCode(effect->def, hOnUse));
}

bool EffectHasUse(Card *def)
{
  return CardCode(def, hOnUse) != nil;
}

// the row menu's Edit: setup rows, pools and onedit
void RunEffectEdit(Effect *effect)
{
  RunInstanceEdit(effect);
}

bool EffectHasEdit(Card *def)
{
  return InstanceHasEdit(def);
}

// traps -------------------------------------------------------------------

// variant name ^AddEffect: a plain fact, with no Source (it outlives Self)
void TrapAddEffect(CalcState *state)
{
  Assert(state->top >= 2);
  u32 nameHash = (u32)state->stack[--state->top];
  u32 variant = (u32)state->stack[--state->top];
  AddEffect(nameHash, variant, 0);
}

// variant name ^AddDependent: owned by Self — removing Self removes it
void TrapAddDependent(CalcState *state)
{
  Assert(state->top >= 2);
  u32 nameHash = (u32)state->stack[--state->top];
  u32 variant = (u32)state->stack[--state->top];
  AddEffect(nameHash, variant, CurrentSourceId());
}

// name ^RemoveDependent: Self's own instances of the effect; another
// source's stay
void TrapRemoveDependent(CalcState *state)
{
  Assert(state->top >= 1);
  u32 nameHash = (u32)state->stack[--state->top];
  u32 self = CurrentSourceId();
  if (!self) return;
  for (bool more = true; more; ) {
    more = false;
    for (u32 i = 0; i < NumInstances(); i++) {
      Effect *e = InstanceAt(i);
      if (e->def->type == 'E' && e->def->id == nameHash && e->source == self
          && !e->removing) {
        RemoveEffectInstance(e);
        more = true;
        break;
      }
    }
  }
}

// name ^RemoveEffect: removes every instance of the name; no-op when none
void TrapRemoveEffect(CalcState *state)
{
  Assert(state->top >= 1);
  RemoveEffectNamed((u32)state->stack[--state->top]);
}

// name ^HasEffect -- count
void TrapHasEffect(CalcState *state)
{
  Assert(state->top >= 1);
  u32 nameHash = (u32)state->stack[state->top - 1];
  state->stack[state->top - 1] = (i32)EffectCount(nameHash);
}

// concentration on a spell (Concentration is unique: the add ends any other)
void Concentrate(u32 spellId)
{
  AddEffect(HashStr("Concentration"), spellId, 0);
}

void TrapConcentrate(CalcState *state)
{
  Assert(state->top >= 1);
  Concentrate((u32)state->stack[--state->top]);
}

/*
^NoConcentration: the per-cast opt-out. A spell whose upcast sheds
concentration (Bestow Curse at 5+) calls this from onuse to quietly drop the
just-installed instance — no onunconcentrate, no row cascade; the spell's
own effect row stays.
*/
void TrapNoConcentration(CalcState *state)
{
  Card *spell = SpellForEntity(CurrentEntity());
  Assert(spell);
  Effect *conc = ActiveConcentration();
  if (!conc || conc->variant != spell->id) return;
  bool prevQuiet = quietConc;
  quietConc = true;
  RemoveEffectInstance(conc);
  quietConc = prevQuiet;
}

// seed the new instance's CastLevel slot, if it declares one, so an
// upcast-scaling effect can read its cast level (Magic Weapon +2/+3)
static void SeedCastLevel(Effect *effect, i32 level)
{
  i32 *slot = effect ? InstanceSlot(effect, HashStr("CastLevel")) : nil;
  if (slot) *slot = level;
}

// the ongoing-spell row for a duration cast: an effect def matching the
// spell's name wins (authored mechanics apply, seeded with the cast level),
// else the generic labeled row. No-op for instantaneous. The cast flow
// calls this for every E-attr cast; ^AddSpellEffect exposes it to card code.
void ApplySpellEffect(u32 spellId, i32 level)
{
  Card *spell = FindSpell(spellId);
  if (!spell) return;
  if (SpellDuration(spell) == HashStr("Inst")) return;  // no row for instantaneous
  if (FindCard('E', spellId)) {
    // clamp to the spell's own level so a free cast (level 0) seeds right
    SeedCastLevel(AddEffect(spellId, 0, 0), Max(level, (i32)SpellLevel(spell)));
  } else {
    AddEffect(HashStr("Spell"), spellId, 0);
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
}
