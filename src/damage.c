#include "damage.h"
#include "context.h"
#include "effect.h"
#include "hooks.h"
#include "instance.h"
#include "kit.h"
#include "roll.h"
#include "stats.h"
#include "views.h"

#define Pop(state) ((state)->stack[--(state)->top])

static i32 RealHP(void) { return StatValue("HP") - StatValue("TmpHP"); }
static void SetRealHP(i32 hp) { UpdateStat(GetStat("HP"), hp + StatValue("TmpHP")); }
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
  SetRealHP(0);
  SetStatTo("DeathFails", 3);
  StartDying();
}

// dropping to 0: killed outright when the leftover reaches max HP; otherwise
// Unconscious (the engine's own, source 0) and the death saves begin
static void DropToZero(i32 leftover)
{
  if (leftover >= StatValue("MaxHP")) { Die(); return; }
  AddEffect(HashStr("Unconscious"), 0, 0);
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
  SetField(frame, HashStr("DamageType"), (i32)type);

  if (!(flags & DAMAGE_UNPREVENTABLE)) {
    i32 args[2] = {amount, (i32)type};
    i32 delta = FireDeltas("damage.before", args, 2);
    amount = Max(0, amount + delta);
    bool resists = !(flags & DAMAGE_IGNORES_RESISTANCE);
    if (resists && HasMark(HashStr("Immune"))) amount = 0;
    if (resists && HasMark(HashStr("Resist"))) amount /= 2;
    if (HasMark(HashStr("Vulnerable"))) amount *= 2;
  }

  if (amount > 0) {
    i32 left = flags & DAMAGE_UNPREVENTABLE ? amount : FireAbsorb("damage.absorb", amount);
    i32 temp = Min(StatValue("TmpHP"), left);
    if (temp > 0) SetStatTo("TmpHP", StatValue("TmpHP") - temp);
    left -= temp;

    i32 hp = RealHP();
    if (left > 0 && hp <= 0) {
      DamageAtZero(left);
    } else if (left >= hp && left > 0) {
      if (FireSaves("damage.zero", left - hp)) SetRealHP(1);
      else { SetRealHP(0); DropToZero(left - hp); }
    } else if (left > 0) {
      SetRealHP(hp - left);
    }
    FireHook1("damage.after", amount);
  }

  CloseFrame(frame);
  if (--damageDepth == 0 && opensDeathScreen) {
    opensDeathScreen = false;
    RunDeathSave();
  }
}

// regaining HP from 0 ends the dying state: the engine's Unconscious goes,
// and the tallies reset
static void Revive(void)
{
  for (u32 n = NumActiveEffects(); n-- > 0;) {
    Effect *e = ActiveEffectAt(n);
    if (e->def->id == HashStr("Unconscious") && e->source == 0) RemoveInstance(e);
  }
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
  i32 hp = RealHP();
  i32 healed = Max(0, Min(amount, StatValue("MaxHP") - hp));
  SetRealHP(hp + healed);
  if (hp <= 0 && healed > 0) Revive();
  FireHook1("heal.after", healed);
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
  if (type == 0 || type == (u32)ContextField(HashStr("DamageType"))) SetMark(HashStr(mark));
}

void TrapResist(CalcState *state)     { MarkDamage(state, "Resist"); }
void TrapVulnerable(CalcState *state) { MarkDamage(state, "Vulnerable"); }
void TrapImmune(CalcState *state)     { MarkDamage(state, "Immune"); }

void TrapDie(CalcState *state)
{
  (void)state;
  Die();
}
