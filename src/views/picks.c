#include "kit.h"
#include "stats.h"
#include "ui.h"
#include "views.h"

/*
The pick traps (model.md "Choices and variants"): ^Choose and ^AbilityBumps
are pure dialogs that return the picks (cancel returns `current`), and
^ApplyStats / ^RevertStats apply or undo the stat/count pairs a pick
becomes, so a re-pick is revert, ask, store, apply.
*/

#define Pop(state) ((state)->stack[--(state)->top])
#define Push(state, v) do { Assert((state)->top < ArrayCount((state)->stack)); \
  (state)->stack[(state)->top++] = (v); } while (0)

static bool InValues(i32 *values, i32 v)
{
  for (u32 i = 0; i < VecCount(values); i++) {
    if (values[i] == v) return true;
  }
  return false;
}

/*
title {{value label [enabled]} …} max current ^Choose -- {values}: a
checklist of the options, up to max checked, starting from current (a list
of values, or 0); a current value no longer among the options is dropped.
An option with enabled 0 shows dimmed and can't be toggled (a skill you
already have). Done returns the checked values, [B] returns current.
*/
void TrapChoose(CalcState *state)
{
  Assert(state->top >= 4);
  i32 currentId = Pop(state);
  u32 max = (u32)Pop(state);
  i32 *options = GetList(state, (u32)Pop(state));
  u32 title = (u32)Pop(state);
  i32 *current = currentId ? GetList(state, (u32)currentId) : nil;

  u32 num = VecCount(options);
  char **labels = Alloc((num + 1) * sizeof(char*));
  bool *checked = Alloc((num + 1) * sizeof(bool));
  i32 *values = Alloc((num + 1) * sizeof(i32));
  bool *disabled = Alloc((num + 1) * sizeof(bool));
  for (u32 i = 0; i < num; i++) {
    i32 *opt = GetList(state, (u32)options[i]);
    Assert(VecCount(opt) >= 2);
    values[i] = opt[0];
    labels[i] = GetString((u32)opt[1]);
    checked[i] = InValues(current, opt[0]);
    disabled[i] = VecCount(opt) >= 3 && !opt[2];
  }
  if (RunMultiChoose(GetString(title), "", labels, num, max, checked, disabled)) {
    i32 *picks = 0;
    VecMakeRoom(picks, 1);
    for (u32 i = 0; i < num; i++) {
      if (checked[i]) VecPush(picks, values[i]);
    }
    Push(state, (i32)AddList(state, picks));
  } else {
    Push(state, currentId);
  }
  Free(labels);
  Free(checked);
  Free(values);
  Free(disabled);
}

// the base stat of an ability name ("STR" -> STRBase)
static Stat *BaseStat(u32 ability)
{
  char name[12];
  StrAppend(StrAppend(name, name + sizeof name - 1, GetString(ability)), name + sizeof name - 1, "Base");
  return GetStat(name);
}

static i32 PairAmount(i32 *pairs, u32 stat)
{
  for (u32 i = 0; i + 1 < VecCount(pairs); i += 2) {
    if ((u32)pairs[i] == stat) return pairs[i + 1];
  }
  return 0;
}

/*
abilities points perAbility cap current ^AbilityBumps -- {stat n …}: the
ability-increase dialog over the listed abilities ("STR"…), distributing
`points`, at most `perAbility` onto one, no base score above `cap`. current
holds the applied pairs ({"STRBase" 1}), so the rows start from the score
before them. Returns pairs on the base stats; [B] returns current.
*/
void TrapAbilityBumps(CalcState *state)
{
  Assert(state->top >= 5);
  i32 currentId = Pop(state);
  i16 cap = (i16)Pop(state);
  i16 perAbility = (i16)Pop(state);
  i16 points = (i16)Pop(state);
  i32 *abilities = GetList(state, (u32)Pop(state));
  i32 *current = currentId ? GetList(state, (u32)currentId) : nil;
  u32 n = VecCount(abilities);
  Stat **bases = Alloc(n * sizeof(Stat*));
  i16 *before = Alloc(n * sizeof(i16));
  i16 *start = Alloc(n * sizeof(i16));
  for (u32 i = 0; i < n; i++) {
    bases[i] = BaseStat((u32)abilities[i]);
    start[i] = (i16)StatEffective(bases[i]);
    before[i] = (i16)(start[i] - PairAmount(current, bases[i]->id));
  }
  i16 *bumps = Alloc(n * sizeof(i16));
  bool confirmed = RunAbilityBumps((u32*)abilities, before, start, n, points, perAbility, cap, bumps);
  if (confirmed) {
    i32 *pairs = 0;
    VecMakeRoom(pairs, 2);
    for (u32 i = 0; i < n; i++) {
      if (!bumps[i]) continue;
      VecPush(pairs, (i32)bases[i]->id);
      VecPush(pairs, bumps[i]);
    }
    Push(state, (i32)AddList(state, pairs));
  } else {
    Push(state, currentId);
  }
  Free(bases);
  Free(before);
  Free(start);
  Free(bumps);
}

// {stat n …} ^ApplyStats / ^RevertStats: add (or subtract) each n
static void ShiftStats(CalcState *state, i32 sign)
{
  Assert(state->top >= 1);
  i32 id = Pop(state);
  i32 *pairs = id ? GetList(state, (u32)id) : nil;
  for (u32 i = 0; i + 1 < VecCount(pairs); i += 2) {
    Stat *stat = GetStatByID((u32)pairs[i]);
    UpdateStat(stat, StatEffective(stat) + sign*pairs[i + 1]);
  }
}

void TrapApplyStats(CalcState *state)  { ShiftStats(state, 1); }
void TrapRevertStats(CalcState *state) { ShiftStats(state, -1); }

// title min max ^AskNumber -- n (-1 dismissed)
void TrapAskNumber(CalcState *state)
{
  Assert(state->top >= 3);
  i32 max = Pop(state), min = Pop(state);
  u32 title = (u32)Pop(state);
  Push(state, RunNumberPrompt(GetString(title), min, min, max));
}
