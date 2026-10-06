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
  opRecurse = '$',
  opPush = '(',
  opPop = ')',
  opRef = '\'',  // a symbol-table reference: "'" and two characters
} OpCode;

/*
An evaluation context: the list table, the display-string arena (^Format),
the applied-mark set (^Applied/^SetApplied), and the typed roll context
(^CurSkill etc; design.md "Roll context"). Contexts
come in two scopes: eval-private (created and freed with one evaluation —
the default when no flow is open, and always for widget bindings and stat
calculations) and flow-shared (a flow such as the roll dialog opens one;
every evaluation inside attaches to it, nested flows inherit it, and it
frees when the outermost flow closes). See statlang.md "Flow contexts".
*/

typedef struct {
  i32 **lists;        // the list table: vec of vecs, a list's ID is its index
  char **strings;     // arena: display strings owned by the context (^Format)
  u32 *marks;         // vec: applied-mark keys (^Applied/^SetApplied)
  // typed roll context: each 0 when the flow never parked it
  i32 curSkill, curSave, curAttack, curDamageType, rollSource;
} Context;

typedef struct {
  u8 *pc;
  u8 *callStack[256];
  i32 stack[256];
  i32 aux[256];
  u32 callTop;
  u32 top;
  u32 auxTop;
  Context *ctx;
  bool ownsCtx;       // eval-private context, freed by FreeContext
  u32 listMarks[16];  // stack depth at each open `{`
  u32 numMarks;
} CalcState;

void InitCalcState(CalcState *state);         // attaches to the open flow, else private
void InitPrivateCalcState(CalcState *state);  // always eval-private (bindings, stat calcs)
void Eval(CalcState *state);
// the code start of the innermost running Eval, for crash diagnostics
// (the resolver maps it to a Card.attr); nil when no card code is running
u8 *CurrentEvalCode(void);
i32 EvalQuote(u8 *quote);
void EvalQuote2(u8 *quote, i32 *a, i32 *b);

// The flow context: OpenFlowContext creates one (or inherits the one in
// effect — one context per flow chain); CloseFlowContext frees it when the
// outermost flow closes.
void OpenFlowContext(void);
void CloseFlowContext(void);

// Applied marks in a state's context (^Applied/^SetApplied): the once-per-
// flow latch. IsMarked reads (false when never set), SetMark marks.
bool IsMarked(CalcState *state, u32 key);
void SetMark(CalcState *state, u32 key);

// Typed roll context: the C flows park it into the open flow before the
// roll runs, where the typed reads see it (design.md "Roll context").
// A flow must be open. StampRollSource stamps the initiating card only when
// unset — entries stamp, continuations inherit (0 = the sheet's own flow).
void ParkCurSkill(i32 hash);
void ParkCurSave(i32 hash);
void ParkCurAttack(i32 hash);
void ParkCurDamageType(i32 hash);
void StampRollSource(i32 id);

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
void SetList(CalcState *state, u32 id, i32 *list);  // write back after growth
void OwnString(CalcState *state, char *str);  // freed with the context
void FreeContext(CalcState *state);  // detaches; frees only an owned context

/*
The interpreter is independent of what symbols mean: symbol references resolve
through this host-provided function, keyed by name hash. The stat module
implements it over the stat table. (Symbol writes are host effects and go
through a trap.)
*/
i32 CalcFetch(u32 id);
