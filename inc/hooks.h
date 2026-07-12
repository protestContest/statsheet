#pragma once
#include "calc.h"

/*
Hooks are named events that components register statlang expressions for.
Firing is owned by the flow that defines the hook (e.g. the roll flow fires
"preroll" and "postroll"): it iterates the registered expressions and runs
each in its own calc state and context, per the contract in design.md.
*/

void RegisterHook(char *name, char *code);

// Owned registration: the owner rides along and becomes the current entity
// while the callback runs (HookOwner) — how an item instance's hooks reach
// its private state. Unregister with the same owner; plain UnregisterHook
// matches only ownerless entries.
void RegisterOwnedHook(char *name, char *code, void *owner);
void UnregisterOwnedHook(char *name, char *code, void *owner);
void RegisterOwnedHookId(u32 hookId, u8 *code, void *owner);
void UnregisterOwnedById(u32 hookId, void *owner);  // all of the owner's
void *HookOwner(void);  // owner of the callback currently firing, or nil

// The current entity: the card whose code is running (see design.md
// "Cards"). Set explicitly around lifecycle expressions and widget
// bindings (returns the previous value, for restore); falls back to the
// firing callback's owner.
void *SetCurrentEntity(void *entity);
void *CurrentEntity(void);

// Fire a hook with 0/1/2 scalar inputs; callbacks leave nothing. Firing
// snapshots the callback list, so a callback may unregister hooks (an
// effect removing itself) safely.
void FireHook(char *name);
void FireHook1(char *name, i32 a);
void FireHook2(char *name, i32 a, i32 b);
void UnregisterHook(char *name, char *code);
u32 NumHooks(u32 hookId);
u8 *GetHook(u32 hookId, u32 n);
void *GetHookOwnerAt(u32 hookId, u32 n);

// <quote> <"name"> ^Hook / <"name"> ^Unhook — registration windows owned
// by the current entity
void TrapHook(CalcState *state);
void TrapUnhook(CalcState *state);
