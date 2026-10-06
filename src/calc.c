#include "calc.h"
#include "kit.h"
#include "traps.h"
#include "card.h"

// a reference's two characters ("card format.md", "Code") -> its entry
static i32 RefDigit(u8 c)
{
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return c - 'a' + 26;
  if (c >= '0' && c <= '9') return c - '0' + 52;
  if (c == '+') return 62;
  if (c == '/') return 63;
  return -1;
}

static bool RefEntry(u8 *ref, u8 *kind, u32 *hash)
{
  i32 hi = RefDigit(ref[0]), lo = hi < 0 ? -1 : RefDigit(ref[1]);
  return lo >= 0 && SymbolAt((u32)(hi * 64 + lo), kind, hash);
}

// Bracket matching skips string literals, so a "[" inside a string is text.
static u8 *MatchBracket(u8 *pc)
{
  u32 count = 0;
  while (*pc != opHalt) {
    if (*pc == opStr) {
      pc++;
      while (*pc != opHalt && *pc != opStr) pc++;
      if (*pc == opHalt) break;
    } else if (*pc == opReturn) {
      if (count == 0) return pc+1;
      count--;
    } else if (*pc == opQuote) {
      count++;
    }
    pc++;
  }
  AssertMsg(false, "unmatched [");
  return 0;
}

// scanning backwards from outside any string, quotes pair up the same way
static u8 *MatchPrevBracket(u8 *pc)
{
  u32 count = 0;
  while (*pc != opHalt) {
    if (*pc == opStr) {
      pc--;
      while (*pc != opHalt && *pc != opStr) pc--;
      if (*pc == opHalt) break;
    } else if (*pc == opQuote) {
      if (count == 0) return pc+1;
      count--;
    } else if (*pc == opReturn) {
      count++;
    }
    pc--;
  }
  AssertMsg(false, "unmatched ]");
  return 0;
}

// a quote value is the address just past its "[": anything else (a stat
// value, a list id) isn't code. Code lives in RAM or ROM (in the test build,
// anywhere above the null page).
#ifdef __TEST__
#define CodeAddress(a)  ((u32)(a) >= 0x10000)
#else
#define CodeAddress(a)  ((u32)(a) >= 0x02000000 && (u32)(a) < 0x0A000000)
#endif

static u8 *QuoteAt(i32 value)
{
  u8 *quote = (u8*)value;
  AssertMsg(CodeAddress(quote) && quote[-1] == opQuote, "not a quote");
  return quote;
}

static u8 *FindHalt(u8 *pc)
{
  while (*pc != opHalt) pc++;
  return pc;
}

/*
The flow context: one per flow chain. A flow opens it; nested flows inherit
it (depth counts the nesting); it frees when the outermost flow closes.
While one is open, InitCalcState attaches new evaluations to it — lists,
strings, and marks then live for the flow, which is what lets a roll's
callbacks share state (see statlang.md).
*/
static Context *flowCtx = nil;
static u32 flowDepth = 0;

static Context *NewContext(void)
{
  Context *ctx = Alloc(sizeof(Context));
  ctx->lists = 0;
  ctx->strings = 0;
  ctx->marks = 0;
  ctx->curSkill = ctx->curSave = ctx->curAttack = 0;
  ctx->curDamageType = ctx->rollSource = 0;
  // index 0 is reserved, never a list: the protocols read a 0 on the
  // stack as "no list" (a never-completed action's choices, a dialog's
  // cancel), so a real list must never be allocated id 0
  VecPush(ctx->lists, (i32*)0);
  return ctx;
}

static void DestroyContext(Context *ctx)
{
  for (u32 i = 0; i < VecCount(ctx->lists); i++) {
    if (ctx->lists[i]) FreeVec(ctx->lists[i]);
  }
  FreeVec(ctx->lists);
  for (u32 i = 0; i < VecCount(ctx->strings); i++) {
    Free(ctx->strings[i]);
  }
  FreeVec(ctx->strings);
  FreeVec(ctx->marks);
  Free(ctx);
}

void OpenFlowContext(void)
{
  if (flowDepth == 0) flowCtx = NewContext();
  flowDepth++;
}

void CloseFlowContext(void)
{
  Assert(flowDepth > 0);
  flowDepth--;
  if (flowDepth == 0) {
    DestroyContext(flowCtx);
    flowCtx = nil;
  }
}

static void InitState(CalcState *state, Context *ctx, bool owns)
{
  state->pc = 0;
  state->callTop = 0;
  state->top = 0;
  state->auxTop = 0;
  state->numMarks = 0;
  state->ctx = ctx;
  state->ownsCtx = owns;
}

void InitCalcState(CalcState *state)
{
  if (flowDepth > 0) InitState(state, flowCtx, false);
  else InitState(state, NewContext(), true);
}

void InitPrivateCalcState(CalcState *state)
{
  InitState(state, NewContext(), true);
}

i32 *GetList(CalcState *state, i32 id)
{
  Assert(id >= 0 && (u32)id < VecCount(state->ctx->lists));
  Assert(state->ctx->lists[id]);
  return state->ctx->lists[id];
}

u32 AddList(CalcState *state, i32 *list)
{
  VecPush(state->ctx->lists, list);
  return VecCount(state->ctx->lists) - 1;
}

i32 *ClaimList(CalcState *state, u32 id)
{
  i32 *list = GetList(state, id);
  state->ctx->lists[id] = 0;
  return list;
}

void SetList(CalcState *state, u32 id, i32 *list)
{
  Assert(id < VecCount(state->ctx->lists));
  state->ctx->lists[id] = list;
}

void OwnString(CalcState *state, char *str)
{
  VecPush(state->ctx->strings, str);
}

bool IsMarked(CalcState *state, u32 key)
{
  u32 *marks = state->ctx->marks;
  for (u32 i = 0; i < VecCount(marks); i++) {
    if (marks[i] == key) return true;
  }
  return false;
}

void SetMark(CalcState *state, u32 key)
{
  if (!IsMarked(state, key)) VecPush(state->ctx->marks, key);
}

// the typed roll context lives in the open flow: the C flows park it, the
// typed reads see it (design.md "Roll context")
void ParkCurSkill(i32 hash)      { Assert(flowDepth > 0); flowCtx->curSkill = hash; }
void ParkCurSave(i32 hash)       { Assert(flowDepth > 0); flowCtx->curSave = hash; }
void ParkCurAttack(i32 hash)     { Assert(flowDepth > 0); flowCtx->curAttack = hash; }
void ParkCurDamageType(i32 hash) { Assert(flowDepth > 0); flowCtx->curDamageType = hash; }

// only the entry stamps: a rider continuation joins a stamped flow and must
// not restamp it (0 stays a legitimate sheet-owned source)
void StampRollSource(i32 id)
{
  Assert(flowDepth > 0);
  if (!flowCtx->rollSource) flowCtx->rollSource = id;
}

void FreeContext(CalcState *state)
{
  if (state->ownsCtx) DestroyContext(state->ctx);
  state->ctx = nil;
}

void ScanSymbols(u8 *code, SymbolFn fn, void *ctx)
{
  if (!code) return;  // a viewdef-less card observes nothing
  u8 *pc = code;
  while (*pc != opHalt) {
    if (*pc == opStr) {
      pc++;
      while (*pc != opStr && *pc != opHalt) pc++;
      if (*pc) pc++;
    } else if (*pc == opRef) {
      u8 kind;
      u32 hash;
      if (pc[1] && RefEntry(pc + 1, &kind, &hash) && kind == SYMBOL_STAT) fn(hash, ctx);
      pc += pc[1] && pc[2] ? 3 : 1;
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
  InitPrivateCalcState(&state);  // bindings never see flow state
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
  InitPrivateCalcState(&state);
  state.pc = quote;
  Eval(&state);
  Assert(state.top == 2);
  *a = state.stack[0];
  *b = state.stack[1];
  FreeContext(&state);
}

// the code pointer the innermost Eval started at — an exact card
// attribute/hook code start, which the crash path reverse-maps to a
// Card.attr name (calc.h). Save/restore nests: a trap that runs another
// card's code (a roll callback) sets and restores its own.
static u8 *g_evalEntry = 0;
u8 *CurrentEvalCode(void) { return g_evalEntry; }

void Eval(CalcState *state)
{
  u8 *prevEntry = g_evalEntry;
  g_evalEntry = state->pc;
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
      // a bare symbol is always a stat; an unknown one is a hard error
      // (there is no variable table to shadow it — see statlang.md)
      state->stack[state->top++] = CalcFetch(Hash(start, state->pc-start));
      continue;
    }
    if (*state->pc == opRef) {
      // a trap, stat or string named by its symbol-table entry
      u8 kind;
      u32 hash;
      AssertMsg(RefEntry(state->pc + 1, &kind, &hash), "bad reference");
      state->pc += 3;
      if (kind == SYMBOL_TRAP) {
        DoTrap(hash, state);
      } else {
        Assert(state->top < ArrayCount(state->stack));
        state->stack[state->top++] = kind == SYMBOL_STAT ? CalcFetch(hash) : (i32)hash;
      }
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
    case '\n':   // authored card code joins continuation lines with
    case '\t':   // newlines; whitespace is all separator
    case '\r':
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
    // dividing by zero gives 0 (the BIOS would hang)
    case opDiv:
      Assert(state->top >= 2);
      state->stack[state->top-2] = state->stack[state->top-1] == 0 ? 0
          : state->stack[state->top-2] / state->stack[state->top-1];
      state->top--;
      break;
    case opRem:
      Assert(state->top >= 2);
      state->stack[state->top-2] = state->stack[state->top-1] == 0 ? 0
          : state->stack[state->top-2] % state->stack[state->top-1];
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
      u8 *quote = QuoteAt(state->stack[--state->top]);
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
      state->pc = QuoteAt(state->stack[--state->top]);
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
      while (*state->pc != opHalt && *state->pc != opStr) state->pc++;
      AssertMsg(*state->pc == opStr, "unterminated string");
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
    case opRecurse:
      // pc is past the '$'; scan from the '$' itself (skipped, not a bracket)
      // so the enclosing quote's own closing ']' is never miscounted
      state->pc = MatchPrevBracket(state->pc - 1);
      break;
    case opPush:
      Assert(state->top >= 1);
      Assert(state->auxTop < ArrayCount(state->aux));
      state->aux[state->auxTop++] = state->stack[--state->top];
      break;
    case opPop:
      Assert(state->auxTop >= 1);
      Assert(state->top < ArrayCount(state->stack));
      state->stack[state->top++] = state->aux[--state->auxTop];
      break;
    default:
      Assert(false);
    }
  }
  g_evalEntry = prevEntry;
}
