#pragma once
#include "calc.h"

/*
The attack flow (design.md "Make an attack"). Attacks arrive as
"listattacks" offers — (record, label, description) — from weapon hook
arrays, prepared attack spells, and whatever else hooks in. The record is
data, tagged "weapon" (kind + damage group + type; to-hit derived as the
damage mod + PB), "spell" (the cast-offers flow runs it), or "other" (an
opaque action quote, the escape hatch). The flow is roll.h's RunAttack:
the attack roll judged Hit/Miss at the table, then on a hit the damage roll,
a natural 20's crit carried. Nothing applies — the total is read to the
table.
*/

// The attack list. A nil owner is the action menu's full list, Unarmed
// Strike appended; an item's menu passes the instance to collect only its
// own offers, and a single offer runs directly.
void RunAttackList(void *owner);
// the action menu's list, split so the attack runs once the menus close:
// ChooseAttack runs the menu (false on [B]); RunChosenAttack runs the pick
bool ChooseAttack(void);
void RunChosenAttack(void);

// whether any listattacks entry belongs to the owner (the item menu's test)
bool OffersAttacks(void *owner);

// <record> ^Attack
void TrapAttack(CalcState *state);

// <type> ^PickAttack — the filtered attack chooser: returns the chosen
// offer's value unrun (a weapon's {kind {num die mod} type}), 0 on cancel
void TrapPickAttack(CalcState *state);
