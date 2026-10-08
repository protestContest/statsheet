#pragma once
#include "calc.h"

/*
The attack list (model.md "Attacks"; attack.c): your weapons' entries, the
cards' attack.list offers (a quote, or an attack record), Unarmed Strike,
Grapple and Shove. An attack is the attack roll judged Hit/Miss at the
table, then on a hit the damage roll, a natural 20's crit carried. Nothing
applies: the total is read to the table.
*/

// The attack list. A nil owner is the action menu's full list, Unarmed
// Strike appended; an item's menu passes the instance to collect only its
// own offers, and a single offer runs directly. `from` is what the list's
// weapon attacks are part of: "Attack" (the Attack action, counted against
// `Attacks`), "Opportunity", or 0. Returns done: 1 when an attack (or the
// entry picked) went ahead.
bool RunAttackList(void *owner, u32 from);
// Combat -> Attack, split so the attack runs once the menus close:
// ChooseAttack runs the menu (false on [B]); RunChosenAttack runs the pick
bool ChooseAttack(void);
void RunChosenAttack(void);

// whether the owner offers attacks: a weapon, or a card with attack.list offers
bool OffersAttacks(void *owner);

// record ^Attack -- verdict
void TrapAttack(CalcState *state);

// filter ^PickAttack -- record: one of your weapons' records, unrun; 0 on
// cancel or when none qualifies
void TrapPickAttack(CalcState *state);
// item ^WeaponAttack -- record: the weapon's first-grip record (0: not a weapon)
void TrapWeaponAttack(CalcState *state);
