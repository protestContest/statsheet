#include "effect.h"
#include "cast.h"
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

  RunInstanceCode(effect, CardCode(def, hOnRemove));
  FinishRemove(effect);
  NotifyEffects();
}

// Remove on the Effects page: removing a Concentration's child by hand ends
// the Concentration, which takes the spell's other effects with it
// (model.md "Concentration and its spell's effects")
void RemoveEffectByHand(Effect *effect)
{
  Instance *source = InstanceById(effect->source);
  if (source && source->def == concentrationDef) effect = source;
  RemoveEffectInstance(effect);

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
static u32 *adding = 0;  // vec: names whose effect.before is firing

static bool AddVetoed(u32 nameHash, u32 variant)
{
  for (u32 i = 0; i < VecCount(adding); i++) {
    if (adding[i] == nameHash) return true;
  }
  bool saved = BeginVeto();
  VecPush(adding, nameHash);
  FireHook2("effect.before", (i32)nameHash, (i32)variant);
  VecPop(adding);
  return EndVeto(saved);
}

// a row showing a duration ("1 hr") on the right
static View *DurationRow(u32 duration)
{
  HStack *row = NewHStack(0);
  HStackAdd(row, NewSpacer());
  HStackAdd(row, (View*)NewLabelView(GetString(duration)));
  return (View*)row;
}

/*
(Re)build the row as this instance: the def's viewdef; else its pools; else
its `duration` ("1 hr") on the right. The generic "Spell (Name)" row shows
its spell's duration, keyed by the instance's variant (the spell id); a spell
no longer in the database shows none.
*/
static void BuildEffectView(Effect *effect)
{
  effect->view = nil;
  if (effect->def == genericSpellDef && effect->variant) {
    Card *spell = FindSpell(effect->variant);
    if (spell && SpellDuration(spell)) effect->view = DurationRow(SpellDuration(spell));
    return;
  }
  char *viewDef = CardCode(effect->def, hViewdef);
  if (!viewDef) {
    u32 duration = CardStringHash(effect->def, HashStr("duration"));
    if (HasPools(effect->def)) effect->view = PoolRow(effect, nil);
    else if (duration) effect->view = DurationRow(duration);
    return;
  }
  void *prev = SetCurrentEntity(effect);
  effect->view = (View*)BuildWidgetRow(nil, viewDef);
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
  FillPools(effect);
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

// the effect's Use (its Trigger), run from the row's menu: done
bool RunEffectUse(Effect *effect)
{
  return RunInstanceUse(effect, CardCode(effect->def, hOnUse));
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

// n name ^RemoveEffect: removes up to n instances of the name, newest first
void TrapRemoveEffect(CalcState *state)
{
  Assert(state->top >= 2);
  u32 nameHash = (u32)state->stack[--state->top];
  i32 n = state->stack[--state->top];
  while (n-- > 0) {  // removals cascade: rescan for the newest each time
    Effect *newest = nil;
    for (u32 i = 0; i < NumInstances(); i++) {
      Effect *e = InstanceAt(i);
      if (e->def->type == 'E' && e->def->id == nameHash && !e->removing
          && (!newest || e->id > newest->id)) {
        newest = e;
      }
    }
    if (!newest) return;
    RemoveEffectInstance(newest);
  }
}

/*
^EndSpell: end the spell Self came from. An instance whose Source is a
Concentration ends it, and the cascade takes everything the spell added; one
with none (added by hand) removes itself. In the spell's own onuse the cast's
Concentration ends once onuse returns (EndSpellInCast).
*/
void TrapEndSpell(CalcState *state)
{
  (void)state;
  Instance *self = SelfInstance();
  if (!self || EndSpellInCast(self)) return;
  Instance *source = self->source ? InstanceById(self->source) : nil;
  if (source && source->def == concentrationDef) RemoveInstance(source);
  else if (self->def->type == 'E') RemoveInstance(self);
}

// ^UseSelf -- done: run Self's onuse, so an entry can share the card's
// Trigger or Use
void TrapUseSelf(CalcState *state)
{
  Instance *self = SelfInstance();
  bool done = false;
  if (self && self->def->type == 'E') done = RunEffectUse(self);
  else if (self && self->def->type == 'F') done = UseFeature(self);
  state->stack[state->top++] = done;
}

// name ^HasEffect -- count
void TrapHasEffect(CalcState *state)
{
  Assert(state->top >= 1);
  u32 nameHash = (u32)state->stack[state->top - 1];
  state->stack[state->top - 1] = (i32)EffectCount(nameHash);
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
