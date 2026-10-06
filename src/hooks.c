#include "hooks.h"
#include "calc.h"
#include "kit.h"

typedef struct {
  u32 hookId;
  u8 *code;
  void *owner;  // the registering entity; current while its callback runs
} HookEntry;

static HookEntry *hooks = 0;  // vec; scanned linearly per fire
static void *curEntity = nil;

// the single-reactor filter (model.md "Instances"), installed by the
// instance store: `inert` reports an owner that doesn't react to this fire
// (not the oldest of its (name, variant) group, or leaving), decided when
// the fire begins; `leaving` reports an owner whose removal began since.
// nil = fire everything.
static bool (*ownerInert)(void *) = nil;
static bool (*ownerLeaving)(void *) = nil;

void SetHookOwnerFilter(bool (*inert)(void *), bool (*leaving)(void *))
{
  ownerInert = inert;
  ownerLeaving = leaving;
}

// The instance-id resolver (installed by the trap layer, which knows every
// kind): callbacks fire in their owners' instance-id order, whatever order
// they registered in (a save restores kinds in a fixed order, a session
// grants in play order — both fire the same way).
static u32 (*ownerIdFn)(void *owner) = nil;
void SetHookOwnerIdFn(u32 (*fn)(void *owner)) { ownerIdFn = fn; }
static u32 OwnerId(void *owner) { return owner && ownerIdFn ? ownerIdFn(owner) : 0; }

static bool OwnerInert(void *owner)
{
  return owner && ownerInert && ownerInert(owner);
}

static bool OwnerLeaving(void *owner)
{
  return owner && ownerLeaving && ownerLeaving(owner);
}

/*
The current entity (the model's Self): the instance whose code is running.
Every runner sets it around the code it runs (lifecycle expressions, widget
bindings, offer actions, hook callbacks) and restores the previous one
after, so it nests. It's what the entity traps (^State, ^SetState,
^Version) resolve against.
*/
void *SetCurrentEntity(void *entity)
{
  void *prev = curEntity;
  curEntity = entity;
  return prev;
}

void *CurrentEntity(void)
{
  return curEntity;
}

void RegisterOwnedHookId(u32 hookId, u8 *code, void *owner)
{
  HookEntry entry;
  entry.hookId = hookId;
  entry.code = code;
  entry.owner = owner;
  VecPush(hooks, entry);
}

void RegisterOwnedHook(char *name, char *code, void *owner)
{
  RegisterOwnedHookId(HashStr(name), (u8*)code, owner);
}

void RegisterHook(char *name, char *code)
{
  RegisterOwnedHook(name, code, nil);
}

/*
Firing snapshots the reacting callbacks first, so a callback may register
or unregister hooks — an effect removing itself mid-fire — without
corrupting the iteration, and the reactors are the ones chosen when the fire
began: when the oldest Exhaustion removes itself, the next one doesn't react
to the same fire. Before each callback runs, the snapshot entry is checked
against the live registrations: a callback whose owner was removed (or whose
window closed) by an earlier callback doesn't run.
*/
bool HookStillLive(u32 hookId, u8 *code, void *owner)
{
  for (u32 i = 0; i < VecCount(hooks); i++) {
    if (hooks[i].hookId == hookId && hooks[i].code == code
        && hooks[i].owner == owner) {
      return !OwnerLeaving(owner);
    }
  }
  return false;
}

static HookEntry *SnapshotHooks(u32 hookId)
{
  HookEntry *snap = 0;
  for (u32 i = 0; i < VecCount(hooks); i++) {
    if (hooks[i].hookId == hookId && !OwnerInert(hooks[i].owner)) VecPush(snap, hooks[i]);
  }
  // a stable insertion sort by owner id (snapshots are short)
  for (u32 i = 1; i < VecCount(snap); i++) {
    HookEntry e = snap[i];
    u32 id = OwnerId(e.owner);
    u32 j = i;
    while (j > 0 && OwnerId(snap[j-1].owner) > id) { snap[j] = snap[j-1]; j--; }
    snap[j] = e;
  }
  return snap;
}

// scope-window registration: register/unregister a card def's hooks for one
// scope, owned by the instance. The runtime calls these at the window's
// open/close edges, so the live hook set is a pure function of def + flags.
void RegisterCardHooks(Card *def, u8 scope, void *owner)
{
  for (u32 i = 0; i < def->numHooks; i++) {
    if (CardHooks(def)[i].scope == scope) {
      RegisterOwnedHookId(CardHookId(def, i), (u8*)CardHookCode(def, i), owner);
    }
  }
}

void UnregisterCardHooks(Card *def, u8 scope, void *owner)
{
  for (u32 i = 0; i < def->numHooks; i++) {
    if (CardHooks(def)[i].scope == scope) {
      UnregisterOwnedHookId(CardHookId(def, i), (u8*)CardHookCode(def, i), owner);
    }
  }
}

// removes every hook the owner registered, across all scopes — the blanket
// teardown at removal
void UnregisterAllOwned(void *owner)
{
  for (u32 i = VecCount(hooks); i > 0; i--) {
    if (hooks[i - 1].owner == owner) VecDelete(hooks, i - 1);
  }
}

HookSnap *SnapshotHookVec(u32 hookId)
{
  HookSnap *snap = 0;
  for (u32 i = 0; i < VecCount(hooks); i++) {
    if (hooks[i].hookId == hookId && !OwnerInert(hooks[i].owner)) {
      HookSnap entry = {hooks[i].code, hooks[i].owner};
      VecPush(snap, entry);
    }
  }
  for (u32 i = 1; i < VecCount(snap); i++) {  // owner-id order, as above
    HookSnap e = snap[i];
    u32 id = OwnerId(e.owner);
    u32 j = i;
    while (j > 0 && OwnerId(snap[j-1].owner) > id) { snap[j] = snap[j-1]; j--; }
    snap[j] = e;
  }
  return snap;
}

static void FireArgs(char *name, i32 *args, u32 numArgs)
{
  u32 hookId = HashStr(name);
  HookEntry *snap = SnapshotHooks(hookId);
  for (u32 n = 0; n < VecCount(snap); n++) {
    // skips removed owners and inert duplicates (the single reactor)
    if (!HookStillLive(hookId, snap[n].code, snap[n].owner)) continue;
    CalcState state;
    InitCalcState(&state);
    for (u32 i = 0; i < numArgs; i++) {
      state.stack[state.top++] = args[i];
    }
    state.pc = snap[n].code;
    void *prev = SetCurrentEntity(snap[n].owner);
    Eval(&state);
    SetCurrentEntity(prev);
    Assert(state.top == 0);
    Assert(state.auxTop == 0);
    FreeContext(&state);
  }
  FreeVec(snap);
}

void FireHook(char *name)
{
  FireArgs(name, nil, 0);
}

void FireHook1(char *name, i32 a)
{
  i32 args[1] = {a};
  FireArgs(name, args, 1);
}

void FireHook2(char *name, i32 a, i32 b)
{
  i32 args[2] = {a, b};
  FireArgs(name, args, 2);
}

// each predamage callback leaves one delta, unlike the other hooks; sum them
i32 FireDeltas(char *name, i32 a, i32 b)
{
  u32 hookId = HashStr(name);
  HookEntry *snap = SnapshotHooks(hookId);
  i32 sum = 0;
  for (u32 n = 0; n < VecCount(snap); n++) {
    if (!HookStillLive(hookId, snap[n].code, snap[n].owner)) continue;
    CalcState state;
    InitCalcState(&state);
    state.stack[state.top++] = a;
    state.stack[state.top++] = b;
    state.pc = snap[n].code;
    void *prev = SetCurrentEntity(snap[n].owner);
    Eval(&state);
    SetCurrentEntity(prev);
    Assert(state.top == 1);
    Assert(state.auxTop == 0);
    sum += state.stack[--state.top];
    FreeContext(&state);
  }
  FreeVec(snap);
  return sum;
}

// precise removal by (hookId, code, owner) — for callers that hold the hash
// (a spell's scoped hooks store the name hash, not the string)
void UnregisterOwnedHookId(u32 hookId, u8 *code, void *owner)
{
  for (u32 i = 0; i < VecCount(hooks); i++) {
    if (hooks[i].hookId == hookId && hooks[i].code == code
        && hooks[i].owner == owner) {
      VecDelete(hooks, i);
      return;
    }
  }
}

void UnregisterOwnedHook(char *name, char *code, void *owner)
{
  u32 hookId = HashStr(name);
  for (u32 i = 0; i < VecCount(hooks); i++) {
    if (hooks[i].hookId == hookId && hooks[i].code == (u8*)code
        && hooks[i].owner == owner) {
      VecDelete(hooks, i);
      return;
    }
  }
}

// removes every entry of the hook the owner registered — closing a
// window without holding a handle
void UnregisterOwnedById(u32 hookId, void *owner)
{
  for (u32 i = VecCount(hooks); i > 0; i--) {
    if (hooks[i - 1].hookId == hookId && hooks[i - 1].owner == owner) {
      VecDelete(hooks, i - 1);
    }
  }
}

void UnregisterHook(char *name, char *code)
{
  UnregisterOwnedHook(name, code, nil);
}

u32 NumHooks(u32 hookId)
{
  u32 count = 0;
  for (u32 i = 0; i < VecCount(hooks); i++) {
    if (hooks[i].hookId == hookId) count++;
  }
  return count;
}

u8 *GetHook(u32 hookId, u32 n)
{
  for (u32 i = 0; i < VecCount(hooks); i++) {
    if (hooks[i].hookId == hookId) {
      if (n == 0) return hooks[i].code;
      n--;
    }
  }
  Assert(false);
  return 0;
}

void *GetHookOwnerAt(u32 hookId, u32 n)
{
  for (u32 i = 0; i < VecCount(hooks); i++) {
    if (hooks[i].hookId == hookId) {
      if (n == 0) return hooks[i].owner;
      n--;
    }
  }
  Assert(false);
  return 0;
}
