#pragma once
#include "calc.h"

/*
Damage and healing to you (model.md "Damage and healing"): both are
negotiations, a proposed change cards adjust or block before it applies.

Taking damage: Modify (damage.before's deltas, then the marks: Immune zeroes,
Resist halves, Vulnerable doubles) → Absorb (damage.absorb's pools, then
temporary HP) → Apply → Would drop to 0 (damage.zero can keep you at 1) →
the consequences at 0 HP → damage.after, with the amount after Modify.

HP and TmpHP are separate stats; the status bar shows their sum.

The dying state lives in stats: Dying while the death-save screen is the
character's state, DeathPasses 3 is stable, DeathFails 3 is dead.
*/

enum {
  DAMAGE_UNPREVENTABLE = 1,       // skips damage.before and the absorbers
  DAMAGE_IGNORES_RESISTANCE = 2,  // skips Resist and Immune
};

void TakeDamage(i32 amount, u32 type, u32 flags);
void Heal(i32 amount);
void InitDamage(void);  // after InitStats: HP follows MaxHP down
void GainTempHP(i32 amount);  // keeps the larger
void Die(void);

// one death save through the roll dialog: the natural d20, -1 if dismissed
i32 RollDeathSave(void);
void Stabilize(void);  // an ally's Medicine check, Spare the Dying

void TrapDamage(CalcState *state);      // amount type flags ^Damage
void TrapHeal(CalcState *state);        // amount ^Heal
void TrapGainTempHP(CalcState *state);  // amount ^GainTempHP
void TrapResist(CalcState *state);      // type ^Resist, in damage.before
void TrapVulnerable(CalcState *state);  // type ^Vulnerable
void TrapImmune(CalcState *state);      // type ^Immune
void TrapDie(CalcState *state);         // ^Die
