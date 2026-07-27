#include "instance.h"
#include "feature.h"
#include "effect.h"
#include "item.h"
#include "spells.h"

/*
The shared instance-id counter and the unified cascade (design.md "The
instance model"). This module owns nothing about any kind's data — it holds
the counter and routes the cascade to each kind's by-source remover, which
re-enters CascadeBySource for the instances it removes.
*/

static u32 nextId = 1;  // 0 is the sentinel; ids are never reused

void InitInstances(void) { nextId = 1; }

u32 NewInstanceId(void) { return nextId++; }

u32 PeekNextInstanceId(void) { return nextId; }

void SetNextInstanceId(u32 next) { nextId = next; }

/*
Remove everything sourced by `sourceId`, across every kind. The removers
each recurse through here for what they remove (an effect's dependents, a
container's contents, a granted feature's own footprint), so one call
unwinds a whole tree. Items participate through `containedIn` — a
container's contents point at it — while gear keeps no grantor tag, so a
feature revoke never touches inventory (no item's source is a feature id).
*/
void CascadeBySource(u32 sourceId)
{
  if (!sourceId) return;
  RevokeBySource(sourceId);        // features granted by it
  RemoveEffectsBySource(sourceId); // effects it applied
  ForgetSpellsBySource(sourceId);  // spells it learned
  DropItemsBySource(sourceId);     // items contained in it
}
