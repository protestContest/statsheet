#include "traps.h"
#include "kit/debug.h"
#include "kit/hashmap.h"
#include "kit/math.h"
#include "kit/mem.h"
#include "kit/res.h"
#include "kit/str.h"
#include "ui.h"

static void TrapRoll(CalcState *state);
static void TrapAlert(CalcState *state);

typedef void (*TrapFn)(CalcState *state);
typedef struct {
  char *name;
  TrapFn fn;
} TrapDef;

static TrapDef trapDefs[] = {
  {"Roll", TrapRoll},
  {"Alert", TrapAlert},
};

static HashMap trapMap = EmptyHashMap;

void InitTraps(void)
{
  for (u32 i = 0; i < ArrayCount(trapDefs); i++) {
    u32 hash = HashStr(trapDefs[i].name);
    HashMapSet(&trapMap, hash, i);
  }
}

void DoTrap(u32 trapNum, CalcState *state)
{
  u32 index;
  Assert(HashMapFetch(&trapMap, trapNum, &index));
  trapDefs[index].fn(state);
}

static void TrapRoll(CalcState *state)
{
  Assert(state->top >= 2);
  u32 dieType = state->stack[--state->top];
  u32 dieNum = state->stack[--state->top];
  i32 sum = 0;
  for (u32 i = 0; i < dieNum; i++) {
    sum += RandomBetween(0, dieType) + 1;
  }
  state->stack[state->top++] = sum;
}

static void TrapAlert(CalcState *state)
{
  Assert(state->top >= 1);
  char *fmt = GetString(state->stack[--state->top]);
  u32 numItems = 0;
  u32 fmtLen = 0;
  for (char *cur = fmt; *cur != 0; cur++) {
    if (*cur == '%') {
      cur++;
      numItems++;
    } else {
      fmtLen++;
    }
  }

  Assert(state->top >= numItems);
  u32 firstItem = state->top - numItems;
  u32 itemsLen = 0;
  for (u32 i = 0; i < numItems; i++) {
    itemsLen += NumDigits(state->stack[firstItem+i], 10);
  }

  char *msg = Alloc(fmtLen + itemsLen + 1);
  u32 item = firstItem;
  for (char *src = fmt, *dst = msg; *src != 0; src++) {
    if (*src == '%') {
      src++;
      u32 num = state->stack[item++];
      NumToString(num, dst);
      dst += NumDigits(num, 10);
    } else {
      *dst = *src;
      dst++;
    }
  }
  msg[fmtLen + itemsLen] = 0;
  state->top -= numItems;

  Alert(msg);
  Free(msg);
}
