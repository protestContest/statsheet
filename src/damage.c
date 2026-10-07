#include "damage.h"
#include "context.h"
#include "effect.h"
#include "hooks.h"
#include "kit.h"
#include "roll.h"
#include "stats.h"
#include "views.h"

#define Pop(state) ((state)->stack[--(state)->top])

static void SetStatTo(char *name, i32 value) { UpdateStat(GetStat(name), value); }

// the death-save screen opens once the outermost damage is done (or at
// once, outside one); RunDeathSave does nothing while the screen is up
static u32 damageDepth;
static bool opensDeathScreen;

static void StartDying(void)
{
  SetStatTo("Dying", 1);
  opensDeathScreen = true;
  if (damageDepth == 0) {
    opensDeathScreen = false;
    RunDeathSave();
  }
}

void Die(void)
{
  SetStatTo("HP", 0);
  SetStatTo("DeathFails", 3);
  StartDying();
}

// dropping to 0: killed outright when the leftover reaches max HP; otherwise
// Concentration ends and the death saves begin (the death-save screen stands
// in for Unconscious)
static void DropToZero(i32 leftover)
{
  if (leftover >= StatValue("MaxHP")) { Die(); return; }
  RemoveEffectNamed(HashStr("Concentration"));
  SetStatTo("DeathFails", 0);
  SetStatTo("DeathPasses", 0);
  StartDying();
}

// damage while already at 0: a failure, two on a critical hit (the app asks
// only here); a stable character starts dying again
static void DamageAtZero(i32 left)
{
  if (left >= StatValue("MaxHP")) { Die(); return; }
  i32 fails = RunConfirm("Was it a critical hit?", "Yes", "No") ? 2 : 1;
  if (StatValue("DeathPasses") >= 3) SetStatTo("DeathPasses", 0);
  SetStatTo("DeathFails", Min(3, StatValue("DeathFails") + fails));
  StartDying();
}

void TakeDamage(i32 amount, u32 type, u32 flags)
{
  if (amount <= 0) return;
  damageDepth++;
  Frame *frame = OpenFrame(true);
  // a known type answers the DamageType question; 0 leaves it to be asked
  // when a typed rule is in play
  if (type) SetField(frame, HashStr("DamageType"), (i32)type);

  if (!(flags & DAMAGE_UNPREVENTABLE)) {
    i32 args[1] = {amount};
    i32 delta = FireDeltas("damage.before", args, 1);
    amount = Max(0, amount + delta);
    bool resists = !(flags & DAMAGE_IGNORES_RESISTANCE);
    if (resists && HasMark(HashStr("Immune"))) amount = 0;
    if (resists && HasMark(HashStr("Resist"))) amount /= 2;
    if (HasMark(HashStr("Vulnerable"))) amount *= 2;
  }

  if (amount > 0) {
    i32 left = flags & DAMAGE_UNPREVENTABLE ? amount : FireAbsorb("damage.absorb", amount);
    // "can't be reduced or prevented": temporary HP don't take it either
    i32 temp = flags & DAMAGE_UNPREVENTABLE ? 0 : Min(StatValue("TmpHP"), left);
    if (temp > 0) SetStatTo("TmpHP", StatValue("TmpHP") - temp);
    left -= temp;

    i32 hp = StatValue("HP");
    if (left > 0 && hp <= 0) {
      DamageAtZero(left);
    } else if (left >= hp && left > 0) {
      if (FireSaves("damage.zero", left - hp)) SetStatTo("HP", 1);
      else { SetStatTo("HP", 0); DropToZero(left - hp); }
    } else if (left > 0) {
      SetStatTo("HP", hp - left);
    }
    FireHook1("damage.after", amount);
  }

  CloseFrame(frame);
  if (--damageDepth == 0 && opensDeathScreen) {
    opensDeathScreen = false;
    RunDeathSave();
  }
}

// regaining HP from 0 ends the dying state
static void Revive(void)
{
  SetStatTo("DeathFails", 0);
  SetStatTo("DeathPasses", 0);
  SetStatTo("Dying", 0);
}

void Heal(i32 amount)
{
  if (amount <= 0) return;
  bool outer = BeginVeto();
  i32 args[1] = {amount};
  amount += FireDeltas("heal.before", args, 1);
  if (EndVeto(outer) || amount <= 0) return;
  i32 hp = StatValue("HP");
  i32 healed = Max(0, Min(amount, StatValue("MaxHP") - hp));
  SetStatTo("HP", hp + healed);
  if (hp <= 0 && healed > 0) Revive();
  FireHook1("heal.after", healed);
}

// HP never exceeds MaxHP: when MaxHP drops (Aid ending), HP drops with it.
// HP isn't one of MaxHP's inputs, so setting it here can't loop.
static void ClampHP(void *ctx)
{
  (void)ctx;
  if (StatValue("HP") > StatValue("MaxHP")) SetStatTo("HP", StatValue("MaxHP"));
}

void InitDamage(void)
{
  ObserveStat(GetStat("MaxHP")->id, ClampHP, nil);
}

void GainTempHP(i32 amount)
{
  if (amount > StatValue("TmpHP")) SetStatTo("TmpHP", amount);
}

/*
A death save (model.md "Death saves") is a normal roll, so its riders apply.
A natural 20 regains 1 HP through the healing pipeline (which ends the dying
state); a natural 1 counts as two failures.
*/
i32 RollDeathSave(void)
{
  i32 nat;
  i32 verdict = DeathSaveRoll(&nat);
  if (verdict < 0) return -1;
  if (nat == 20) {
    Heal(1);
    return nat;
  }
  char *tally = verdict == 1 && nat != 1 ? "DeathPasses" : "DeathFails";
  SetStatTo(tally, Min(3, StatValue(tally) + (nat == 1 ? 2 : 1)));
  return nat;
}

void Stabilize(void)
{
  SetStatTo("DeathPasses", 3);
}

void TrapDamage(CalcState *state)
{
  Assert(state->top >= 3);
  u32 flags = (u32)Pop(state);
  u32 type = (u32)Pop(state);
  TakeDamage(Pop(state), type, flags);
}

void TrapHeal(CalcState *state)
{
  Assert(state->top >= 1);
  Heal(Pop(state));
}

void TrapGainTempHP(CalcState *state)
{
  Assert(state->top >= 1);
  GainTempHP(Pop(state));
}

// a set-only mark on the damage being taken, when its type matches (0 matches
// any): each mark counts once however many cards set it
static void MarkDamage(CalcState *state, char *mark)
{
  Assert(state->top >= 1);
  u32 type = (u32)Pop(state);
  if (type == 0 || type == (u32)AskShared(HashStr("DamageType"))) SetMark(HashStr(mark));
}

void TrapResist(CalcState *state)     { MarkDamage(state, "Resist"); }
void TrapVulnerable(CalcState *state) { MarkDamage(state, "Vulnerable"); }
void TrapImmune(CalcState *state)     { MarkDamage(state, "Immune"); }

void TrapDie(CalcState *state)
{
  (void)state;
  Die();
}
