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
} OpCode;

typedef struct {
  u32 id;
  i32 value;
  i32 adj;
  u8 *calc;
  u32 numDeps;
  u32 *deps;
} Stat;

typedef struct {
  Stat *stat;
  u8 *pc;
  u8 *callStack[256];
  i32 stack[256];
  u32 callTop;
  u32 top;
} CalcState;

void InitStats(void);
Stat *AllStats(void);
Stat *GetStat(char *name);
Stat *GetStatByID(u32 id);
i32 StatValue(char *name);

void UpdateStat(Stat *stat, i32 value);

void SaveStats(void);
