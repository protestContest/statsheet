#pragma once
#include "calc.h"
#include "feature.h"  // HookDef, StatDef

/*
An effect is any ongoing state: a condition, concentration, an active spell.
Effects are features with a different lifecycle — a definition carries a
name, description, optional widget row, optional add/remove expressions,
hook behaviors, and owned stats; instances are added and removed constantly
during play.

An instance is (def, version): the name identifies the definition, the
version disambiguates instances. Version 0 is a singleton — re-adding
replaces the instance (AddEffect is idempotent); coexisting effects derive
the version from their source as an interned string hash (Concentration's
is the spell id), displayed as "Name (Version)". Stat-owning effects must
be singletons: stats are name-keyed, so instances would collide.

Add: define stats, register hooks, run onAdd, build the row. Remove: run
onRemove, unregister hooks, remove stats — effects apply and undo their
stat changes in onAdd/onRemove. Hook firing snapshots callbacks, so an
effect may remove itself from its own hook.
*/

typedef struct {
  char *name;
  char *description;
  char *viewDef;   // optional widget row (state, duration labels)
  char *onAdd;
  char *onRemove;
  u32 numHooks;
  HookDef *hooks;
  u32 numStats;
  StatDef *stats;
} EffectDef;

typedef struct {
  EffectDef *def;
  u32 version;
  char *label;  // "Name" or "Name (Version)"; owned when versioned
  View *view;   // built widget row, or nil
} Effect;

void InitEffects(void);
void DefineEffect(EffectDef *def);
u32 NumEffectDefs(void);
EffectDef *GetEffectDefAt(u32 n);
EffectDef *FindEffectDef(u32 nameHash);

u32 NumActiveEffects(void);
Effect *ActiveEffectAt(u32 n);
void AddEffect(u32 nameHash, u32 version);
void RemoveEffectAt(u32 n);
void RemoveEffectNamed(u32 nameHash);  // every instance of the name
u32 EffectsVersion(void);              // bumps on any add/remove
void ObserveEffects(void (*fn)(void)); // notified on any add/remove

// the instance whose row is being built, for viewDef traps (^SpellDuration)
Effect *BuildingEffect(void);

// <version> <name> ^AddEffect / <name> ^RemoveEffect /
// <spellId> ^Concentrate (replace-then-add with the spell as version) /
// <spellId> ^AddSpellEffect (the ongoing-spell row for a cast)
void TrapAddEffect(CalcState *state);
void TrapRemoveEffect(CalcState *state);
void TrapConcentrate(CalcState *state);
void TrapAddSpellEffect(CalcState *state);
