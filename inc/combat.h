#pragma once
#include "kit.h"
#include "calc.h"

/*
Combat mode and the turn (combat.c; model.md "Combat"). Costs are marked by
time hash ("Action", "Bonus", "React"); an entry chosen from a turn
list spends its list's action once it goes ahead, and the flows inside it
spend nothing more.
*/
bool InCombat(void);
void BeginCombat(void);        // turn state cleared, Initiative, combat mode, combat.start
void EndCombat(void);          // turn state cleared, `turn` pools, combat.end
bool StartTurnIfFresh(void);   // a fresh turn: used stats cleared, pools, turn.start, death save
void EndTurn(void);            // turn.end; the next Start Turn is fresh
bool TurnOpen(void);           // turn.start fired and End Turn hasn't
bool ActionUsed(void);
bool SlotSpentThisTurn(void);  // a spell slot already cast on your turn
void NoteSlotSpent(void);
void SetActionUsed(bool on);
bool Moved(void);
void SetMoved(bool on);
/*
Asked before an action goes ahead and pays anything; false calls it off.
MayStart: between turns, "Start turn?" (Yes starts the turn and calls the
action off, No performs it untracked, [B] calls it off), but not inside
another action (a hook's, an entry's, a roll's). MaySpend: a time already
spent, "Perform anyway"; nothing inside an entry that paid, or for a row taken
again. MayAct: both.
*/
bool MayStart(void);
bool MaySpend(u32 time);
bool MayAct(u32 time);
// a flow's own cost (a cast, an item's Use): in combat, mark it (between
// turns, only a reaction); nothing inside an entry that paid already
void SpendTime(u32 time);
// a card's explicit spend (^SpendTime): marks it, with an alert when it was
// already spent
void SpendTimeNow(u32 time);
/*
A turn-list entry (or an item's Use), once MaySpend lets it: Begin opens the
entry's frame; End marks the time when the entry went ahead. Inside an entry that paid
(time nonzero), the flows spend nothing more, unless nested in a roll (a
smite cast from an attack's damage roll). A Bonus Action entry's frame holds
AttackFrom "Bonus".
*/
void BeginEntry(u32 time);
void EndEntry(bool done);
void SetTakingAnother(bool on);  // the turn row's "Take another": no warning
/*
The Attack action holds `Attacks` attacks: an attack from it (AttackFrom
"Attack") asks before it rolls when it would start a new Attack action with
the Action already used, and counts once it went ahead (the first spends the
Action).
*/
bool MayAttack(void);
void AttackMade(void);
i32 AttacksInAction(void);  // attacks made in the current Attack action, 0 for none
i32 CombatField(void);         // "Combat" ^Context

void TrapSpendTime(CalcState *state);  // time ^SpendTime
void TrapUseAttack(CalcState *state);  // ^UseAttack
