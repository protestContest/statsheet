#pragma once
#include "kit.h"

/*
Combat mode and the turn (combat.c; model.md "Combat"). Costs are marked by
time hash ("Action", "Bonus Action", "Reaction"); an entry chosen from a turn
list spends its list's action and the flows inside it spend nothing more.
*/
bool InCombat(void);
void BeginCombat(void);        // Initiative, combat mode, combat.start
void EndCombat(void);          // turn state cleared, `turn` pools, combat.end
bool StartTurnIfFresh(void);   // a fresh turn: used stats cleared, pools, turn.start, death save
void EndTurn(void);            // turn.end; the next Take Turn is fresh
bool ActionUsed(void);
bool SlotSpentThisTurn(void);  // a spell slot already cast on your turn
void NoteSlotSpent(void);
void SetActionUsed(bool on);
bool Moved(void);
void SetMoved(bool on);
void SpendTime(u32 time);      // in combat: mark the cost, warning when already spent
void BeginEntry(u32 time);     // a turn-list entry: spend its list's time, then run
void EndEntry(void);
i32 CombatField(void);         // "Combat" ^Context
