#pragma once

/*
Hooks are named events that components register statlang expressions for.
Firing is owned by the flow that defines the hook (e.g. the roll flow fires
"preroll" and "postroll"): it iterates the registered expressions and runs
each in its own calc state and context, per the contract in design.md.
*/

void RegisterHook(char *name, char *code);

// fires a hook whose callbacks take no inputs and leave nothing
void FireHook(char *name);

// fires a hook with two scalar inputs; callbacks leave nothing
void FireHook2(char *name, i32 a, i32 b);
void UnregisterHook(char *name, char *code);
u32 NumHooks(u32 hookId);
u8 *GetHook(u32 hookId, u32 n);
