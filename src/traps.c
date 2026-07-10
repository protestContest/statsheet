#include "traps.h"
#include "kit.h"
#include "ui.h"
#include "views.h"
#include "stats.h"

#define RequireArgs(state, n)  Assert((state)->top >= (n))
#define Pop(state)  ((state)->stack[--(state)->top])
#define Push(state, val) do {(state)->stack[(state)->top++] = (val);} while (0)

static void TrapAlert(CalcState *state);
static void TrapSet(CalcState *state);
static void TrapLabel(CalcState *state);
static void TrapSpacing(CalcState *state);
static void TrapCheck(CalcState *state);
static void TrapSpent(CalcState *state);
static void TrapCharges(CalcState *state);
static void TrapRand(CalcState *state);
static void TrapDismissModal(CalcState *state);

typedef void (*TrapFn)(CalcState *state);
typedef struct {
  char *name;
  TrapFn fn;
} TrapDef;

static TrapDef trapDefs[] = {
  {"Alert", TrapAlert},
  {"Set", TrapSet},
  {"Roll", TrapRoll},
  {"Reroll", TrapReroll},
  {"PickDie", TrapPickDie},
  {"Label", TrapLabel},
  {"Spacing", TrapSpacing},
  {"Check", TrapCheck},
  {"Spent", TrapSpent},
  {"Charges", TrapCharges},
  {"Rand", TrapRand},
  {"CastSpell", TrapCastSpell},
  {"CastLevel", TrapCastLevel},
  {"PrepareSpell", TrapPrepareSpell},
  {"SwapSpell", TrapSwapSpell},
  {"PreparedList", TrapPreparedList},
  {"PickSlots", TrapPickSlots},
  {"SlotOffers", TrapSlotOffers},
  {"ExpendCast", TrapExpendCast},
  {"SpellAttrs", TrapSpellAttrs},
  {"SpellSchool", TrapSpellSchool},
  {"SpellKnown", TrapSpellKnown},
  {"PickSpell", TrapPickSpell},
  {"Menu", TrapMenu},
  {"ToggleFlags", TrapToggleFlags},
  {"SetAdv", TrapSetAdv},
  {"SetDisadv", TrapSetDisadv},
  {"DismissModal", TrapDismissModal},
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

static void TrapAlert(CalcState *state)
{
  RequireArgs(state, 1);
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

  RequireArgs(state, numItems);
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

/*
Widget traps: each pops its arguments, builds a view, and pushes it. A
feature's view expression leaves its widgets on the stack, and the feature
row collects them (see BuildFeatureView).
*/

static void TrapLabel(CalcState *state)
{
  RequireArgs(state, 1);
  u32 strHash = Pop(state);
  LabelView *label = NewLabelView(GetString(strHash));
  Push(state, (i32)label);
}

static void TrapSpacing(CalcState *state)
{
  Push(state, (i32)NewSpacer());
}

// <binding quote> ^Check: a checkbox reflecting the quote's value
static void TrapCheck(CalcState *state)
{
  RequireArgs(state, 1);
  u8 *binding = (u8*)Pop(state);
  Push(state, (i32)NewCheckboxView(binding));
}

// <binding quote> ^Spent: a number dimmed by its paired toggle;
// the quote pushes (value, used)
static void TrapSpent(CalcState *state)
{
  RequireArgs(state, 1);
  u8 *binding = (u8*)Pop(state);
  Push(state, (i32)NewSpentView(binding));
}

// ^DismissModal: dismisses the modal the running expression was invoked
// over, once control returns to it. An action uses this before ^Reroll.
static void TrapDismissModal(CalcState *state)
{
  DismissModal();
}

// <binding quote> ^Charges: slot pips; the quote pushes (total, used)
static void TrapCharges(CalcState *state)
{
  RequireArgs(state, 1);
  u8 *binding = (u8*)Pop(state);
  Push(state, (i32)NewChargesView(binding));
}

// <n> ^Rand: a random roll, 1..n
static void TrapRand(CalcState *state)
{
  static bool seeded = false;
  RequireArgs(state, 1);
  i32 n = Pop(state);
  Assert(n > 0);
  if (!seeded) { SeedRandom(TickCount()); seeded = true; }
  Push(state, 1 + Random() % n);
}

// stores a value to a stat: <value> <name> ^Set
static void TrapSet(CalcState *state)
{
  RequireArgs(state, 2);
  u32 id = Pop(state);
  i32 value = Pop(state);
  UpdateStat(GetStatByID(id), value);
}
