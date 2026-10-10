#include "instance.h"
#include "feature.h"
#include "effect.h"
#include "item.h"
#include "spells.h"
#include "hooks.h"
#include "views.h"

/*
The one instance store (model.md "Instances"). It owns the instances; each
kind's module adds them, runs their lifecycle code and removes them, and
reads the store filtered by kind.
*/

static Instance **store = 0;  // vec of stable pointers, in id order
static u32 storeVersion;      // bumps whenever store gains or loses one
static u32 nextId = 1;        // 0 is the sentinel; ids are never reused
static u32 hPolicy, hVariant;

// the hook firing filter: a store member reacts only when it isn't inert
// as the fire begins, and still isn't leaving when its turn comes
static bool OwnerInert(void *owner)
{
  Instance *inst = InstanceForEntity(owner);
  return inst && InstanceInert(inst);
}

static bool OwnerLeaving(void *owner)
{
  Instance *inst = InstanceForEntity(owner);
  return inst && inst->removing;
}

void InitInstances(void)
{
  hPolicy = HashStr("policy");
  hVariant = HashStr("variant");
  ClearInstances();
  SetHookOwnerFilter(OwnerInert, OwnerLeaving);
}

static void FreeInstance(Instance *inst)
{
  if (inst->view) DestroyView(inst->view);
  for (u32 i = 0; i < inst->def->numSlots; i++) {
    if (CardSlots(inst->def)[i].vtype == VALUE_LIST) FreeVec(SlotList(inst, i));
  }
  FreeVec(inst->state);
  Free(inst);
}

void ClearInstances(void)
{
  for (u32 i = 0; i < VecCount(store); i++) {
    UnregisterAllOwned(store[i]);
    FreeInstance(store[i]);
  }
  VecTrunc(store, 0);
  storeVersion++;
  nextId = 1;
}

u32 NewInstanceId(void) { return nextId++; }

u32 PeekNextInstanceId(void) { return nextId; }

void SetNextInstanceId(u32 next) { nextId = next; }

u32 NumInstances(void) { return VecCount(store); }

Instance *InstanceAt(u32 n)
{
  Assert(n < VecCount(store));
  return store[n];
}

// each kind's members in store order, rebuilt when the store has changed:
// the pages loop `i < NumOfKind; NthOfKind(i)`, which a scan made quadratic
static Instance **kindCache[4];
static u32 kindSeen[4];

static Instance **OfKind(u8 kind)
{
  u32 k = kind == 'F' ? 0 : kind == 'E' ? 1 : kind == 'S' ? 2 : 3;
  if (kindSeen[k] != storeVersion + 1) {
    VecTrunc(kindCache[k], 0);
    for (u32 i = 0; i < VecCount(store); i++) {
      if (store[i]->def->type == kind) VecPush(kindCache[k], store[i]);
    }
    kindSeen[k] = storeVersion + 1;  // +1: a fresh cache (0) is stale
  }
  return kindCache[k];
}

u32 NumOfKind(u8 kind) { return VecCount(OfKind(kind)); }

Instance *NthOfKind(u8 kind, u32 n)
{
  Instance **of = OfKind(kind);
  Assert(n < VecCount(of));
  return of[n];
}

Instance *InstanceById(u32 id)
{
  if (!id) return nil;
  for (u32 i = 0; i < VecCount(store); i++) {
    if (store[i]->id == id) return store[i]->removing ? nil : store[i];
  }
  return nil;
}

Instance *InstanceForEntity(void *entity)
{
  if (!entity) return nil;
  for (u32 i = 0; i < VecCount(store); i++) {
    if (store[i] == entity) return store[i];
  }
  return nil;
}

static SourceOverride sourceOverride;

SourceOverride OverrideSource(void *entity, u32 source)
{
  SourceOverride prev = sourceOverride;
  sourceOverride = (SourceOverride){entity, source};
  return prev;
}

void RestoreSource(SourceOverride prev)
{
  sourceOverride = prev;
}

u32 CurrentSourceId(void)
{
  if (sourceOverride.entity && sourceOverride.entity == CurrentEntity()) {
    return sourceOverride.source;
  }
  Instance *inst = SelfInstance();
  return inst ? inst->id : 0;
}

static Instance *MakeInstance(Card *def, u32 id, u32 variant, u32 source)
{
  Instance *inst = Alloc(sizeof(Instance));
  inst->def = def;
  inst->id = id;
  inst->variant = variant;
  inst->source = source;
  inst->level = 0;
  inst->time = 0;
  inst->price = 0;
  inst->ttl = 0;
  inst->flags = 0;
  inst->count = 1;
  inst->state = 0;
  inst->view = nil;
  inst->removing = false;
  for (u32 i = 0; i < def->numSlots; i++) {
    CardSlot *s = &CardSlots(def)[i];
    i32 *list = 0;  // a list slot holds its own copy of the elements
    if (s->vtype == VALUE_LIST) {
      for (i32 e = 0; e < s->value; e++) VecPush(list, ((i32*)((u8*)def + s->offset))[e]);
    }
    VecPush(inst->state, s->vtype == VALUE_LIST ? (i32)list
                       : s->vtype == VALUE_POOL ? 0 : s->value);
  }
  return inst;
}

// a pool slot holds the uses SPENT, so the uses left follow the max: one
// that rises (a use unlocked at level 3, PB going up) brings its uses at
// once. A pool starts full: nothing spent
void FillPools(Instance *inst)
{
  for (u32 i = 0; i < inst->def->numSlots; i++) {
    if (CardSlots(inst->def)[i].vtype == VALUE_POOL) inst->state[i] = 0;
  }
}

Instance *PlaceInstance(Card *def, u32 id, u32 variant, u32 source)
{
  Instance *inst = MakeInstance(def, id, variant, source);
  // in the store first: state and entity lookups treat membership as existence
  VecPush(store, inst);
  storeVersion++;
  FillPools(inst);
  return inst;
}

/*
A spell cast without knowing it (a scroll, a wand) runs as a temporary
instance: state at its defaults, outside the store, freed when the cast ends.
*/
static Instance **temps = 0;  // vec: one per such cast in progress

Instance *OpenTempInstance(Card *def)
{
  Instance *inst = MakeInstance(def, 0, 0, 0);
  VecPush(temps, inst);
  FillPools(inst);
  return inst;
}

void CloseTempInstance(Instance *inst)
{
  for (u32 i = 0; i < VecCount(temps); i++) {
    if (temps[i] == inst) { VecDelete(temps, i); break; }
  }
  UnregisterAllOwned(inst);
  FreeInstance(inst);
}

/*
Self as an instance. A spell's prepared-scope hooks are owned by its card, so
for a spell card the instance is the cast's temporary one, else the learned
one.
*/
Instance *SelfInstance(void)
{
  void *entity = CurrentEntity();
  Instance *inst = InstanceForEntity(entity);
  if (inst || !entity) return inst;
  for (u32 i = VecCount(temps); i > 0; i--) {
    if (temps[i - 1] == entity || (void*)temps[i - 1]->def == entity) return temps[i - 1];
  }
  for (u32 i = 0; i < VecCount(store); i++) {
    if ((void*)store[i]->def == entity && store[i]->def->type == 'S') return store[i];
  }
  return nil;
}

Instance *NewInstance(Card *def, u32 variant, u32 source)
{
  return PlaceInstance(def, NewInstanceId(), variant, source);
}

void RunInstanceCode(Instance *inst, char *code)
{
  if (!code) return;
  void *prev = SetCurrentEntity(inst);
  CalcState st;
  InitCalcState(&st);
  st.pc = (u8*)code;
  Eval(&st);
  Assert(st.top == 0);
  Assert(st.auxTop == 0);
  FreeContext(&st);
  SetCurrentEntity(prev);
}

bool RunInstanceUse(Instance *inst, char *code)
{
  if (!code) return false;
  void *prev = SetCurrentEntity(inst);
  CalcState st;
  InitCalcState(&st);
  st.pc = (u8*)code;
  Eval(&st);
  Assert(st.top == 1 && st.auxTop == 0);
  bool done = st.stack[0] != 0;
  st.top = 0;
  FreeContext(&st);
  SetCurrentEntity(prev);
  return done;
}

bool HasPools(Card *def)
{
  for (u32 i = 0; i < def->numSlots; i++) {
    if (CardSlots(def)[i].vtype == VALUE_POOL) return true;
  }
  return false;
}

bool PolicyMany(Card *def)
{
  return CardInt(def, hPolicy, 0) == 1;
}

// "Name (Variant)"; a feature granted at several levels reads by its level,
// "Feat (Level 4)"
char *InstanceLabel(Instance *inst)
{
  u32 n = 0;
  if (!inst->variant && inst->def->type == 'F' && inst->level
      && CardList(inst->def, HashStr("levels"), &n) && n > 1) {
    char buf[12] = "Level ";
    *NumToString(inst->level, buf + 6) = 0;
    return VariantLabel(inst->def->id, InternString(buf, StrLen(buf)));
  }
  return VariantLabel(inst->def->id, inst->variant);
}

u32 CardVariant(Card *def)
{
  return CardStringHash(def, hVariant);
}

char *VariantLabel(u32 nameHash, u32 variantHash)
{
  char *name = GetString(nameHash);
  char *variant = variantHash ? LookupString(variantHash) : nil;
  if (!variant) return name;
  char buf[96];
  char *e = buf;
  for (char *p = name; *p && e < buf + sizeof(buf) - 4; p++) *e++ = *p;
  *e++ = ' ';
  *e++ = '(';
  for (char *p = variant; *p && e < buf + sizeof(buf) - 2; p++) *e++ = *p;
  *e++ = ')';
  return GetString(InternString(buf, (u32)(e - buf)));
}

// a quote's single result, run as the instance
static i32 EvalAs(Instance *inst, u8 *code)
{
  void *prev = SetCurrentEntity(inst);
  CalcState st;
  InitCalcState(&st);
  st.pc = code;
  Eval(&st);
  Assert(st.top == 1 && st.auxTop == 0);
  i32 v = st.stack[0];
  st.top = 0;
  FreeContext(&st);
  SetCurrentEntity(prev);
  return v;
}

i32 *SlotList(Instance *inst, u32 slot)
{
  Assert(CardSlots(inst->def)[slot].vtype == VALUE_LIST);
  return (i32*)inst->state[slot];
}

void SetSlotList(Instance *inst, u32 slot, i32 *list)
{
  FreeVec(SlotList(inst, slot));
  inst->state[slot] = (i32)(VecCount(list) ? list : 0);
  if (!VecCount(list)) FreeVec(list);
}

i32 SlotIndex(Instance *inst, u32 nameHash)
{
  for (u32 n = 0; n < inst->def->numSlots; n++) {
    if (CardSlots(inst->def)[n].name == nameHash) return (i32)n;
  }
  return -1;
}

i32 PoolMax(Instance *inst, u32 slot)
{
  CardSlot *s = &CardSlots(inst->def)[slot];
  Assert(s->vtype == VALUE_POOL);
  i32 max = EvalAs(inst, (u8*)inst->def + s->offset);
  return max < 0 ? 0 : max;
}

// the uses left: the max less the uses spent
i32 PoolRemaining(Instance *inst, u32 slot)
{
  return Max(0, PoolMax(inst, slot) - inst->state[slot]);
}

void SetPoolRemaining(Instance *inst, u32 slot, i32 n)
{
  i32 max = PoolMax(inst, slot);
  inst->state[slot] = max - Max(0, Min(n, max));
  InstanceChanged(inst);
}

/*
Rests refill pools (model.md "State type: pool"): every pool whose reset is
in the mask regains its regain quote's amount (all of it without one),
capped at its max, each evaluated as its instance.
*/
void RefillPools(u32 resets)
{
  for (u32 i = 0; i < VecCount(store); i++) {
    Instance *inst = store[i];
    if (inst->removing) continue;
    for (u32 n = 0; n < inst->def->numSlots; n++) {
      CardSlot *s = &CardSlots(inst->def)[n];
      if (s->vtype != VALUE_POOL || !(resets & (1u << s->reset))) continue;
      i32 max = PoolMax(inst, n);
      i32 regain = s->value ? EvalAs(inst, (u8*)inst->def + s->value) : max;
      i32 left = PoolRemaining(inst, n);
      if (left < max) SetPoolRemaining(inst, n, left + Max(0, regain));
    }
  }
}

/*
A card's row is a pure function of its state and variant, so a change
rebuilds the row before the page relayouts and repaints — this is what lets
a state-bound ^Label (a Spell Scroll's spell name) refresh on edit.
*/
void InstanceChanged(Instance *inst)
{
  switch (inst->def->type) {
  case 'I': RebuildItemView(inst); NotifyItemState(); break;
  case 'F': RebuildFeatureView(inst); RefreshFeatureRow(inst); break;
  case 'E': RebuildEffectView(inst); NotifyEffectState(); break;
  }
  InvalidatePrepared();
}

i32 *InstanceSlot(Instance *inst, u32 nameHash)
{
  for (u32 n = 0; n < inst->def->numSlots; n++) {
    if (CardSlots(inst->def)[n].name == nameHash) return &inst->state[n];
  }
  return nil;
}

bool InstanceInert(Instance *inst)
{
  if (inst->removing) return true;
  for (u32 i = 0; i < VecCount(store); i++) {
    Instance *other = store[i];
    if (other->removing) continue;
    // a group is (name, variant), and a feature's level: each level of a
    // `levels` card is its own (its own setup rows and hooks)
    if (other->def == inst->def && other->variant == inst->variant && other->level == inst->level) {
      return other != inst;  // the oldest of the group reacts
    }
  }
  return false;
}

void RemoveInstance(Instance *inst)
{
  switch (inst->def->type) {
  case 'F': RemoveFeatureInstance(inst); break;
  case 'E': RemoveEffectInstance(inst); break;
  case 'I': RemoveItemInstance(inst); break;
  case 'S': RemoveSpellInstance(inst); break;
  default: Assert(false);
  }
}

void FinishRemove(Instance *inst)
{
  Assert(inst->removing);
  u32 id = inst->id;
  UnregisterAllOwned(inst);
  CascadeBySource(id);
  for (u32 i = 0; i < VecCount(store); i++) {
    if (store[i] == inst) { VecDelete(store, i); storeVersion++; break; }
  }
  FreeInstance(inst);
}

void CascadeBySource(u32 sourceId)
{
  if (!sourceId) return;
  for (bool more = true; more; ) {
    more = false;
    for (u32 i = 0; i < VecCount(store); i++) {
      if (store[i]->source == sourceId && !store[i]->removing) {
        RemoveInstance(store[i]);
        more = true;  // the store changed; rescan
        break;
      }
    }
  }
}
