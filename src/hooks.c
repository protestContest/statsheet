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

void *HookOwner(void)
{
  return curOwner;
}

void RegisterOwnedHook(char *name, char *code, void *owner)
{
  HookEntry entry;
  entry.hookId = HashStr(name);
  entry.code = (u8*)code;
  entry.owner = owner;
  VecPush(hooks, entry);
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
