#include "context.h"
#include "combat.h"
#include "kit.h"
#include "roll.h"
#include "ui.h"
#include "views.h"

static Frame *current = nil;

Frame *OpenFrame(bool holdsMarks)
{
  Frame *frame = Alloc(sizeof(Frame));
  frame->parent = current;
  frame->keys = 0;
  frame->values = 0;
  frame->marks = 0;
  frame->holdsMarks = holdsMarks;
  current = frame;
  return frame;
}

void CloseFrame(Frame *frame)
{
  Assert(frame == current);
  current = frame->parent;
  DropSaveNote(frame);
  FreeVec(frame->keys);
  FreeVec(frame->values);
  FreeVec(frame->marks);
  Free(frame);
}

Frame *CurrentFrame(void) { return current; }

void SetField(Frame *frame, u32 key, i32 value)
{
  for (u32 i = 0; i < VecCount(frame->keys); i++) {
    if (frame->keys[i] == key) { frame->values[i] = value; return; }
  }
  VecPush(frame->keys, key);
  VecPush(frame->values, value);
}

static bool FrameField(Frame *frame, u32 key, i32 *value)
{
  for (u32 i = 0; i < VecCount(frame->keys); i++) {
    if (frame->keys[i] == key) { *value = frame->values[i]; return true; }
  }
  return false;
}

i32 ContextField(u32 key)
{
  i32 value;
  if (key == HashStr("Combat")) return CombatField();  // always there
  for (Frame *f = current; f; f = f->parent) {
    if (FrameField(f, key, &value)) return value;
  }
  return 0;
}

// the innermost roll or cast frame, or nil outside one
static Frame *MarksFrame(void)
{
  for (Frame *f = current; f; f = f->parent) {
    if (f->holdsMarks) return f;
  }
  return nil;
}

#define Pop(state) ((state)->stack[--(state)->top])
#define Push(state, v) do { Assert((state)->top < ArrayCount((state)->stack)); \
  (state)->stack[(state)->top++] = (v); } while (0)

void TrapContext(CalcState *state)
{
  Assert(state->top >= 1);
  u32 key = (u32)Pop(state);
  Push(state, ContextField(key));
}

bool HasMark(u32 key)
{
  Frame *f = MarksFrame();
  for (u32 i = 0; f && i < VecCount(f->marks); i++) {
    if (f->marks[i] == key) return true;
  }
  return false;
}

bool MarkedUpChain(u32 key)
{
  for (Frame *f = current; f; f = f->parent) {
    for (u32 i = 0; i < VecCount(f->marks); i++) {
      if (f->marks[i] == key) return true;
    }
  }
  return false;
}

// set-only: marking twice is marking once
void SetMark(u32 key)
{
  Frame *f = MarksFrame();
  if (f && !HasMark(key)) VecPush(f->marks, key);
}

// key ^SetApplied: a set-only mark on the innermost roll or cast; outside
// one there's nothing to mark
void TrapSetApplied(CalcState *state)
{
  Assert(state->top >= 1);
  SetMark((u32)Pop(state));
}

void TrapApplied(CalcState *state)
{
  Assert(state->top >= 1);
  bool yes = MarkedUpChain((u32)Pop(state));
  Push(state, yes);
}

/*
The shared questions (model.md "Shared questions", guide §G.3): facts only the
table knows, asked the first time any rider in the roll needs one and
remembered on the roll's frame, so the player answers once. Answers come from
a fixed set; "None" answers 0.
*/
typedef struct {
  char *key;
  char *title;
  char *labels[17];
  char *values[17];  // nil: the answer 0
} Question;

static const Question questions[] = {
  { "ReliesOn", "Does the check rely on...",
    {"Sight", "Hearing", "Both", "Neither"},
    {"Sight", "Hearing", "Both", "Neither"} },
  { "SaveSource", "The save is against...",
    {"A spell", "Other magic", "Nothing magical"},
    {"Spell", "Magic", "Nonmagical"} },
  { "SaveCondition", "Does the save impose or end...",
    {"No condition", "Blinded", "Charmed", "Deafened", "Exhaustion", "Frightened",
     "Grappled", "Incapacitated", "Invisible", "Paralyzed", "Petrified", "Poisoned",
     "Prone", "Restrained", "Stunned", "Unconscious"},
    {nil, "Blinded", "Charmed", "Deafened", "Exhaustion", "Frightened",
     "Grappled", "Incapacitated", "Invisible", "Paralyzed", "Petrified", "Poisoned",
     "Prone", "Restrained", "Stunned", "Unconscious"} },
  { "DamageType", "The damage type is...",
    {"Untyped", "Acid", "Bludgeoning", "Cold", "Fire", "Force", "Lightning", "Necrotic",
     "Piercing", "Poison", "Psychic", "Radiant", "Slashing", "Thunder"},
    {nil, "Acid", "Bludgeoning", "Cold", "Fire", "Force", "Lightning", "Necrotic",
     "Piercing", "Poison", "Psychic", "Radiant", "Slashing", "Thunder"} },
  { "DamageSource", "The damage is from...",
    {"A spell", "Other magic", "Nothing magical"},
    {"Spell", "Magic", "Nonmagical"} },
  { "DamageAttack", "Was it an attack?",
    {"Melee", "Ranged", "No"},
    {"Melee", "Ranged", nil} },
};

// key ^Ask -- answer: the stored answer, or the question now (a dismissed
// question answers 0 and asks again next time)
i32 AskShared(u32 key)
{
  Frame *f = MarksFrame();
  i32 stored;
  // an answer anywhere up the chain counts: a caller that knows it sets it
  // (the Concentration save's `{"SaveCondition" 0} [ … ] ^WithContext`)
  for (Frame *g = current; g; g = g->parent) {
    if (FrameField(g, key, &stored)) return stored;
  }

  const Question *q = nil;
  for (u32 i = 0; i < ArrayCount(questions); i++) {
    if (HashStr(questions[i].key) == key) q = &questions[i];
  }
  AssertMsg(q, "unknown ^Ask question");
  MenuItem items[17] = {0};
  u32 n = 0;
  while (n < 17 && q->labels[n]) { items[n].label = q->labels[n]; n++; }
  Menu menu;
  InitMenuTitled(&menu, q->title, items, n);
  i32 pick = RunMenu(&menu);
  i32 answer = pick >= 0 && q->values[pick] ? (i32)HashStr(q->values[pick]) : 0;
  if (f && pick >= 0) SetField(f, key, answer);
  return answer;
}

void TrapAsk(CalcState *state)
{
  Assert(state->top >= 1);
  u32 key = (u32)Pop(state);
  Push(state, AskShared(key));
}

/*
A spell's own fields (model.md "Context"): the innermost cast's frame, the
innermost frame that holds Spell itself. ^SetContext writes a field there for
the effects the spell adds; it can't overwrite a flow's key. ^CaptureContext
returns that frame's Spell, CastLevel, Ability and Source as {key value …}
(a spell's own fields end with the cast), and ^WithContext runs a quote with a
captured frame pushed, sharing the stack.
*/
static Frame *CastFrame(void)
{
  i32 value;
  u32 spell = HashStr("Spell");
  for (Frame *f = current; f; f = f->parent) {
    if (FrameField(f, spell, &value)) return f;
  }
  return nil;
}

// the innermost value of key anywhere up the chain
bool ChainField(u32 key, i32 *value)
{
  for (Frame *f = current; f; f = f->parent) {
    if (FrameField(f, key, value)) return true;
  }
  return false;
}

// a cast open around the current one (Contingency paying for its stored
// spell): any frame above the innermost that names a Spell
bool OuterCastOpen(void)
{
  i32 v;
  for (Frame *f = current ? current->parent : nil; f; f = f->parent) {
    if (FrameField(f, HashStr("Spell"), &v)) return true;
  }
  return false;
}

// the innermost frame, and its parent, as opaque marks (combat.c's entries)
void *FrameMark(void) { return current; }
void *ParentFrameMark(void) { return current ? current->parent : nil; }

i32 CastField(u32 key)
{
  Frame *f = CastFrame();
  i32 value;
  return f && FrameField(f, key, &value) ? value : 0;
}

static const char *flowKeys[] = {
  "Kind", "Skill", "Ability", "Attack", "AttackKind", "AttackType", "Weapon",
  "DamageType", "DC", "Target", "HealSource", "Spell", "CastLevel", "Stored",
  "Source", "Rest", "Combat", "ReliesOn", "SaveSource", "SaveCondition",
  "DamageSource", "DamageAttack",
};

void TrapSetContext(CalcState *state)
{
  Assert(state->top >= 2);
  u32 key = (u32)Pop(state);
  i32 value = Pop(state);
  for (u32 i = 0; i < ArrayCount(flowKeys); i++) {
    AssertMsg(key != HashStr((char*)flowKeys[i]), "^SetContext can't set a flow's key");
  }
  Frame *f = CastFrame();
  if (f) SetField(f, key, value);
}

static const char *capturedKeys[] = {"Spell", "CastLevel", "Ability", "Source"};

void TrapCaptureContext(CalcState *state)
{
  Frame *f = CastFrame();
  i32 *list = 0;
  VecMakeRoom(list, 2*ArrayCount(capturedKeys));
  for (u32 i = 0; f && i < ArrayCount(capturedKeys); i++) {
    u32 key = HashStr((char*)capturedKeys[i]);
    i32 value;
    if (FrameField(f, key, &value)) { VecPush(list, (i32)key); VecPush(list, value); }
  }
  Push(state, (i32)AddList(state, list));
}

void TrapWithContext(CalcState *state)
{
  Assert(state->top >= 2);
  u8 *quote = (u8*)Pop(state);
  u32 id = (u32)Pop(state);
  Frame *frame = OpenFrame(true);
  i32 *fields = id ? GetList(state, id) : nil;
  for (u32 i = 0; i + 1 < VecCount(fields); i += 2) SetField(frame, (u32)fields[i], fields[i + 1]);
  CallQuote(state, quote);
  CloseFrame(frame);
}
