#include "attack.h"
#include "kit.h"

static Attack *attacks = 0;  // vec, in registration order

u32 NumAttacks(void)
{
  return VecCount(attacks);
}

Attack *AttackAt(u32 n)
{
  Assert(n < VecCount(attacks));
  return &attacks[n];
}

// {name [attackSpec] [damageSpec]} ^AddAttack: registers an attack record.
// The list's elements are scalars (a hash and two quote addresses), copied
// out — the list itself dies with its context.
void TrapAddAttack(CalcState *state)
{
  Assert(state->top >= 1);
  i32 *rec = GetList(state, state->stack[--state->top]);
  Assert(VecCount(rec) == 3);

  Attack attack;
  attack.name = (u32)rec[0];
  attack.attackSpec = (u8*)rec[1];
  attack.damageSpec = (u8*)rec[2];
  VecPush(attacks, attack);
}

// <name> ^RemoveAttack: removes the first record with the name
void TrapRemoveAttack(CalcState *state)
{
  Assert(state->top >= 1);
  u32 name = (u32)state->stack[--state->top];
  for (u32 i = 0; i < VecCount(attacks); i++) {
    if (attacks[i].name == name) {
      VecDelete(attacks, i);
      return;
    }
  }
}
