#include "combat.h"
#include "effect.h"
#include "damage.h"
#include "hooks.h"
#include "instance.h"
#include "kit.h"
#include "roll.h"
#include "stats.h"
#include "ui.h"
#include "views.h"
#include "card.h"
#include "context.h"

/*
Combat mode and the turn (model.md "Combat"): in combat or not; a turn that
opens fresh (clearing the used stats, refilling `turn` pools, firing
turn.start, then the death save when dying) and persists until End Turn.
What a flow spends is marked wherever it starts: an entry chosen from a turn
list spends its list's action once it goes ahead, and a flow outside any
entry (a cast from the spellbook or a hook, an attack, an item's Use) spends
its own time. A flow asks before it starts: an already-used action is
performed anyway or not at all, and between turns whether to start one.
*/

static bool inCombat;
static bool turnOpen;   // the current turn has started (turn.start fired)
static bool moved;
static bool slotSpent;  // a spell slot cast on your turn (one per turn, 2024)
static i32 attacksUsed; // attacks made in Attack actions this turn
static bool takingAnother;  // the turn row's "Take another": no warning

// the running entries: each one's frame and time, and whether an entry
// around it had paid already (then it spends nothing either)
typedef struct { Frame *frame; u32 time; bool paidOuter; } Entry;
static Entry entries[8];
static u32 entryDepth;

bool InCombat(void) { return inCombat; }
bool TurnOpen(void) { return inCombat && turnOpen; }
bool SlotSpentThisTurn(void) { return inCombat && turnOpen && slotSpent; }
void NoteSlotSpent(void) { if (inCombat && turnOpen) slotSpent = true; }
bool ActionUsed(void) { return StatValue("ActionUsed") != 0; }
bool Moved(void) { return moved; }
void SetMoved(bool on) { moved = on; }
void SetTakingAnother(bool on) { takingAnother = on; }

// marking the Action unused (the turn row) starts its Attack action afresh
void SetActionUsed(bool on)
{
  UpdateStat(GetStat("ActionUsed"), on);
  if (!on) attacksUsed = 0;
}

static void ClearTurn(void)
{
  moved = slotSpent = false;
  SetActionUsed(false);
  turnOpen = false;
  UpdateStat(GetStat("ReactionUsed"), 0);
  UpdateStat(GetStat("BonusActionUsed"), 0);
}

void BeginCombat(void)
{
  if (inCombat) return;
  ClearTurn();
  CheckRoll(HashStr("Initiative"), 0, 0);
  inCombat = true;
  FireHook("combat.start");
}

void EndCombat(void)
{
  if (!inCombat) return;
  inCombat = false;
  ClearTurn();
  ClearTurnRows();
  RefillPools(1u << POOL_TURN);
  EndShortEffects();  // under a minute left: the fight's last seconds have passed
  FireHook("combat.end");
}

// Start Turn: a turn opens once, until End Turn
bool StartTurnIfFresh(void)
{
  if (turnOpen) return false;
  ClearTurn();
  turnOpen = true;
  RefillPools(1u << POOL_TURN);
  PassTime(1);  // a round has passed: every ttl drops by 1 (model.md "Durations")
  FireHook("turn.start");
  if (StatValue("Dying")) RunDeathSave();
  return true;
}

void EndTurn(void)
{
  FireHook("turn.end");
  moved = slotSpent = false;
  SetActionUsed(false);
  turnOpen = false;
  ClearTurnRows();
}

static u32 TimeOf(u32 time) { return time ? time : HashStr("Action"); }

static bool Spent(u32 time)
{
  time = TimeOf(time);
  if (time == HashStr("Bonus")) return StatValue("BonusActionUsed") != 0;
  if (time == HashStr("React")) return StatValue("ReactionUsed") != 0;
  return ActionUsed();
}

static char *SpentMessage(u32 time)
{
  static char msg[48];
  time = TimeOf(time);
  char *c = StrAppend(msg, msg + sizeof msg - 1, "You've already used your ");
  StrAppend(c, msg + sizeof msg - 1, time == HashStr("Bonus") ? "Bonus Action"
     : time == HashStr("React") ? "reaction this round" : "Action");
  return msg;
}

static bool PerformAnyway(u32 time)
{
  return RunConfirm(SpentMessage(time), "Perform anyway", "Cancel");
}

// between turns only the reaction is tracked
static bool Tracked(u32 time)
{
  return inCombat && (turnOpen || TimeOf(time) == HashStr("React"));
}

static void Mark(u32 time)
{
  if (!Tracked(time)) return;
  time = TimeOf(time);
  if (time == HashStr("Bonus")) UpdateStat(GetStat("BonusActionUsed"), 1);
  else if (time == HashStr("React")) UpdateStat(GetStat("ReactionUsed"), 1);
  else SetActionUsed(true);
}

/*
Whether what runs now was paid for by an entry: walking up from the current
frame (the running flow's own: a cast's), a roll frame first
means a flow nested in a roll, which pays its own way (a smite cast from an
attack's damage roll); the innermost paying entry's frame means paid.
*/
static bool Paid(void)
{
  for (Frame *f = CurrentFrame(); f; f = f->parent) {
    for (u32 i = 0; i < VecCount(f->keys); i++) {
      if (f->keys[i] == HashStr("Kind")) return false;
    }
    for (u32 e = entryDepth; e > 0; e--) {
      if (entries[e - 1].frame == f) {
        if (entries[e - 1].time || entries[e - 1].paidOuter) return true;
        break;
      }
    }
  }
  return false;
}

bool MaySpend(u32 time)
{
  if (!Tracked(time) || takingAnother || Paid() || !Spent(time)) return true;
  return PerformAnyway(time);
}

// the player's own action, not one inside another: a hook's, an entry's or a roll's
static bool Outermost(void)
{
  if (entryDepth || HookRunning()) return false;
  for (Frame *f = CurrentFrame(); f; f = f->parent) {
    for (u32 i = 0; i < VecCount(f->keys); i++) {
      if (f->keys[i] == HashStr("Kind")) return false;
    }
  }
  return true;
}

bool MayStart(void)
{
  if (!inCombat || turnOpen || !Outermost()) return true;
  static char *labels[] = {"Yes", "No"};
  i32 pick = RunButtons("Start turn?", labels, 2, 0);
  if (pick == 0) StartTurn();
  return pick == 1;
}

bool MayAct(u32 time)
{
  return MayStart() && MaySpend(time);
}

void SpendTime(u32 time)
{
  if (!Paid()) Mark(time);
}

void SpendTimeNow(u32 time)
{
  if (Tracked(time) && Spent(time) && !takingAnother) Alert(SpentMessage(time));
  Mark(time);
}

void BeginEntry(u32 time)
{
  Assert(entryDepth < ArrayCount(entries));
  bool paidOuter = Paid();
  OpenFrame(false);
  Entry *e = &entries[entryDepth++];
  e->frame = CurrentFrame();
  e->time = time;
  e->paidOuter = paidOuter;
  if (time == HashStr("Bonus")) SetField(e->frame, HashStr("AttackFrom"), (i32)time);
}

void EndEntry(bool done)
{
  Assert(entryDepth > 0);
  Entry *e = &entries[--entryDepth];
  if (done && e->time && !e->paidOuter) Mark(e->time);
  CloseFrame(e->frame);
}

static i32 PerAction(void) { return Max(1, StatValue("Attacks")); }

static bool AttackSpent(void)
{
  return TurnOpen() && attacksUsed % PerAction() == 0 && ActionUsed() && !takingAnother;
}

bool MayAttack(void)
{
  return !AttackSpent() || PerformAnyway(HashStr("Action"));
}

void AttackMade(void)
{
  if (!TurnOpen()) return;
  if (!ActionUsed()) attacksUsed = 0;  // unchecked on the Stats page: afresh
  if (attacksUsed % PerAction() == 0) SetActionUsed(true);  // a new Attack action
  attacksUsed++;
}

i32 AttacksInAction(void)
{
  return attacksUsed ? (attacksUsed - 1) % PerAction() + 1 : 0;
}

// "Combat" ^Context: 1 in combat mode
i32 CombatField(void) { return inCombat ? 1 : 0; }

// ^UseAttack: a rule that replaces one of the Attack action's attacks with
// something that isn't an attack roll (Breath Weapon): it counts like one,
// with an alert when the Action was already used
void TrapUseAttack(CalcState *state)
{
  (void)state;
  if (AttackSpent()) Alert(SpentMessage(HashStr("Action")));
  AttackMade();
}

// time ^SpendTime: a card spending the Action, Bonus Action or reaction
// ("Action", "Bonus", "React")
void TrapSpendTime(CalcState *state)
{
  Assert(state->top >= 1);
  SpendTimeNow((u32)state->stack[--state->top]);
}
