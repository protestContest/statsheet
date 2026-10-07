#pragma once
#include "calc.h"
#include "card.h"

/*
The cast pipeline (model.md "Spellcasting"):

  choose how   the built-in methods (a cantrip's Cast, one row per slot level
               from the spell's own, Ritual for a prepared ritual spell) and
               the cards' cast.methods offers
  gate         the cards' cast.before (^Prevent cancels), then the built-in
               confirms: Can't Cast or Can't Speak (unless NoVerbal), replacing
               Concentration, an unprepared spell cast from a slot, a costly
               material component (unless NoMaterial)
  pay          the chosen method spends its slot, use or charge
  announce     CastLevel joins the context; cast.after (spell slotLevel)
  resolve      Concentration (unless the NoConcentration mark is set), the
               generic Spell row (E flag), then onuse at the cast level

The cast runs in its own context frame: Spell, Ability and Source from the
start, CastLevel from Announce, Stored for ^Resolve. Each entry point runs
some of the steps; each returns the level cast, or -1 when cancelled.
*/
i16 Cast(Card *spell);                     // every step
i16 CastAt(Card *spell, i16 level);        // gate, announce, resolve
i16 Prepay(Card *spell, i16 maxLevel);     // choose (capped), gate, pay, announce
void Resolve(Card *spell, i16 level);      // resolve only, with Stored set
// ^EndSpell from the resolving spell's own onuse: true when it was (its holder
// ends once onuse returns)
struct Instance;
bool EndSpellInCast(struct Instance *self);

void TrapCast(CalcState *state);        // spell ^Cast -- level
void TrapCastAt(CalcState *state);      // spell level ^CastAt -- level
void TrapPrepay(CalcState *state);      // spell maxLevel ^Prepay -- level
void TrapResolve(CalcState *state);     // spell level ^Resolve
void TrapExpendSlot(CalcState *state);  // level ^ExpendSlot -- 1/0
