#pragma once
#include "calc.h"
#include "card.h"

/*
Hooks are named events that components register statlang expressions for.
Firing is owned by the flow that defines the hook (e.g. the roll flow fires
"preroll" and "postroll"): it iterates the registered expressions and runs
each in its own calc state and context, per the contract in design.md.
*/

void RegisterHook(char *name, char *code);

// register/unregister a card definition's hooks for one scope, owned by the
// instance — how the runtime opens/closes a scope window (design.md "Hooks")
void RegisterCardHooks(Card *def, u8 scope, void *owner);
void UnregisterCardHooks(Card *def, u8 scope, void *owner);
void UnregisterAllOwned(void *owner);  // every hook the owner registered

// Owned registration: the owner rides along and becomes the current entity
// while the callback runs — how an item instance's hooks reach
// its private state. Unregister with the same owner; plain UnregisterHook
// matches only ownerless entries.
void RegisterOwnedHook(char *name, char *code, void *owner);
void UnregisterOwnedHook(char *name, char *code, void *owner);
void RegisterOwnedHookId(u32 hookId, u8 *code, void *owner);
void UnregisterOwnedHookId(u32 hookId, u8 *code, void *owner);  // precise
void UnregisterOwnedById(u32 hookId, void *owner);  // all of the owner's
// whether a snapshot entry is still registered and its owner able to react:
// collectors re-check before running each entry, so a callback that removes
// another instance stops that instance's callbacks from running
bool HookStillLive(u32 hookId, u8 *code, void *owner);

// The single-reactor filter (model.md "Instances"), installed by the
// instance store: firing snapshots only the owners that aren't `inert`
// (leaving, or not the oldest of their (name, variant) group), then skips a
// snapshot entry whose owner is `leaving` by the time it runs. nil = no
// filter. Applies to every Fire*, and the offer/collect snapshots.
void SetHookOwnerFilter(bool (*inert)(void *owner), bool (*leaving)(void *owner));
// how firing orders callbacks: by their owner's instance id
void SetHookOwnerIdFn(u32 (*fn)(void *owner));

// The current entity: the card whose code is running (see design.md
// "Cards"). Set explicitly around lifecycle expressions and widget
// bindings (returns the previous value, for restore); falls back to the
// firing callback's owner.
void *SetCurrentEntity(void *entity);
void *CurrentEntity(void);
bool HookRunning(void);  // inside a hook's firing

// Fire a hook with 0/1/2 scalar inputs; callbacks leave nothing. Firing
// snapshots the callback list, so a callback may unregister hooks (an
// effect removing itself) safely.
void FireHook(char *name);
// ^Remind's once-per-card rule: true when the card hasn't reminded yet in
// the innermost firing (always true outside one)
bool RemindOnce(u32 card);
void FireHook1(char *name, i32 a);
void FireHook2(char *name, i32 a, i32 b);
// Hooks whose callbacks each leave one value (card authoring.md §G.6):
// FireDeltas hands every callback the inputs and sums what they return
// (damage.before, heal.before); FireAbsorb hands each callback what's left
// and takes off what it returns, kept within 0..left (damage.absorb), and
// returns what's left; FireSaves stops at the first callback answering
// nonzero (damage.zero).
i32 FireDeltas(char *name, i32 *args, u32 numArgs);
i32 FireAbsorb(char *name, i32 amount);
bool FireSaves(char *name, i32 a);

// ^Prevent vetoes the flow firing the hook (effect.before, heal.before).
// BeginVeto clears the flag and returns the outer one; EndVeto(outer)
// returns whether a callback vetoed and restores it, so nested flows
// don't clobber each other.
void TrapPrevent(CalcState *state);
bool BeginVeto(void);
bool EndVeto(bool saved);
void UnregisterHook(char *name, char *code);
u32 NumHooks(u32 hookId);
u8 *GetHook(u32 hookId, u32 n);
void *GetHookOwnerAt(u32 hookId, u32 n);

// A caller-owned snapshot of a hook's entries, for offer collectors: they
// run card code per entry, so they iterate a copy like FireHook does.
// Returns a vec; the caller frees it.
typedef struct {
  u8 *code;
  void *owner;
} HookSnap;
HookSnap *SnapshotHookVec(u32 hookId);
void TrapSend(CalcState *state);  // card msg args ^Send -- result
