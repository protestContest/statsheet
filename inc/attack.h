#pragma once
#include "calc.h"

/*
The attack registry: what the attack flow will consume. An attack record is
a name and two spec-builder quotes — one for the attack roll, one for the
damage roll — registered by weapons from possession (their onAdd) and
removed with them. The builders are quotes, not values, so stat references
(MeleeAttackMod) stay live: they evaluate fresh each time the attack is
made. Quote addresses stay valid as long as their code is resident (ROM, or
a loaded card).
*/

typedef struct {
  u32 name;        // string hash; GetString(name) for display
  u8 *attackSpec;  // quote: pushes the attack-roll spec list
  u8 *damageSpec;  // quote: pushes the damage-roll spec list
} Attack;

u32 NumAttacks(void);
Attack *AttackAt(u32 n);

// {name [attackSpec] [damageSpec]} ^AddAttack / <name> ^RemoveAttack
void TrapAddAttack(CalcState *state);
void TrapRemoveAttack(CalcState *state);
