#pragma once
#include "card.h"
#include "view.h"

/*
Instances (model.md "Instances"). Every assigned card of every kind — a
granted feature, an active effect, an inventory entry, a learned spell — is
one Instance in one store, kept in id order (oldest first). The kind is the
definition's type; the feature, effect, item and spell modules are views
over the store, filtered by kind.

Ids come from one per-character counter shared by every kind, never reused;
0 means none. An instance's Source is its parent's id: the grantor, the
effect that added it, or (for items) the container holding it. Removing an
instance removes everything whose Source is its id, recursively.
*/

#define INST_EQUIPPED 1
#define INST_ATTUNED  2
#define INST_OPEN     4  // a container's open/closed state
#define INST_PREPARED 8  // a learned spell in the user's prepared list
#define INST_SLOWED   16 // worn armor whose STR requirement cut Speed by 10
#define INST_PINNED   32 // a feature in the Features page's Pinned section

typedef struct Instance {
  Card *def;      // the definition; def->type is the kind
  u32 id;
  u32 variant;    // a string hash naming which version it is; 0 = none
  u32 source;     // the parent instance's id; 0 = none
  u16 flags;      // INST_*
  u16 count;      // an item stack's units; 1 otherwise
  u8 level;       // a feature's: the character level it was granted at
  u8 time;        // an item's own Use time (ITEM_TIME_*)
  u32 price;      // an item's own price in Gold
  u32 ttl;        // an effect's time to live in rounds, 0 = none (model.md "Durations")
  i32 *state;     // vec, parallel to def->slots
  View *view;     // the built row, or nil
  bool removing;  // its removal has begun: lookups and hooks skip it
                  // (model.md "Execution rules")
} Instance;

void InitInstances(void);  // an empty store and a fresh counter
// drop every instance without running card code (a character load or an
// abandoned creation starts clean)
void ClearInstances(void);
u32  NewInstanceId(void);
u32  PeekNextInstanceId(void);     // the counter's next value, for the save
void SetNextInstanceId(u32 next);  // restore the counter (save load)

u32 NumInstances(void);
Instance *InstanceAt(u32 n);
u32 NumOfKind(u8 kind);
Instance *NthOfKind(u8 kind, u32 n);
// the live instance with that id, or nil (0, gone, or being removed)
Instance *InstanceById(u32 id);
// the entity as a store member (removing ones included), or nil
Instance *InstanceForEntity(void *entity);
// the current entity's instance id, 0 when it isn't an instance
u32 CurrentSourceId(void);
// Self as an instance: the entity's, or for a spell card its cast's
// temporary instance or its learned one; nil when none
Instance *SelfInstance(void);
Instance *OpenTempInstance(Card *def);  // an unknown spell's, for one cast
void CloseTempInstance(Instance *inst);
void FillPools(Instance *inst);  // every pool to its max
// while an entity's code runs, the instances it creates can take another
// Source: a concentration spell's take its Concentration (model.md
// "Concentration and its spell's effects"). Returns the previous override.
typedef struct { void *entity; u32 source; } SourceOverride;
SourceOverride OverrideSource(void *entity, u32 source);
void RestoreSource(SourceOverride prev);

// a new instance at the end of the store with default state; runs nothing
Instance *NewInstance(Card *def, u32 variant, u32 source);
// as NewInstance, with a saved id (restores come in id order)
Instance *PlaceInstance(Card *def, u32 id, u32 variant, u32 source);
// run code as the instance (it is the current entity); leaves nothing
void RunInstanceCode(Instance *inst, char *code);
// a feature's or effect's Use: its onuse as the instance, `-- done`
bool RunInstanceUse(Instance *inst, char *code);

// the card's policy (model.md "Instances"), for features and effects: many =
// every add is a new instance; unique = one per name
bool PolicyMany(Card *def);
bool HasPools(Card *def);  // any pool slot (the row and Edit menu show them)
// "Name", or "Name (Variant)"; permanent (interned), never freed
char *InstanceLabel(Instance *inst);
char *VariantLabel(u32 nameHash, u32 variantHash);
// the card's `variant`: what an instance of it takes when the card itself
// is assigned (a scanned "Resistance (Fire)"); 0 when it has none
u32 CardVariant(Card *def);
i32 *InstanceSlot(Instance *inst, u32 nameHash);  // nil when absent
i32 SlotIndex(Instance *inst, u32 nameHash);      // -1 when absent

/*
Typed state (model.md "Typed state"): a plain slot holds a number or a
string hash; a list slot holds its elements as a vec (nil when empty),
owned by the instance; a pool slot holds the uses spent (left = max - spent), cleared by rests.
*/
i32 *SlotList(Instance *inst, u32 slot);
void SetSlotList(Instance *inst, u32 slot, i32 *list);  // takes the vec
i32 PoolMax(Instance *inst, u32 slot);        // the max quote, live
i32 PoolRemaining(Instance *inst, u32 slot);  // capped at the max
void SetPoolRemaining(Instance *inst, u32 slot, i32 n);  // clamped, repaints
// refill every pool whose reset is in the mask (1 << POOL_SHORT, ...)
void RefillPools(u32 resets);
// state or variant changed: rebuild the instance's row and repaint it
void InstanceChanged(Instance *inst);
// the single-reactor rule: a leaving instance, or one that isn't the oldest
// live instance of its (name, variant) group, doesn't react to hooks
bool InstanceInert(Instance *inst);

/*
Removal is two-phase (model.md "Execution rules"): the kind's remover marks
the instance removing and runs its own unwinding (onremove, and the item
windows), then FinishRemove unregisters its hooks, cascades to its
children, unlinks and frees it. RemoveInstance picks the kind's remover.
*/
void RemoveInstance(Instance *inst);
void FinishRemove(Instance *inst);
void CascadeBySource(u32 sourceId);
