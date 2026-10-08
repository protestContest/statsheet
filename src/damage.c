#include "damage.h"
#include "context.h"
#include "effect.h"
#include "hooks.h"
#include "kit.h"
#include "roll.h"
#include "stats.h"
#include "views.h"
#include "traps.h"
#include "instance.h"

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

/*
What the cards changed in Modify, by the card that made each change, so the
player can say why to the DM and overrule it (model.md "Damage and healing").
A change from a callback that asked its own question is confirmed already.
*/
typedef struct {
  void *owner;  // the changing card
  i32 delta;    // its delta, or 0 for a mark
  u32 mark;     // "Resist", "Vulnerable", "Immune", or 0
  bool asked;   // its callback asked a question of its own
} DamageChange;

static DamageChange *changes;  // vec: the innermost damage's
static void *running;          // the damage.before callback running now

static void NoteChange(i32 delta, u32 mark)
{
  DamageChange c = {running ? running : CurrentEntity(), delta, mark, false};
  VecPush(changes, c);
}

// damage.before: every callback's delta, recorded by its card, and the marks
// they set (MarkDamage records those)
static i32 ModifyDeltas(i32 amount)
{
  u32 hookId = HashStr("damage.before");
  HookSnap *snap = SnapshotHookVec(hookId);
  i32 sum = 0;
  for (u32 n = 0; n < VecCount(snap); n++) {
    if (!HookStillLive(hookId, snap[n].code, snap[n].owner)) continue;
    u32 first = VecCount(changes);
    u32 asked = PromptCount();
    void *prevRunning = running;
    running = snap[n].owner;
    CalcState st;
    InitCalcState(&st);
    st.stack[st.top++] = amount;
    st.pc = snap[n].code;
    void *prev = SetCurrentEntity(snap[n].owner);
    Eval(&st);
    SetCurrentEntity(prev);
    Assert(st.top == 1 && st.auxTop == 0);
    i32 delta = st.stack[0];
    FreeContext(&st);
    running = prevRunning;
    if (delta) NoteChange(delta, 0);
    for (u32 k = first; k < VecCount(changes); k++) changes[k].asked = PromptCount() != asked;
    sum += delta;
  }
  FreeVec(snap);
  return sum;
}

static char *ChangeOwnerName(void *owner)
{
  Instance *inst = InstanceForEntity(owner);
  if (inst) return InstanceLabel(inst);
  char *name = EntityCardName(owner);
  return name ? name : "A card";
}

// the confirm: each unasked change on a line, [Take original] [Take changed]
// with the changed amount pre-selected; returns the amount taken
static i32 ConfirmChanges(i32 original, i32 changed)
{
  static char text[200];
  char *end = text + sizeof text - 1;
  char *c = text;
  u32 lines = 0;
  for (u32 i = 0; i < VecCount(changes) && lines < 5; i++) {
    DamageChange *d = &changes[i];
    if (d->asked) continue;
    bool dup = false;  // a mark set twice by one card reads once
    for (u32 k = 0; k < i; k++) dup = dup || (changes[k].owner == d->owner && changes[k].mark == d->mark && d->mark);
    if (dup) continue;
    if (lines++) c = StrAppend(c, end, "\n");
    c = StrAppend(StrAppend(c, end, ChangeOwnerName(d->owner)), end, ": ");
    if (d->mark == HashStr("Resist")) c = StrAppend(c, end, "damage halved");
    else if (d->mark == HashStr("Vulnerable")) c = StrAppend(c, end, "damage doubled");
    else if (d->mark == HashStr("Immune")) c = StrAppend(c, end, "no damage");
    else {
      if (d->delta > 0) c = StrAppend(c, end, "+");
      c = NumToString(d->delta, c);
    }
  }
  if (!lines) return changed;
  static char take[2][16];
  char *t = StrAppend(take[0], take[0] + 15, "Take ");
  *NumToString(original, t) = 0;
  t = StrAppend(take[1], take[1] + 15, "Take ");
  *NumToString(changed, t) = 0;
  return RunConfirm(text, take[0], take[1]) ? original : changed;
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
    DamageChange *outer = changes;
    changes = 0;
    i32 original = amount;
    amount = Max(0, amount + ModifyDeltas(amount));
    bool resists = !(flags & DAMAGE_IGNORES_RESISTANCE);
    if (resists && HasMark(HashStr("Immune"))) amount = 0;
    if (resists && HasMark(HashStr("Resist"))) amount /= 2;
    if (HasMark(HashStr("Vulnerable"))) amount *= 2;
    // marks that didn't apply (resistance ignored) aren't changes
    for (u32 i = VecCount(changes); i > 0; i--) {
      u32 m = changes[i - 1].mark;
      if (m && !resists && m != HashStr("Vulnerable")) VecDelete(changes, i - 1);
    }
    if (amount != original) amount = ConfirmChanges(original, amount);
    FreeVec(changes);
    changes = outer;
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
The rule pre-selects and the player's verdict decides: Pass on a natural 20
regains 1 HP through the healing pipeline (which ends the dying state), Fail
on a natural 1 counts two failures; otherwise a pass or failure counts one.
*/
i32 RollDeathSave(void)
{
  i32 nat;
  i32 verdict = DeathSaveRoll(&nat);
  if (verdict < 0) return -1;
  if (verdict == 1 && nat == 20) {
    Heal(1);
    return nat;
  }
  char *tally = verdict == 1 ? "DeathPasses" : "DeathFails";
  SetStatTo(tally, Min(3, StatValue(tally) + (verdict == 0 && nat == 1 ? 2 : 1)));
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
  if (type == 0 || type == (u32)AskShared(HashStr("DamageType"))) {
    SetMark(HashStr(mark));
    NoteChange(0, HashStr(mark));
  }
}

void TrapResist(CalcState *state)     { MarkDamage(state, "Resist"); }
void TrapVulnerable(CalcState *state) { MarkDamage(state, "Vulnerable"); }
void TrapImmune(CalcState *state)     { MarkDamage(state, "Immune"); }

void TrapDie(CalcState *state)
{
  (void)state;
  Die();
}
