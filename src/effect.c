#include "effect.h"
#include "cast.h"
#include "feature.h"
#include "instance.h"
#include "hooks.h"
#include "kit.h"
#include "spells.h"
#include "stats.h"
#include "views.h"
#include "combat.h"
#include "context.h"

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

/*
Durations (model.md "Durations"): an effect's is a keyword (Inf) or a ttl, its
time to live in rounds. A spell's effects (their variant names the spell:
Concentration, the generic Spell row) take the cast's Duration, else the
spell's; any other effect takes its card's `duration`, the cast's Duration
instead when one is set (an upcast). A keyword sets no ttl.
*/
static u32 OwnDuration(Effect *effect)
{
  u32 own = CardStringHash(effect->def, HashStr("duration"));
  Card *spell = effect->variant ? FindSpell(effect->variant) : nil;
  return own ? own : spell ? SpellDuration(spell) : 0;
}

static u32 InitialTTL(Effect *effect)
{
  u32 duration = OwnDuration(effect);
  if (!duration) return 0;
  u32 cast = (u32)CastField(HashStr("Duration"));
  return (u32)TimeRounds(cast ? cast : duration);
}

// "7 rnd" in combat or below a minute; else whole minutes, hours or days,
// rounded up ("6 min", "1 hr")
void FormatTTL(u32 ttl, char *buf)
{
  u32 n = ttl;
  char *unit = " rnd";
  u32 minutes = (ttl + 9) / 10, hours = (minutes + 59) / 60;
  if (InCombat() || ttl < 10) {
  } else if (minutes < 60) {
    n = minutes, unit = " min";
  } else if (hours < 24) {
    n = hours, unit = " hr";
  } else {
    n = (hours + 23) / 24, unit = " day";
  }
  StrAppend(NumToString((i32)n, buf), buf + 15, unit);
}

// the row's right side: the ttl as time, read at each draw, or a keyword
typedef struct {
  View asView;
  Effect *effect;
} TTLView;

static void DrawTTLView(View *view)
{
  Effect *effect = ((TTLView*)view)->effect;
  char buf[16];
  char *text = buf;
  if (effect->ttl) FormatTTL(effect->ttl, buf);
  else text = GetString(OwnDuration(effect));
  FontInfo info;
  GetFontInfo(&info);
  SetColor(BLACK);
  MoveTo(view->bounds.right - (i16)TextWidth(text), view->bounds.top + info.ascent);
  Print(text);
}

static View *NewTTLView(Effect *effect)
{
  TTLView *ttl = Alloc(sizeof(TTLView));
  Rect size = {0, 0, (i16)TextWidth("000 min"), LineHeight()};  // rigid: the widest
  InitView((View*)ttl, &size, DrawTTLView, nil, nil, nil);
  ttl->effect = effect;
  return (View*)ttl;
}

static View *DurationRow(Effect *effect)
{
  HStack *row = NewHStack(0);
  HStackAdd(row, NewSpacer());
  HStackAdd(row, NewTTLView(effect));
  return (View*)row;
}

/*
(Re)build the row as this instance: the def's viewdef (its time left after
it, while it has a ttl); else its pools; else its duration on the right (the
ttl as time, or a keyword).
*/
static void BuildEffectView(Effect *effect)
{
  effect->view = nil;
  char *viewDef = CardCode(effect->def, hViewdef);
  if (!viewDef || effect->def == genericSpellDef) {
    if (HasPools(effect->def)) effect->view = PoolRow(effect, nil);
    else if (effect->ttl || OwnDuration(effect)) effect->view = DurationRow(effect);
    return;
  }
  void *prev = SetCurrentEntity(effect);
  HStack *row = BuildWidgetRow(nil, viewDef);
  SetCurrentEntity(prev);
  if (effect->ttl) {
    HStackAdd(row, (View*)NewLabelView(" "));
    HStackAdd(row, NewTTLView(effect));
  }
  effect->view = (View*)row;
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
  effect->ttl = InitialTTL(effect);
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

/*
Time passes (model.md "Durations"): every effect's ttl drops by `rounds`;
those reaching 0 end. A turn of yours in combat is 1; a short rest 600, a
long rest 4800.
*/
void PassTime(u32 rounds)
{
  u32 *ended = 0;
  for (u32 i = 0; i < NumActiveEffects(); i++) {
    Effect *e = ActiveEffectAt(i);
    if (!e->ttl || e->removing) continue;
    if (e->ttl <= rounds) VecPush(ended, e->id);
    else e->ttl -= rounds;
  }
  for (u32 i = 0; i < VecCount(ended); i++) {
    Effect *e = EffectById(ended[i]);
    if (e) RemoveEffectInstance(e);
  }
  FreeVec(ended);
  NotifyEffects();
}

// combat's end (model.md "Durations"): effects with under a minute left end;
// out of combat the clock stands still, so they'd outlast the fight
void EndShortEffects(void)
{
  u32 *ended = 0;
  for (u32 i = 0; i < NumActiveEffects(); i++) {
    Effect *e = ActiveEffectAt(i);
    if (e->ttl && e->ttl < 10 && !e->removing) VecPush(ended, e->id);
  }
  for (u32 i = 0; i < VecCount(ended); i++) {
    Effect *e = EffectById(ended[i]);
    if (e) RemoveEffectInstance(e);
  }
  FreeVec(ended);
  NotifyEffects();
}

// time ^SetDuration: Self's duration, as an effect's added one would be: a
// time sets its ttl, a keyword (Inf) none
void TrapSetDuration(CalcState *state)
{
  Assert(state->top >= 1);
  u32 time = (u32)state->stack[--state->top];
  Instance *self = SelfInstance();
  if (!self || self->def->type != 'E') return;
  self->ttl = (u32)TimeRounds(time);
  NotifyEffects();
}
