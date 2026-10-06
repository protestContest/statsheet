#pragma once
#include "calc.h"
#include "card.h"
#include "view.h"

/*
An effect is any ongoing state: a condition, concentration, an active spell.
Effects are the card kind whose assignment changes constantly — a definition
('E' card: name, description, optional widget row, onadd/onremove, hooks,
state slots) is defined once; instances are added and removed all session.

An instance is (def, version): the name identifies the definition, the
version disambiguates instances. Version 0 is a singleton — re-adding an
existing instance is a no-op (AddEffect is idempotent; state survives, so
Exhaustion keeps its rank). Coexisting effects derive the version from
their source: an interned string hash (Concentration's is the spell id) or
a dependent's source-identity fold (^AddDependent), displayed as
"Name (Version)" / "Name (Source)". Removing an instance cascade-removes
its dependents — see design.md "Dependent effects". State is
instance-scoped, so stateful instances coexist freely.

Instances are heap-allocated: their addresses are hook owners and the
current entity, so they must be stable. Add: initialize state, build the
row, register owned hooks, run onadd. Remove: run onremove, unregister,
free — effects apply and undo their stat changes in onadd/onremove (deltas
only). Hook firing snapshots callbacks, so an effect may remove itself
from its own hook.
*/

typedef struct {
  Card *def;
  u32 id;       // instance id: the shared per-character counter (design.md
                // "The instance model") — anything this instance sources
                // tags its Source with it, and its removal cascades by it
  u32 version;  // provenance by convention (the source's identity fold, a
                // spell id); display and multi-instance-per-source, NOT the
                // cascade key — that is the id
  u32 source;   // the applying instance's id (0 = manual/system/spell-cast);
                // revoking that instance cascade-removes this one
  char *label;  // "Name" or "Name (Version)"; owned when versioned
  View *view;   // built widget row, or nil
  i32 *state;   // per-instance values, parallel to def->slots
  bool removing;  // its onremove is running: lookups and hooks skip it
                  // (support/model.md "Execution rules")
} Effect;

void InitEffects(void);

u32 NumActiveEffects(void);
Effect *ActiveEffectAt(u32 n);
void AddEffect(u32 nameHash, u32 version);
// restore an active instance from a save (save.c): saved id + version +
// source + state, no onadd
void RestoreEffect(Card *def, u32 id, u32 version, u32 source, i32 *state,
    u32 stateLen);
// among assigned effects sharing (name, version), only the OLDEST live
// instance reacts (design.md "The instance model"); this is the hook-firing
// filter — true when `owner` is an effect but not its group's reactor
bool EffectOwnerInert(void *owner);
void RebuildEffectView(Effect *effect);  // ^SetState: viewdef follows state
void RemoveEffectAt(u32 n);
void RemoveEffectNamed(u32 nameHash);  // every instance of the name
void RemoveEffectVersioned(u32 nameHash, u32 version);  // the one (name, version)
void RemoveEffectsBySource(u32 sourceId);  // remove effects a source applied
u32 EffectsVersion(void);              // bumps on any add/remove
void ObserveEffects(void (*fn)(void)); // notified on any add/remove

// the (name, version) instance if active, or nil — the Add Effect flow's
// already-active test (version 0: the manual-add singleton)
Effect *ActiveEffectNamed(u32 nameHash, u32 version);
// the live instance with that id, or nil (gone, or being removed)
Effect *EffectById(u32 id);

// the spell being concentrated on, or 0 — the cast flow's replacement
// confirm reads it
u32 ConcentratingOn(void);

// the effect's optional onuse — its correction affordance (Exhaustion's
// rank), surfaced as Use on the row's menu (design.md "Effects")
void RunEffectUse(Effect *effect);
bool EffectHasUse(Card *def);
void RunEffectEdit(Effect *effect);
bool EffectHasEdit(Card *def);

// the entity's named state slot when it's an active effect instance; nil
// when the entity is some other card (the ^State resolution chain)
i32 *EffectStateSlot(void *entity, u32 nameHash);
void NotifyEffectState(void);  // repaint rows bound to state
Effect *EffectForEntity(void *entity);  // the entity as an instance, or nil

// the card details (card_detail.c); instances of the generic "Spell"
// tracker route to their spell's card
void RunEffectDetail(Effect *effect);
void RunEffectDefDetail(Card *def);
// the scan preview's presentation: the effect detail with a footer
// button; true when the button closed it
bool RunEffectDefDetailButton(Card *def, char *button);

// <version> <name> ^AddEffect / <name> ^AddDependent (versioned by the
// current instance's identity, cascade-removed with it) / <name>
// ^RemoveEffect / <spellId> ^Concentrate (replace-then-add with the spell
// as version) / <spellId> ^AddSpellEffect (the ongoing-spell row for a cast)
// the E/C attribute behaviors, called by the cast flow (spells.c) and
// exposed to card code as ^AddSpellEffect / ^Concentrate
void ApplySpellEffect(u32 spellId, i32 level);
void Concentrate(u32 spellId);

void TrapAddEffect(CalcState *state);
void TrapAddDependent(CalcState *state);
void TrapRemoveDependent(CalcState *state);
void TrapPrevent(CalcState *state);  // veto a preadd (condition immunity)
void TrapRemoveEffect(CalcState *state);
void TrapConcentrate(CalcState *state);
void TrapNoConcentration(CalcState *state);
void TrapAddSpellEffect(CalcState *state);
