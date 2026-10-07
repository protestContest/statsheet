#include "combat.h"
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
list spends its list's action, and a flow outside any entry (a cast from the
spellbook or a hook, an attack, an item's Use) spends its own time. Spending
an already-used action warns but never blocks.
*/

static bool inCombat;
static bool turnOpen;   // the current turn has started (turn.start fired)
static bool actionUsed, moved;
static bool slotSpent;  // a spell slot cast on your turn (one per turn, 2024)
// the running turn-list entries' frames: a cast made directly by one (its
// frame's parent is the entry's) was paid for by the entry; one nested in a
// roll inside it (a smite during an attack) spends its own time
static void *entryFrames[8];
static u32 entryDepth;

bool InCombat(void) { return inCombat; }
bool SlotSpentThisTurn(void) { return inCombat && turnOpen && slotSpent; }
void NoteSlotSpent(void) { if (inCombat && turnOpen) slotSpent = true; }
bool ActionUsed(void) { return actionUsed; }
bool Moved(void) { return moved; }
void SetMoved(bool on) { moved = on; }

void BeginCombat(void)
{
  if (inCombat) return;
  CheckRoll(HashStr("Initiative"), 0, 0);
  inCombat = true;
  turnOpen = false;
  FireHook("combat.start");
}

static void ClearTurn(void)
{
  actionUsed = moved = slotSpent = false;
  turnOpen = false;
}

void EndCombat(void)
{
  if (!inCombat) return;
  inCombat = false;
  ClearTurn();
  RefillPools(1u << POOL_TURN);
  FireHook("combat.end");
}

// the first Take Turn, or the first after End Turn
bool StartTurnIfFresh(void)
{
  if (turnOpen) return false;
  turnOpen = true;
  actionUsed = moved = slotSpent = false;
  UpdateStat(GetStat("ReactionUsed"), 0);
  UpdateStat(GetStat("BonusActionUsed"), 0);
  RefillPools(1u << POOL_TURN);
  FireHook("turn.start");
  if (StatValue("Dying")) RunDeathSave();
  return true;
}

void EndTurn(void)
{
  FireHook("turn.end");
  ClearTurn();
}

static void Warn(char *what)
{
  static char msg[48];
  char *c = StrAppend(msg, msg + sizeof msg - 1, "You've already used your ");
  StrAppend(c, msg + sizeof msg - 1, what);
  Alert(msg);
}

// mark a cost by its time ("Action", "Bonus Action", "Reaction"); out of
// combat, or inside an entry that paid already, nothing
void SpendTime(u32 time)
{
  if (!inCombat) return;
  if (entryDepth && ParentFrameMark() == entryFrames[entryDepth - 1]) return;
  if (time == HashStr("Bonus Action")) {
    if (StatValue("BonusActionUsed")) Warn("Bonus Action");
    UpdateStat(GetStat("BonusActionUsed"), 1);
  } else if (time == HashStr("Reaction")) {
    if (StatValue("ReactionUsed")) Warn("reaction this round");
    UpdateStat(GetStat("ReactionUsed"), 1);
  } else if (time == HashStr("Action") || !time) {
    if (actionUsed) Warn("Action");
    actionUsed = true;
  }
}

void SetActionUsed(bool on) { actionUsed = on; }

void BeginEntry(u32 time)
{
  SpendTime(time);
  Assert(entryDepth < ArrayCount(entryFrames));
  entryFrames[entryDepth++] = FrameMark();
}

void EndEntry(void)
{
  Assert(entryDepth > 0);
  entryDepth--;
}

// "Combat" ^Context: 1 in combat mode
i32 CombatField(void) { return inCombat ? 1 : 0; }
