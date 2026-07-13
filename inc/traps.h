#pragma once
#include "calc.h"

void InitTraps(void);
void DoTrap(u32 trapNum, CalcState *state);

// an entity's display name through the kind chain, or nil — how flows
// title dialogs after the card that opened them
char *EntityCardName(void *entity);
