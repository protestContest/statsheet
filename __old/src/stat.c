#include "stat.h"
#include "kit/debug.h"
#include "kit/hardware.h"
#include "kit/hashmap.h"
#include "kit/math.h"
#include "kit/mem.h"
#include "kit/observe.h"
#include "kit/res.h"
#include "kit/str.h"
#include "kit/vec.h"
#include "prefix.h"
#include "traps.h"

typedef struct {
  u32 id;
  i32 value;
  i32 adj;
} SavedStat;

static HashMap statMap = EmptyHashMap;
static Stat *statList = 0;

static void StatUpdated(Stat *stat);

void AddStat(Stat *stat)
{
  VecPush(statList, *stat);
  HashMapSet(&statMap, stat->id, VecCount(statList)-1);
}

static u8 *MatchBracket(u8 *pc)
{
  u32 count = 0;
  while (*pc != opHalt) {
    if (*pc == opReturn) {
      if (count == 0) return pc+1;
      count--;
    } else if (*pc == opQuote) {
      count++;
    }
    pc++;
  }
  Assert(false);
  return 0;
}

static u8 *FindHalt(u8 *pc)
{
  while (*pc != opHalt) pc++;
  return pc;
}

static void InitCalcState(CalcState *state, Stat *stat)
{
  state->stat = stat;
  state->callTop = 0;
  state->top = 0;
  state->pc = stat->calc;
}

void CalcStat(Stat *stat)
{
  CalcState state;
  if (!stat->calc) return;

  InitCalcState(&state, stat);

  Stat **modified = 0;

  while (*state.pc != opHalt) {
    if (IsDigit(*state.pc)) {
      Assert(state.top < ArrayCount(state.stack));
      i32 n = *state.pc - '0';
      state.pc++;
      while (IsDigit(*state.pc)) {
        n = n*10 + *state.pc - '0';
        state.pc++;
      }
      state.stack[state.top++] = n;
      continue;
    }
    if (IsAlpha(*state.pc)) {
      u8 *start = state.pc;
      u32 index;
      Assert(state.top < ArrayCount(state.stack));
      while (IsAlpha(*state.pc) || IsDigit(*state.pc)) state.pc++;
      u32 hash = Hash(start, state.pc-start);
      Assert(HashMapFetch(&statMap, hash, &index));
      Stat *s = &statList[index];
      state.stack[state.top++] = s->value;
      continue;
    }
    if (*state.pc == opTrap) {
      state.pc++;
      u8 *start = state.pc;
      while (IsAlpha(*state.pc) || IsDigit(*state.pc)) state.pc++;
      u32 trapNum = Hash(start, state.pc-start);
      DoTrap(trapNum, &state);
      continue;
    }
    switch (*state.pc++) {
    case opNoop:
      break;
    case opAdd:
      Assert(state.top >= 2);
      state.stack[state.top-2] = state.stack[state.top-2] + state.stack[state.top-1];
      state.top--;
      break;
    case opSub:
      Assert(state.top >= 2);
      state.stack[state.top-2] = state.stack[state.top-2] - state.stack[state.top-1];
      state.top--;
      break;
    case opMul:
      Assert(state.top >= 2);
      state.stack[state.top-2] = state.stack[state.top-2] * state.stack[state.top-1];
      state.top--;
      break;
    case opDiv:
      Assert(state.top >= 2);
      state.stack[state.top-2] = state.stack[state.top-2] / state.stack[state.top-1];
      state.top--;
      break;
    case opRem:
      Assert(state.top >= 2);
      state.stack[state.top-2] = state.stack[state.top-2] % state.stack[state.top-1];
      state.top--;
      break;
    case opAnd:
      Assert(state.top >= 2);
      state.stack[state.top-2] = state.stack[state.top-2] & state.stack[state.top-1];
      state.top--;
      break;
    case opOr:
      Assert(state.top >= 2);
      state.stack[state.top-2] = state.stack[state.top-2] | state.stack[state.top-1];
      state.top--;
      break;
    case opNot:
      Assert(state.top >= 1);
      state.stack[state.top-1] = ~state.stack[state.top-1];
      break;
    case opGuard: {
      Assert(state.top >= 2);
      u8 *quote = (u8*)state.stack[--state.top];
      if (state.stack[--state.top]) {
        state.pc = quote;
      }
      break;
    }
    case opEq:
      Assert(state.top >= 2);
      state.stack[state.top-2] = (state.stack[state.top-2] == state.stack[state.top-1]) ? 1 : 0;
      state.top--;
      break;
    case opLt:
      Assert(state.top >= 2);
      state.stack[state.top-2] = (state.stack[state.top-2] < state.stack[state.top-1]) ? 1 : 0;
      state.top--;
      break;
    case opGt:
      Assert(state.top >= 2);
      state.stack[state.top-2] = (state.stack[state.top-2] > state.stack[state.top-1]) ? 1 : 0;
      state.top--;
      break;
    case opQuote:
      Assert(state.top < ArrayCount(state.stack));
      state.stack[state.top++] = (i32)state.pc;
      state.pc = MatchBracket(state.pc);
      break;
    case opReturn:
      if (state.callTop == 0) {
        state.pc = FindHalt(state.pc);
      } else {
        state.pc = state.callStack[--state.callTop];
      }
      break;
    case opCall:
      Assert(state.top >= 1);
      if (*state.pc != opReturn) {
        Assert(state.callTop < ArrayCount(state.callStack));
        state.callStack[state.callTop++] = state.pc;
      }
      state.pc = (u8*)state.stack[--state.top];
      break;
    case opDup:
      Assert(state.top >= 1);
      Assert(state.top < ArrayCount(state.stack));
      state.stack[state.top] = state.stack[state.top-1];
      state.top++;
      break;
    case opDrop:
      Assert(state.top >= 1);
      state.top--;
      break;
    case opSwap: {
      Assert(state.top >= 2);
      i32 n = state.stack[state.top-1];
      state.stack[state.top-1] = state.stack[state.top-2];
      state.stack[state.top-2] = n;
      break;
    }
    case opRot: {
      Assert(state.top >= 3);
      i32 n = state.stack[state.top-3];
      state.stack[state.top-3] = state.stack[state.top-2];
      state.stack[state.top-2] = state.stack[state.top-1];
      state.stack[state.top-1] = n;
      break;
    }
    case opStr: {
      Assert(state.top < ArrayCount(state.stack));
      u8 *start = state.pc;
      while (*state.pc != opStr) state.pc++;
      state.stack[state.top++] = Hash(start, state.pc-start);
      state.pc++;
      break;
    }
    case opFetch: {
      u32 index;
      Assert(state.top >= 1);
      Assert(HashMapFetch(&statMap, state.stack[state.top-1], &index));
      Stat *s = &statList[index];
      state.stack[state.top-1] = s->value;
      break;
    }
    case opStore: {
      u32 index;
      Assert(state.top >= 2);
      Assert(HashMapFetch(&statMap, state.stack[--state.top], &index));
      Stat *s = &statList[index];
      s->value = state.stack[--state.top];
      VecPush(modified, s);
      break;
    }
    default:
      Assert(false);
    }
  }

  for (u32 i = 0; i < VecCount(modified); i++) {
    StatUpdated(modified[i]);
  }
  FreeVec(modified);

  Assert(state.top == 1);
  stat->value = state.stack[0] + stat->adj;
}

static SavedStat *GetSavedStat(u32 id, u32 numStats)
{
  SavedStat *saved = (SavedStat*)SAVE_DATA;
  for (u32 i = 0; i < numStats; i++) {
    if (saved[i].id == id) {
      return &saved[i];
    }
  }
  return 0;
}

void InitStats(void)
{
  u8 *statData = GetResource("Stats");
  u32 numStats = *((u32*)statData);
  statData += sizeof(u32);

  // set vec size to hold all stats, so it won't resize later
  VecMakeRoom(statList, numStats);

  for (u32 i = 0; i < numStats; i++) {
    u32 calcLen;
    Stat stat;
    Copy(statData, &stat.id, sizeof(u32));
    statData += sizeof(u32);
    Copy(statData, &calcLen, sizeof(u32));
    statData += sizeof(u32);
    stat.calc = statData;
    statData += calcLen;
    Copy(statData, &stat.numDeps, sizeof(u32));
    statData += sizeof(u32);
    stat.deps = (u32*)statData;
    statData += sizeof(u32)*stat.numDeps;
    stat.value = 0;
    stat.adj = 0;

    AddStat(&stat);
  }

  for (u32 i = 0; i < numStats; i++) {
    Stat *stat = &statList[i];
    SavedStat *saved = GetSavedStat(stat->id, numStats);
    if (saved) {
      stat->value = saved->value;
      stat->adj = saved->adj;
    } else {
      CalcStat(stat);
    }
  }
}

Stat *GetStat(char *name)
{
  return GetStatByID(Hash(name, StrLen(name)));
}

Stat *GetStatByID(u32 id)
{
  u32 index;
  if (HashMapFetch(&statMap, id, &index)) {
    return statList + index;
  }
  Error("Stat not found");
  return 0;
}

typedef struct StatList {
  Stat *stat;
  struct StatList *next;
} StatList;

static void UpdateStatRec(StatList *queue, StatList *end)
{
  Stat *stat = queue->stat;

  for (u32 i = 0; i < stat->numDeps; i++) {
    u32 depID = stat->deps[i];
    Stat *child = GetStatByID(depID);
    i32 oldValue = child->value;
    CalcStat(child);

    if (child->value != oldValue) {
      Notify(child, HashStr("STAT_CHANGED"));
      StatList *childNode = Alloc(sizeof(StatList));
      childNode->stat = child;
      childNode->next = 0;
      end->next = childNode;
      end = childNode;
    }
  }

  StatList *oldQueue = queue;
  queue = queue->next;
  Free(oldQueue);

  if (queue) {
    UpdateStatRec(queue, end);
  }
}

static void StatUpdated(Stat *stat)
{
  if (stat->numDeps > 0) {
    StatList *queue = Alloc(sizeof(StatList));
    queue->stat = stat;
    queue->next = 0;
    UpdateStatRec(queue, queue);
  }
}

void UpdateStat(Stat *stat, i32 value)
{
  if (stat->value == value) return;
  stat->value = value;
  StatUpdated(stat);
}

void SaveStats(void)
{
  SavedStat *cur = (SavedStat*)SAVE_DATA;
  for (u32 i = 0; i < VecCount(statList); i++) {
    cur->id = statList[i].id;
    cur->value = statList[i].value;
    cur->adj = statList[i].adj;
    cur++;
  }
}
