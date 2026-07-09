#include "hooks.h"
#include "kit.h"

typedef struct {
  u32 hookId;
  u8 *code;
} HookEntry;

static HookEntry *hooks = 0;  // vec; scanned linearly per fire

void RegisterHook(char *name, char *code)
{
  HookEntry entry;
  entry.hookId = HashStr(name);
  entry.code = (u8*)code;
  VecPush(hooks, entry);
}

void UnregisterHook(char *name, char *code)
{
  u32 hookId = HashStr(name);
  for (u32 i = 0; i < VecCount(hooks); i++) {
    if (hooks[i].hookId == hookId && hooks[i].code == (u8*)code) {
      VecDelete(hooks, i);
      return;
    }
  }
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
