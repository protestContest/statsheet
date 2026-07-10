#include "calc.h"
#include "kit.h"
#include "traps.h"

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

void InitCalcState(CalcState *state)
{
  state->pc = 0;
  state->callTop = 0;
  state->top = 0;
  state->lists = 0;
  state->numMarks = 0;
  state->strings = 0;
}

i32 *GetList(CalcState *state, i32 id)
{
  Assert(id >= 0 && (u32)id < VecCount(state->lists));
  Assert(state->lists[id]);
  return state->lists[id];
}

u32 AddList(CalcState *state, i32 *list)
{
  VecPush(state->lists, list);
  return VecCount(state->lists) - 1;
}

i32 *ClaimList(CalcState *state, u32 id)
{
  i32 *list = GetList(state, id);
  state->lists[id] = 0;
  return list;
}

void OwnString(CalcState *state, char *str)
{
  VecPush(state->strings, str);
}

void FreeContext(CalcState *state)
{
  for (u32 i = 0; i < VecCount(state->lists); i++) {
    if (state->lists[i]) FreeVec(state->lists[i]);
  }
  FreeVec(state->lists);
  state->lists = 0;
  for (u32 i = 0; i < VecCount(state->strings); i++) {
    Free(state->strings[i]);
  }
  FreeVec(state->strings);
  state->strings = 0;
}

void ScanSymbols(u8 *code, SymbolFn fn, void *ctx)
{
  u8 *pc = code;
  while (*pc != opHalt) {
    if (*pc == opStr) {
      pc++;
      while (*pc != opStr && *pc != opHalt) pc++;
      if (*pc) pc++;
    } else if (*pc == opTrap) {
      pc++;
      while (IsAlpha(*pc) || IsDigit(*pc)) pc++;
    } else if (IsAlpha(*pc)) {
      u8 *start = pc;
      while (IsAlpha(*pc) || IsDigit(*pc)) pc++;
      fn(Hash(start, pc - start), ctx);
    } else {
      pc++;
    }
  }
}

// Evaluates a quoted expression in a fresh state and context, returning the
// single value it leaves. Used for widget bindings, evaluated per draw.
i32 EvalQuote(u8 *quote)
{
  CalcState state;
  InitCalcState(&state);
  state.pc = quote;
  Eval(&state);
  Assert(state.top == 1);
  i32 value = state.stack[0];
  FreeContext(&state);
  return value;
}

// as EvalQuote, for bindings that push two values
void EvalQuote2(u8 *quote, i32 *a, i32 *b)
{
  CalcState state;
  InitCalcState(&state);
  state.pc = quote;
  Eval(&state);
  Assert(state.top == 2);
  *a = state.stack[0];
  *b = state.stack[1];
  FreeContext(&state);
}

void Eval(CalcState *state)
{
  while (*state->pc != opHalt) {
    if (IsDigit(*state->pc)) {
      Assert(state->top < ArrayCount(state->stack));
      // accumulate unsigned: hash literals occupy the full 32-bit range
      u32 n = *state->pc - '0';
      state->pc++;
      while (IsDigit(*state->pc)) {
        n = n*10 + *state->pc - '0';
        state->pc++;
      }
      state->stack[state->top++] = (i32)n;
      continue;
    }
    if (IsAlpha(*state->pc)) {
      u8 *start = state->pc;
      Assert(state->top < ArrayCount(state->stack));
      while (IsAlpha(*state->pc) || IsDigit(*state->pc)) state->pc++;
      state->stack[state->top++] = CalcFetch(Hash(start, state->pc-start));
      continue;
    }
    if (*state->pc == opTrap) {
      state->pc++;
      u8 *start = state->pc;
      while (IsAlpha(*state->pc) || IsDigit(*state->pc)) state->pc++;
      u32 trapNum = Hash(start, state->pc-start);
      DoTrap(trapNum, state);
      continue;
    }
    switch (*state->pc++) {
    case opNoop:
      break;
    case opAdd:
      Assert(state->top >= 2);
      state->stack[state->top-2] = state->stack[state->top-2] + state->stack[state->top-1];
      state->top--;
      break;
    case opSub:
      Assert(state->top >= 2);
      state->stack[state->top-2] = state->stack[state->top-2] - state->stack[state->top-1];
      state->top--;
      break;
    case opMul:
      Assert(state->top >= 2);
      state->stack[state->top-2] = state->stack[state->top-2] * state->stack[state->top-1];
      state->top--;
      break;
    case opDiv:
      Assert(state->top >= 2);
      state->stack[state->top-2] = state->stack[state->top-2] / state->stack[state->top-1];
      state->top--;
      break;
    case opRem:
      Assert(state->top >= 2);
      state->stack[state->top-2] = state->stack[state->top-2] % state->stack[state->top-1];
      state->top--;
      break;
    case opAnd:
      Assert(state->top >= 2);
      state->stack[state->top-2] = state->stack[state->top-2] & state->stack[state->top-1];
      state->top--;
      break;
    case opOr:
      Assert(state->top >= 2);
      state->stack[state->top-2] = state->stack[state->top-2] | state->stack[state->top-1];
      state->top--;
      break;
    case opNot:
      Assert(state->top >= 1);
      state->stack[state->top-1] = ~state->stack[state->top-1];
      break;
    case opGuard: {
      Assert(state->top >= 2);
      u8 *quote = (u8*)state->stack[--state->top];
      if (state->stack[--state->top]) {
        state->pc = quote;
      }
      break;
    }
    case opEq:
      Assert(state->top >= 2);
      state->stack[state->top-2] = (state->stack[state->top-2] == state->stack[state->top-1]) ? 1 : 0;
      state->top--;
      break;
    case opLt:
      Assert(state->top >= 2);
      state->stack[state->top-2] = (state->stack[state->top-2] < state->stack[state->top-1]) ? 1 : 0;
      state->top--;
      break;
    case opGt:
      Assert(state->top >= 2);
      state->stack[state->top-2] = (state->stack[state->top-2] > state->stack[state->top-1]) ? 1 : 0;
      state->top--;
      break;
    case opQuote:
      Assert(state->top < ArrayCount(state->stack));
      state->stack[state->top++] = (i32)state->pc;
      state->pc = MatchBracket(state->pc);
      break;
    case opReturn:
      if (state->callTop == 0) {
        state->pc = FindHalt(state->pc);
      } else {
        state->pc = state->callStack[--state->callTop];
      }
      break;
    case opCall:
      Assert(state->top >= 1);
      if (*state->pc != opReturn) {
        Assert(state->callTop < ArrayCount(state->callStack));
        state->callStack[state->callTop++] = state->pc;
      }
      state->pc = (u8*)state->stack[--state->top];
      break;
    case opDup:
      Assert(state->top >= 1);
      Assert(state->top < ArrayCount(state->stack));
      state->stack[state->top] = state->stack[state->top-1];
      state->top++;
      break;
    case opDrop:
      Assert(state->top >= 1);
      state->top--;
      break;
    case opSwap: {
      Assert(state->top >= 2);
      i32 n = state->stack[state->top-1];
      state->stack[state->top-1] = state->stack[state->top-2];
      state->stack[state->top-2] = n;
      break;
    }
    case opRot: {
      Assert(state->top >= 3);
      i32 n = state->stack[state->top-3];
      state->stack[state->top-3] = state->stack[state->top-2];
      state->stack[state->top-2] = state->stack[state->top-1];
      state->stack[state->top-1] = n;
      break;
    }
    case opStr: {
      Assert(state->top < ArrayCount(state->stack));
      u8 *start = state->pc;
      while (*state->pc != opStr) state->pc++;
      state->stack[state->top++] = InternString((char*)start, state->pc - start);
      state->pc++;
      break;
    }
    case opLen: {
      Assert(state->top >= 1);
      i32 *list = GetList(state, state->stack[state->top-1]);
      state->stack[state->top-1] = VecCount(list);
      break;
    }
    case opFetch: {
      Assert(state->top >= 2);
      i32 index = state->stack[--state->top];
      i32 *list = GetList(state, state->stack[state->top-1]);
      Assert(index >= 0 && (u32)index < VecCount(list));
      state->stack[state->top-1] = list[index];
      break;
    }
    case opStore: {
      Assert(state->top >= 3);
      i32 value = state->stack[--state->top];
      i32 index = state->stack[--state->top];
      i32 *list = GetList(state, state->stack[--state->top]);
      Assert(index >= 0 && (u32)index < VecCount(list));
      list[index] = value;
      break;
    }
    case opList:
      Assert(state->numMarks < ArrayCount(state->listMarks));
      state->listMarks[state->numMarks++] = state->top;
      break;
    case opListEnd: {
      Assert(state->numMarks > 0);
      u32 mark = state->listMarks[--state->numMarks];
      Assert(state->top >= mark);
      i32 *list = 0;
      VecMakeRoom(list, 1);  // allocate even when empty; a null entry means claimed
      for (u32 i = mark; i < state->top; i++) {
        VecPush(list, state->stack[i]);
      }
      state->top = mark;
      Assert(state->top < ArrayCount(state->stack));
      state->stack[state->top++] = AddList(state, list);
      break;
    }
    default:
      Assert(false);
    }
  }
}
