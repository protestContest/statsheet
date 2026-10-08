#pragma once
#include "kit.h"
#include "calc.h"

/*
Combat mode and the turn (combat.c; model.md "Combat"). Costs are marked by
time hash ("Action", "Bonus Action", "Reaction"); an entry chosen from a turn
list spends its list's action once it goes ahead, and the flows inside it
spend nothing more.
*/
bool InCombat(void);
void BeginCombat(void);        // turn state cleared, Initiative, combat mode, combat.start
void EndCombat(void);          // turn state cleared, `turn` pools, combat.end
bool StartTurnIfFresh(void);   // a fresh turn: used stats cleared, pools, turn.start, death save
void EndTurn(void);            // turn.end; the next Take Turn is fresh
bool TurnOpen(void);           // turn.start fired and End Turn hasn't
bool ActionUsed(void);
bool SlotSpentThisTurn(void);  // a spell slot already cast on your turn
void NoteSlotSpent(void);
void SetActionUsed(bool on);
bool Moved(void);
void SetMoved(bool on);
// a flow's own cost (a cast, an item's Use): in combat, warn when already
// spent and mark it; nothing inside an entry that paid already
void SpendTime(u32 time);
// a card's explicit spend (^SpendTime): always warns and marks, in combat
void SpendTimeNow(u32 time);
/*
A turn-list entry (or an item's Use): Begin warns when its time is already
spent (unless the player chose to take another), opens the entry's frame and
runs; End marks the time when the entry went ahead. Inside an entry that paid
(time nonzero), the flows spend nothing more, unless nested in a roll (a
smite cast from an attack's damage roll). A Bonus Action entry's frame holds
AttackFrom "Bonus Action".
*/
void BeginEntry(u32 time);
void EndEntry(bool done);
void SetTakingAnother(bool on);  // the turn row's "Take another": no warning
/*
The Attack action holds `Attacks` attacks: an attack from it (AttackFrom
"Attack") warns before it rolls when it would start a new Attack action with
the Action already used, and counts once it went ahead (the first spends the
Action).
*/
void AttackWarn(void);
void AttackMade(void);
i32 AttacksInAction(void);  // attacks made in the current Attack action, 0 for none
i32 CombatField(void);         // "Combat" ^Context

void TrapSpendTime(CalcState *state);  // time ^SpendTime
void TrapUseAttack(CalcState *state);  // ^UseAttack
