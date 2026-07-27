#pragma once
#include "kit.h"

/*
The shared instance model (design.md "The instance model"). Every assigned
card of every kind — features, effects, items, learned spells — is an
instance carrying one identity: its ID, a per-character counter value.

The counter is a single monotonic sequence shared by all four kinds, never
reused, 0 reserved as the sentinel (no parent, top level, player/system
source). It generalizes items' old entry-id counter; it persists with the
save and resets at character init.
*/
void InitInstances(void);          // reset the counter (character init)
u32  NewInstanceId(void);          // allocate the next id (0 never returned)
u32  PeekNextInstanceId(void);     // the counter's next value, for the save
void SetNextInstanceId(u32 next);  // restore the counter (save load)

/*
The one cascade rule: unassigning an instance unassigns every instance of
ANY kind whose Source points at it, recursively. Each kind removes its own
sourced instances and re-enters here for their footprints, so a revoked
feature takes its granted features, applied effects, and learned spells,
and a dropped container takes its contents. Source 0 (player/system) never
cascades. Callers pass the removed instance's own ID.
*/
void CascadeBySource(u32 sourceId);
