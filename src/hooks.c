#include "hooks.h"
#include "calc.h"
#include "kit.h"

typedef struct {
  u32 hookId;
  u8 *code;
  void *owner;  // the registering entity; current while its callback runs
} HookEntry;

static HookEntry *hooks = 0;  // vec; scanned linearly per fire
static void *curOwner = nil;
static void *curEntity = nil;

void *HookOwner(void)
{
  return curOwner;
}

/*
The current entity: the card whose code is running. Runners set it
explicitly around lifecycle expressions and widget bindings; hook firing
supplies the callback's owner. It's what the entity traps (^State, ^Hook)
resolve against.
*/
void *SetCurrentEntity(void *entity)
{
  void *prev = curEntity;
  curEntity = entity;
  return prev;
}

void *CurrentEntity(void)
{
  return curEntity ? curEntity : curOwner;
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
Firing snapshots the matching callbacks first, so a callback may register or
unregister hooks — an effect removing itself mid-fire — without corrupting
the iteration.
*/
#define maxFire 16

static u32 SnapshotHooks(u32 hookId, HookEntry snap[])
{
  u32 n = 0;
  for (u32 i = 0; i < VecCount(hooks) && n < maxFire; i++) {
    if (hooks[i].hookId == hookId) snap[n++] = hooks[i];
  }
  return n;
}

// scope-window registration: register/unregister a card def's hooks for one
// scope, owned by the instance. The runtime calls these at the window's
// open/close edges, so the live hook set is a pure function of def + flags.
void RegisterCardHooks(Card *def, u8 scope, void *owner)
{
  for (u32 i = 0; i < def->numHooks; i++) {
    if (CardHooks(def)[i].scope == scope) {
      RegisterOwnedHookId(CardHooks(def)[i].name, (u8*)CardHookCode(def, i), owner);
    }
  }
}

void UnregisterCardHooks(Card *def, u8 scope, void *owner)
{
  for (u32 i = 0; i < def->numHooks; i++) {
    if (CardHooks(def)[i].scope == scope) {
      UnregisterOwnedHookId(CardHooks(def)[i].name, (u8*)CardHookCode(def, i), owner);
    }
  }
}

// removes every hook the owner registered, across all scopes — the blanket
// teardown at removal (also catches any manual ^Hook the instance owns)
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
    if (hooks[i].hookId == hookId) {
      HookSnap entry = {hooks[i].code, hooks[i].owner};
      VecPush(snap, entry);
    }
  }
  return snap;
}

static void FireArgs(char *name, i32 *args, u32 numArgs)
{
  HookEntry snap[maxFire];
  u32 count = SnapshotHooks(HashStr(name), snap);
  for (u32 n = 0; n < count; n++) {
    CalcState state;
    InitCalcState(&state);
    for (u32 i = 0; i < numArgs; i++) {
      state.stack[state.top++] = args[i];
    }
    state.pc = snap[n].code;
    void *prevOwner = curOwner;
    curOwner = snap[n].owner;
    Eval(&state);
    curOwner = prevOwner;
    Assert(state.top == 0);
    FreeContext(&state);
  }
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

// removes every entry of the hook the owner registered — how ^Unhook
// closes a window without holding a handle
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

/*
Manual registration, for windows narrower than a card's assignment (see
design.md "Cards"): lifecycle expressions bracket the window — a spell's
listattacks offer from onprepare to onunprepare, armor's stealth preroll
from onequip to onunequip. The current entity owns the registration.
*/

// <quote> <"name"> ^Hook
void TrapHook(CalcState *state)
{
  Assert(state->top >= 2);
  u32 hookId = (u32)state->stack[--state->top];
  u8 *code = (u8*)state->stack[--state->top];
  void *owner = CurrentEntity();
  Assert(owner);
  RegisterOwnedHookId(hookId, code, owner);
}

// <"name"> ^Unhook: drops every entry of the name the entity owns
void TrapUnhook(CalcState *state)
{
  Assert(state->top >= 1);
  u32 hookId = (u32)state->stack[--state->top];
  void *owner = CurrentEntity();
  Assert(owner);
  UnregisterOwnedById(hookId, owner);
}
