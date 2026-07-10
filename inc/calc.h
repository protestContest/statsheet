#pragma once

typedef enum {
  opHalt = 0,
  opNoop = ' ',
  opAdd = '+',
  opSub = '-',
  opMul = '*',
  opDiv = '/',
  opRem = '%',
  opAnd = '&',
  opOr = '|',
  opNot = '~',
  opGuard = '?',
  opEq = '=',
  opLt = '<',
  opGt = '>',
  opQuote = '[',
  opReturn = ']',
  opCall = '.',
  opDup = ':',
  opDrop = '_',
  opSwap = '\\',
  opRot = ';',
  opStr = '"',
  opFetch = '@',
  opStore = '!',
  opTrap = '^',
  opLen = '#',
  opList = '{',
  opListEnd = '}',
} OpCode;

typedef struct {
  u8 *pc;
  u8 *callStack[256];
  i32 stack[256];
  u32 callTop;
  u32 top;
  i32 **lists;        // the list table: vec of vecs, a list's ID is its index
  u32 listMarks[16];  // stack depth at each open `{`
  u32 numMarks;
  char **strings;     // arena: display strings owned by the context (^Format)
} CalcState;

void InitCalcState(CalcState *state);
void Eval(CalcState *state);
i32 EvalQuote(u8 *quote);
void EvalQuote2(u8 *quote, i32 *a, i32 *b);

// Calls fn for each symbol an expression references, including inside quotes
// (strings and trap names are skipped). Used to find an expression's stat
// dependencies, e.g. to observe them.
typedef void (*SymbolFn)(u32 id, void *ctx);
void ScanSymbols(u8 *code, SymbolFn fn, void *ctx);

/*
Lists live in the state's list table and are freed with it. A caller passes
lists in with AddList (an ownership transfer: don't use the vec's address
afterwards) and takes them back with ClaimList, which removes a list from the
table without copying. FreeContext frees everything still in the table.
*/
u32 AddList(CalcState *state, i32 *list);
i32 *ClaimList(CalcState *state, u32 id);
i32 *GetList(CalcState *state, i32 id);
void OwnString(CalcState *state, char *str);  // freed with the context
void FreeContext(CalcState *state);

/*
The interpreter is independent of what symbols mean: symbol references resolve
through this host-provided function, keyed by name hash. The stat module
implements it over the stat table. (Symbol writes are host effects and go
through a trap.)
*/
i32 CalcFetch(u32 id);
