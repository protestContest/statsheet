#pragma once
#include "calc.h"

void InitTraps(void);
void DoTrap(u32 trapNum, CalcState *state);

// an entity's display name through the kind chain, or nil — how flows
// title dialogs after the card that opened them
char *EntityCardName(void *entity);

// the entity's defining card id through the same chain, or 0 — the dice
// group source stamp (design.md "Rolling Dice")
u32 EntityCardId(void *entity);
u32 EntityInstanceId(void *entity);  // the instance id, 0 for none
