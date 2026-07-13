#pragma once
#include "calc.h"
#include "feature.h"  // HookDef, StatDef

/*
An effect is any ongoing state: a condition, concentration, an active spell.
Effects are the card kind whose assignment changes constantly — a definition
carries a name, description, optional widget row, optional add/remove
expressions, hook behaviors, and private state slots; instances are added
and removed all session.

An instance is (def, version): the name identifies the definition, the
version disambiguates instances. Version 0 is a singleton — re-adding
replaces the instance (AddEffect is idempotent); coexisting effects derive
the version from their source as an interned string hash (Concentration's
is the spell id), displayed as "Name (Version)". State is instance-scoped,
so stateful instances coexist freely (each casting its own tracker).

Instances are heap-allocated: their addresses are hook owners and the
current entity, so they must be stable. Add: initialize state, build the
row, register owned hooks, run onAdd. Remove: run onRemove, unregister,
free — effects apply and undo their stat changes in onAdd/onRemove (deltas
only). Hook firing snapshots callbacks, so an effect may remove itself
from its own hook.
*/

typedef struct {
  char *name;
  char *description;
  char *viewDef;   // optional widget row (state, duration labels)
  char *onAdd;
  char *onRemove;
  u32 numHooks;
  HookDef *hooks;
  u32 numState;
  StatDef *stateDefs;  // named private slots with initial values
} EffectDef;

typedef struct {
  EffectDef *def;
  u32 version;
  char *label;  // "Name" or "Name (Version)"; owned when versioned
  View *view;   // built widget row, or nil
  i32 *state;   // per-instance values, parallel to def->stateDefs
} Effect;

void InitEffects(void);
void DefineEffect(EffectDef *def);
u32 NumEffectDefs(void);
EffectDef *GetEffectDefAt(u32 n);
EffectDef *FindEffectDef(u32 nameHash);

u32 NumActiveEffects(void);
Effect *ActiveEffectAt(u32 n);
void AddEffect(u32 nameHash, u32 version);
// restore an active instance from a save (save.c): saved version + state, no onAdd
void RestoreEffect(EffectDef *def, u32 version, i32 *state, u32 stateLen);
void RemoveEffectAt(u32 n);
void RemoveEffectNamed(u32 nameHash);  // every instance of the name
u32 EffectsVersion(void);              // bumps on any add/remove
void ObserveEffects(void (*fn)(void)); // notified on any add/remove

// the instance whose row is being built, for viewDef traps (^SpellDuration)
Effect *BuildingEffect(void);

// the entity's named state slot when it's an active effect instance; nil
// when the entity is some other card (the ^State resolution chain)
i32 *EffectStateSlot(void *entity, u32 nameHash);
void NotifyEffectState(void);  // repaint rows bound to state
Effect *EffectForEntity(void *entity);  // the entity as an instance, or nil

// the card details (card_detail.c); instances of the generic "Spell"
// tracker route to their spell's card
void RunEffectDetail(Effect *effect);
void RunEffectDefDetail(EffectDef *def);

// <version> <name> ^AddEffect / <name> ^RemoveEffect /
// <spellId> ^Concentrate (replace-then-add with the spell as version) /
// <spellId> ^AddSpellEffect (the ongoing-spell row for a cast)
void TrapAddEffect(CalcState *state);
void TrapRemoveEffect(CalcState *state);
void TrapConcentrate(CalcState *state);
void TrapNoConcentration(CalcState *state);
void TrapAddSpellEffect(CalcState *state);
