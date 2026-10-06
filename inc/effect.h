#pragma once
#include "calc.h"
#include "card.h"
#include "view.h"
#include "instance.h"

/*
An effect is any ongoing state: a condition, concentration, an active spell
(model.md "Conditions and effects"). A definition ('E' card: name,
description, optional widget row, onadd/onremove, hooks, state slots) is
defined once; its instances are the store's 'E' instances, added and
removed all session. A unique effect has one instance (adding it again
replaces it); a `policy: many` effect gets a new instance per add, and the
Effects page stacks a (name, variant) group into one row with a count.
*/
typedef Instance Effect;

void InitEffects(void);

u32 NumActiveEffects(void);
Effect *ActiveEffectAt(u32 n);
// the gain flow: effect.before, the policy, onadd, hooks, effect.after;
// source is the owning instance (0 for a plain fact). Nil when vetoed.
Effect *AddEffect(u32 nameHash, u32 variant, u32 source);
void RestoreEffect(Effect *effect);  // a restored instance (save.c)
void RebuildEffectView(Effect *effect);  // ^SetState: viewdef follows state
void RemoveEffectInstance(Effect *effect);  // the kind's remover (instance.h)
void RemoveEffectAt(u32 n);
void RemoveEffectNamed(u32 nameHash);  // every instance of the name
u32 EffectCount(u32 nameHash);  // live instances of the name, any variant
u32 EffectsVersion(void);              // bumps on any add/remove
void ObserveEffects(void (*fn)(void)); // notified on any add/remove

// the live (name, variant) instance, or nil
Effect *ActiveEffectNamed(u32 nameHash, u32 variant);
// the live instance with that id, or nil (gone, or being removed)
Effect *EffectById(u32 id);

// the spell being concentrated on, or 0 — the cast flow's replacement
// confirm reads it
u32 ConcentratingOn(void);

// the row menu's Use and Edit
void RunEffectUse(Effect *effect);
bool EffectHasUse(Card *def);
void RunEffectEdit(Effect *effect);
bool EffectHasEdit(Card *def);

void NotifyEffectState(void);  // repaint rows bound to state
Effect *EffectForEntity(void *entity);  // the entity as an instance, or nil

// the card details (card_detail.c); instances of the generic "Spell"
// row route to their spell's card
void RunEffectDetail(Effect *effect);
void RunEffectDefDetail(Card *def);
// the scan preview's presentation: the effect detail with a footer
// button; true when the button closed it
bool RunEffectDefDetailButton(Card *def, char *button);

// the E/C attribute behaviors, called by the cast flow (spells.c) and
// exposed to card code as ^AddSpellEffect / ^Concentrate
void ApplySpellEffect(u32 spellId, i32 level);
void Concentrate(u32 spellId);

void TrapAddEffect(CalcState *state);
void TrapAddDependent(CalcState *state);
void TrapRemoveDependent(CalcState *state);
void TrapPrevent(CalcState *state);  // veto in effect.before (condition immunity)
void TrapHasEffect(CalcState *state);
void TrapRemoveEffect(CalcState *state);
void TrapConcentrate(CalcState *state);
void TrapNoConcentration(CalcState *state);
void TrapAddSpellEffect(CalcState *state);
