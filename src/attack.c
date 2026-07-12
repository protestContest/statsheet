#include "attack.h"
#include "item.h"
#include "kit.h"
#include "views.h"

static Attack *attacks = 0;  // vec, in registration order

/*
Rolls a record's attack roll: the spec builder evaluates fresh (in the
state that carries the lists to ^Roll), so stat references are current.
Hit/Miss judgment and the damage roll arrive with the attack flow; until
then the player reads the total off the dialog.
*/
void RunAttack(Attack *attack)
{
  CalcState st;
  InitCalcState(&st);
  st.pc = attack->attackSpec;
  Eval(&st);
  Assert(st.top == 1);  // the spec list

  i32 *res = 0;
  VecMakeRoom(res, 1);
  st.stack[st.top++] = (i32)AddList(&st, res);  // results; the flow reshapes
  st.stack[st.top++] = 0;                       // dc: unjudged
  st.stack[st.top++] = (i32)attack->name;       // title
  st.stack[st.top++] = 0;                       // info: none
  TrapRoll(&st);
  st.top = 0;  // drop the total; the attack flow will consume it
  FreeContext(&st);
}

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
  // registration runs in the item's lifecycle (onAdd), so the current
  // entity is the owning instance; its menu offers these records
  attack.owner = CurrentItem();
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
