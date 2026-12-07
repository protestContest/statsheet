#include "hooks.h"
#include "calc.h"
#include "kit.h"
#include "card.h"
#include "instance.h"

typedef struct {
  u32 hookId;
  u8 *code;
  void *owner;  // the registering entity; current while its callback runs
} HookEntry;

static HookEntry *hooks = 0;  // vec; scanned linearly per fire
static void *curEntity = nil;

// the single-reactor filter (model.md "Instances"), installed by the
// instance store: `inert` reports an owner that doesn't react to this fire
// (not the oldest of its (name, variant) group, or leaving), decided when
// the fire begins; `leaving` reports an owner whose removal began since.
// nil = fire everything.
static bool (*ownerInert)(void *) = nil;
static bool (*ownerLeaving)(void *) = nil;

void SetHookOwnerFilter(bool (*inert)(void *), bool (*leaving)(void *))
{
  ownerInert = inert;
  ownerLeaving = leaving;
}

// The instance-id resolver (installed by the trap layer, which knows every
// kind): callbacks fire in their owners' instance-id order, whatever order
// they registered in (a save restores kinds in a fixed order, a session
// grants in play order — both fire the same way).
static u32 (*ownerIdFn)(void *owner) = nil;
void SetHookOwnerIdFn(u32 (*fn)(void *owner)) { ownerIdFn = fn; }
static u32 OwnerId(void *owner) { return owner && ownerIdFn ? ownerIdFn(owner) : 0; }

static bool OwnerInert(void *owner)
{
  return owner && ownerInert && ownerInert(owner);
}

static bool OwnerLeaving(void *owner)
{
  return owner && ownerLeaving && ownerLeaving(owner);
}

/*
The current entity (the model's Self): the instance whose code is running.
Every runner sets it around the code it runs (lifecycle expressions, widget
bindings, offer actions, hook callbacks) and restores the previous one
after, so it nests. It's what the entity traps (^State, ^SetState,
^Version) resolve against.
*/
void *SetCurrentEntity(void *entity)
{
  void *prev = curEntity;
  curEntity = entity;
  return prev;
}

void *CurrentEntity(void)
{
  return curEntity;
}

void RegisterOwnedHookId(u32 hookId, u8 *code, void *owner)
{
  HookEntry entry;
  entry.hookId = hookId;
  entry.code = code;
  entry.owner = owner;
  VecPush(hooks, entry);
}

void RegisterOwnedHook(char *name, char *code, void *owner)
{
  RegisterOwnedHookId(HashStr(name), (u8*)code, owner);
}

void RegisterHook(char *name, char *code)
{
  RegisterOwnedHook(name, code, nil);
}

/*
Firing snapshots the reacting callbacks first, so a callback may register
or unregister hooks — an effect removing itself mid-fire — without
corrupting the iteration, and the reactors are the ones chosen when the fire
began: when the oldest Exhaustion removes itself, the next one doesn't react
to the same fire. Before each callback runs, the snapshot entry is checked
against the live registrations: a callback whose owner was removed (or whose
window closed) by an earlier callback doesn't run.
*/
bool HookStillLive(u32 hookId, u8 *code, void *owner)
{
  for (u32 i = 0; i < VecCount(hooks); i++) {
    if (hooks[i].hookId == hookId && hooks[i].code == code
        && hooks[i].owner == owner) {
      return !OwnerLeaving(owner);
    }
  }
  return false;
}

/*
The time-based hooks run for every instance of a group (model.md
"Instances"), like lifecycle code: two Banes from two casters each count down
their own minute. The rules hooks (rolls, damage, casting, the lists) reach
only the oldest.
*/
static bool TimeHook(u32 hookId)
{
  static u32 ids[8];
  static const char *names[] = {
    "turn.start", "turn.end", "combat.start", "combat.end",
    "shortrest.start", "shortrest.end", "longrest.start", "longrest.end",
  };
  if (!ids[0]) for (u32 i = 0; i < ArrayCount(names); i++) ids[i] = HashStr((char*)names[i]);
  for (u32 i = 0; i < ArrayCount(ids); i++) if (ids[i] == hookId) return true;
  return false;
}

static bool Reacts(u32 hookId, void *owner)
{
  return TimeHook(hookId) ? !OwnerLeaving(owner) : !OwnerInert(owner);
}

static HookEntry *SnapshotHooks(u32 hookId)
{
  HookEntry *snap = 0;
  for (u32 i = 0; i < VecCount(hooks); i++) {
    if (hooks[i].hookId == hookId && Reacts(hookId, hooks[i].owner)) VecPush(snap, hooks[i]);
  }
  // a stable insertion sort by owner id (snapshots are short)
  for (u32 i = 1; i < VecCount(snap); i++) {
    HookEntry e = snap[i];
    u32 id = OwnerId(e.owner);
    u32 j = i;
    while (j > 0 && OwnerId(snap[j-1].owner) > id) { snap[j] = snap[j-1]; j--; }
    snap[j] = e;
  }
  return snap;
}

// scope-window registration: register/unregister a card def's hooks for one
// scope, owned by the instance. The runtime calls these at the window's
// open/close edges, so the live hook set is a pure function of def + flags.
#define MSG_HOOK 38  // inc/cardkeys.h: a msg.<name>, run only by ^Send

void RegisterCardHooks(Card *def, u8 scope, void *owner)
{
  for (u32 i = 0; i < def->numHooks; i++) {
    if (CardHooks(def)[i].scope == scope && CardHooks(def)[i].hook != MSG_HOOK) {
      RegisterOwnedHookId(CardHookId(def, i), (u8*)CardHookCode(def, i), owner);
    }
  }
}

void UnregisterCardHooks(Card *def, u8 scope, void *owner)
{
  for (u32 i = 0; i < def->numHooks; i++) {
    if (CardHooks(def)[i].scope == scope && CardHooks(def)[i].hook != MSG_HOOK) {
      UnregisterOwnedHookId(CardHookId(def, i), (u8*)CardHookCode(def, i), owner);
    }
  }
}

// removes every hook the owner registered, across all scopes — the blanket
// teardown at removal
void UnregisterAllOwned(void *owner)
{
  for (u32 i = VecCount(hooks); i > 0; i--) {
    if (hooks[i - 1].owner == owner) VecDelete(hooks, i - 1);
  }
}

HookSnap *SnapshotHookVec(u32 hookId)
{
  HookSnap *snap = 0;
  for (u32 i = 0; i < VecCount(hooks); i++) {
    if (hooks[i].hookId == hookId && Reacts(hookId, hooks[i].owner)) {
      HookSnap entry = {hooks[i].code, hooks[i].owner};
      VecPush(snap, entry);
    }
  }
  for (u32 i = 1; i < VecCount(snap); i++) {  // owner-id order, as above
    HookSnap e = snap[i];
    u32 id = OwnerId(e.owner);
    u32 j = i;
    while (j > 0 && OwnerId(snap[j-1].owner) > id) { snap[j] = snap[j-1]; j--; }
    snap[j] = e;
  }
  return snap;
}

// one snapshot entry, run with args; a callback that answers (result)
// leaves one value
static u32 running;
bool HookRunning(void) { return running > 0; }

static i32 RunEntry(HookEntry *e, i32 *args, u32 numArgs, bool result)
{
  running++;
  CalcState state;
  InitCalcState(&state);
  for (u32 i = 0; i < numArgs; i++) {
    state.stack[state.top++] = args[i];
  }
  state.pc = e->code;
  void *prev = SetCurrentEntity(e->owner);
  Eval(&state);
  SetCurrentEntity(prev);
  Assert(state.top == (result ? 1 : 0));
  Assert(state.auxTop == 0);
  i32 value = result ? state.stack[--state.top] : 0;
  FreeContext(&state);
  running--;
  return value;
}

/*
^Remind shows once per card per firing: the cards that reminded in the
innermost firing (a nested firing has its own).
*/
static u32 *reminded;
static bool firing;

bool RemindOnce(u32 card)
{
  if (!firing || !card) return true;
  for (u32 i = 0; i < VecCount(reminded); i++) if (reminded[i] == card) return false;
  VecPush(reminded, card);
  return true;
}

static void FireArgs(char *name, i32 *args, u32 numArgs)
{
  u32 hookId = HashStr(name);
  HookEntry *snap = SnapshotHooks(hookId);
  u32 *outerReminded = reminded;
  bool outerFiring = firing;
  reminded = 0;
  firing = true;
  for (u32 n = 0; n < VecCount(snap); n++) {
    // skips removed owners and inert duplicates (the single reactor)
    if (!HookStillLive(hookId, snap[n].code, snap[n].owner)) continue;
    RunEntry(&snap[n], args, numArgs, false);
  }
  FreeVec(reminded);
  reminded = outerReminded;
  firing = outerFiring;
  FreeVec(snap);
}

void FireHook(char *name)
{
  FireArgs(name, nil, 0);
}

void FireHook1(char *name, i32 a)
{
  i32 args[1] = {a};
  FireArgs(name, args, 1);
}

void FireHook2(char *name, i32 a, i32 b)
{
  i32 args[2] = {a, b};
  FireArgs(name, args, 2);
}

i32 FireDeltas(char *name, i32 *args, u32 numArgs)
{
  u32 hookId = HashStr(name);
  HookEntry *snap = SnapshotHooks(hookId);
  i32 sum = 0;
  for (u32 n = 0; n < VecCount(snap); n++) {
    if (!HookStillLive(hookId, snap[n].code, snap[n].owner)) continue;
    sum += RunEntry(&snap[n], args, numArgs, true);
  }
  FreeVec(snap);
  return sum;
}

i32 FireAbsorb(char *name, i32 amount)
{
  u32 hookId = HashStr(name);
  HookEntry *snap = SnapshotHooks(hookId);
  for (u32 n = 0; n < VecCount(snap) && amount > 0; n++) {
    if (!HookStillLive(hookId, snap[n].code, snap[n].owner)) continue;
    i32 took = RunEntry(&snap[n], &amount, 1, true);
    amount -= Max(0, Min(amount, took));
  }
  FreeVec(snap);
  return amount;
}

bool FireSaves(char *name, i32 a)
{
  u32 hookId = HashStr(name);
  HookEntry *snap = SnapshotHooks(hookId);
  bool saved = false;
  for (u32 n = 0; n < VecCount(snap) && !saved; n++) {
    if (!HookStillLive(hookId, snap[n].code, snap[n].owner)) continue;
    saved = RunEntry(&snap[n], &a, 1, true) != 0;
  }
  FreeVec(snap);
  return saved;
}

static bool prevented;

void TrapPrevent(CalcState *state)
{
  (void)state;
  prevented = true;
}

bool BeginVeto(void)
{
  bool saved = prevented;
  prevented = false;
  return saved;
}

bool EndVeto(bool saved)
{
  bool vetoed = prevented;
  prevented = saved;
  return vetoed;
}

// precise removal by (hookId, code, owner) — for callers that hold the hash
// (a spell's scoped hooks store the name hash, not the string)
void UnregisterOwnedHookId(u32 hookId, u8 *code, void *owner)
{
  for (u32 i = 0; i < VecCount(hooks); i++) {
    if (hooks[i].hookId == hookId && hooks[i].code == code
        && hooks[i].owner == owner) {
      VecDelete(hooks, i);
      return;
    }
  }
}

void UnregisterOwnedHook(char *name, char *code, void *owner)
{
  u32 hookId = HashStr(name);
  for (u32 i = 0; i < VecCount(hooks); i++) {
    if (hooks[i].hookId == hookId && hooks[i].code == (u8*)code
        && hooks[i].owner == owner) {
      VecDelete(hooks, i);
      return;
    }
  }
}

// removes every entry of the hook the owner registered — closing a
// window without holding a handle
void UnregisterOwnedById(u32 hookId, void *owner)
{
  for (u32 i = VecCount(hooks); i > 0; i--) {
    if (hooks[i - 1].hookId == hookId && hooks[i - 1].owner == owner) {
      VecDelete(hooks, i - 1);
    }
  }
}

void UnregisterHook(char *name, char *code)
{
  UnregisterOwnedHook(name, code, nil);
}

u32 NumHooks(u32 hookId)
{
  u32 count = 0;
  for (u32 i = 0; i < VecCount(hooks); i++) {
    if (hooks[i].hookId == hookId) count++;
  }
  return count;
}

u8 *GetHook(u32 hookId, u32 n)
{
  for (u32 i = 0; i < VecCount(hooks); i++) {
    if (hooks[i].hookId == hookId) {
      if (n == 0) return hooks[i].code;
      n--;
    }
  }
  Assert(false);
  return 0;
}

void *GetHookOwnerAt(u32 hookId, u32 n)
{
  for (u32 i = 0; i < VecCount(hooks); i++) {
    if (hooks[i].hookId == hookId) {
      if (n == 0) return hooks[i].owner;
      n--;
    }
  }
  Assert(false);
  return 0;
}

/*
card msg args ^Send -- result (model.md "Messages"): the oldest live instance
of the card that has the message (a feature, an effect or an item: a feature
and its effect can share a name, Arcane Ward) runs its `msg.<msg>` as itself,
with the args list on its stack, and its one value comes back; 0 when the card
isn't held or has no such message. The card's one msg hook holds name/code
pairs, an empty name ending them. The args list crosses by copy, one level
deep; the result is a number or a string, never a list.
*/
static u32 CopyList(CalcState *to, CalcState *from, i32 id)
{
  i32 *src = GetList(from, id);
  i32 *list = 0;
  VecMakeRoom(list, 1);
  for (u32 i = 0; i < VecCount(src); i++) VecPush(list, src[i]);
  return AddList(to, list);
}

// the card's `msg.<msg>` code, or nil: its msg hook holds name/code pairs
static char *MessageCode(Card *def, u32 msg)
{
  for (u32 h = 0; h < def->numHooks; h++) {
    if (CardHooks(def)[h].hook != MSG_HOOK) continue;
    for (char *p = CardHookCode(def, h); *p; ) {
      char *name = p;
      p += StrLen(p) + 1;  // its code
      if (HashStr(name) == msg) return p;
      p += StrLen(p) + 1;  // the next name
    }
  }
  return nil;
}

void TrapSend(CalcState *state)
{
  Assert(state->top >= 3);
  i32 args = state->stack[--state->top];
  u32 msg = (u32)state->stack[--state->top];
  u32 card = (u32)state->stack[--state->top];
  Instance *owner = nil;
  char *code = nil;
  for (u32 i = 0; i < NumInstances(); i++) {
    Instance *inst = InstanceAt(i);
    if (inst->def->id != card || inst->removing || (owner && inst->id > owner->id)) continue;
    char *found = MessageCode(inst->def, msg);
    if (found) { owner = inst; code = found; }
  }
  if (!code) {
    state->stack[state->top++] = 0;
    return;
  }
  CalcState st;
  InitCalcState(&st);
  st.stack[st.top++] = args ? (i32)CopyList(&st, state, args) : 0;
  st.pc = (u8*)code;
  void *prev = SetCurrentEntity(owner);
  Eval(&st);
  SetCurrentEntity(prev);
  Assert(st.top == 1 && st.auxTop == 0);
  i32 result = st.stack[0];  // a value: a list wouldn't outlive the context
  FreeContext(&st);
  state->stack[state->top++] = result;
}
