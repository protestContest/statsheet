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

u32 NumOfKind(u8 kind)
{
  u32 count = 0;
  for (u32 i = 0; i < VecCount(store); i++) {
    if (store[i]->def->type == kind) count++;
  }
  return count;
}

Instance *NthOfKind(u8 kind, u32 n)
{
  for (u32 i = 0; i < VecCount(store); i++) {
    if (store[i]->def->type != kind) continue;
    if (n-- == 0) return store[i];
  }
  Assert(false);
  return nil;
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

u32 CurrentSourceId(void)
{
  Instance *inst = InstanceForEntity(CurrentEntity());
  return inst ? inst->id : 0;
}

Instance *PlaceInstance(Card *def, u32 id, u32 variant, u32 source)
{
  Instance *inst = Alloc(sizeof(Instance));
  inst->def = def;
  inst->id = id;
  inst->variant = variant;
  inst->source = source;
  inst->flags = 0;
  inst->count = 1;
  inst->state = 0;
  inst->view = nil;
  inst->removing = false;
  for (u32 i = 0; i < def->numSlots; i++) {
    VecPush(inst->state, CardSlots(def)[i].value);
  }
  // in the store first: state and entity lookups treat membership as existence
  VecPush(store, inst);
  return inst;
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

bool PolicyMany(Card *def)
{
  return CardInt(def, hPolicy, 0) == 1;
}

char *InstanceLabel(Instance *inst)
{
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
    if (other->def == inst->def && other->variant == inst->variant) {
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
    if (store[i] == inst) { VecDelete(store, i); break; }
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
