#pragma once
#include "calc.h"

/*
The context chain (model.md "Context"): a stack of frames, each a set of
fields with fixed keys (Kind, Ability, Skill, DC, Spell, …; card authoring.md
§F.2) and a parent. Flows open frames — a roll, an attack, a cast — and
`key ^Context` reads the innermost value, walking up the parents (0 when no
frame sets it). A roll or cast frame also holds the marks (`^SetApplied`)
and the shared-question answers (`^Ask`), which last as long as it does.
*/

typedef struct Frame {
  struct Frame *parent;
  u32 *keys;     // vec, parallel to values
  i32 *values;
  u32 *marks;    // vec: set-only marks
  bool holdsMarks;  // a roll or cast frame
} Frame;

// a child of the current frame, made current; holdsMarks for a roll or cast
Frame *OpenFrame(bool holdsMarks);
void CloseFrame(Frame *frame);  // the current frame; its parent becomes current
Frame *CurrentFrame(void);
void SetField(Frame *frame, u32 key, i32 value);
i32 ContextField(u32 key);  // the innermost value, 0 when unset
// a field of the innermost cast's frame (0 when unset or outside a cast)
i32 CastField(u32 key);
void *FrameMark(void);        // the innermost frame, opaque
void *ParentFrameMark(void);  // its parent
bool ChainField(u32 key, i32 *value);
bool OuterCastOpen(void);  // a cast around the current one's frame
i32 AskShared(u32 key);  // a shared question's answer: up the chain, or asked now  // the innermost value of key up the chain
// the marks of the innermost roll or cast frame (none outside one)
void SetMark(u32 key);
bool HasMark(u32 key);
bool MarkedUpChain(u32 key);  // set on any frame up the chain (NoConcentration)

void TrapContext(CalcState *state);     // key ^Context -- value
void TrapSetApplied(CalcState *state);  // key ^SetApplied
void TrapApplied(CalcState *state);     // key ^Applied -- 0/1
void TrapAsk(CalcState *state);         // key ^Ask -- answer
void TrapSetContext(CalcState *state);      // value key ^SetContext
void TrapCaptureContext(CalcState *state);  // ^CaptureContext -- {key value …}
void TrapWithContext(CalcState *state);     // context quote ^WithContext
