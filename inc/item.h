#pragma once
#include "calc.h"
#include "card.h"
#include "view.h"

#define ITEM_WEARABLE  1
#define ITEM_ATTUNABLE 2
#define ITEM_CONTAINER 4
#define ITEM_COUNTABLE 8  // acquisitions stack as ONE instance whose count is
                          // its first (and only) state slot (design.md
                          // "Inventory"); a def with other declared state
                          // must not be countable (the packer rejects it)

/*
Items are the third member of the feature/effect family, with a lifecycle
keyed to possession. A definition — an 'I' card — carries flags, lifecycle
expressions, hooks, private state slots, and an optional widget row; see
design.md "Inventory".

Lifecycle expressions run at that item's transitions (not global hooks):
onadd/onremove at possession, onequip/onunequip for wearables,
onattune/onunattune for attunables, and onuse — whose single return value
signals consumption (1 = decrement the quantity, 0 = keep).

Private state is instance-scoped: named slots declared in the definition,
initialized per instance, read and written by ^State/^SetState against the
current entity — set while an item's expressions, hook callbacks (via the
hook owner), and widget bindings run. A `countable` def stacks as one entry
whose count is its first (and only) state slot; every other def makes each
acquisition its own entry, so a stateful item never stacks (two wands, two
charge pools).
*/

typedef struct Item {
  Card *def;
  u32 id;                // instance id (design.md "The instance model"): the
                         // shared per-character counter value; never 0
  u32 containedIn;       // the Source field: the holding container's id, or 0
                         // (top-level). One parent pointer, per-kind meaning
  bool equipped;
  bool attuned;
  bool open;             // a container's open/closed state (design.md)
  i32 *state;  // per-instance values, parallel to def->slots; a countable
               // def's count is state[0]
  View *view;  // built widget row, or nil
} Item;

// a container is an Item whose def carries the `container` flag; it holds
// other entries (their `containedIn` names its id) and an open/closed state.
bool ItemIsContainer(Card *def);
bool ItemCountable(Card *def);   // the def carries the `countable` flag
u32  ItemCount(Item *item);      // a countable entry's count (state[0]); else 1
// the unified cascade's item leg: drop every entry contained in `sourceId`
// (a dropped container takes its contents; design.md "The instance model")
void DropItemsBySource(u32 sourceId);
Item *ItemById(u32 id);                       // the entry with that id, or nil (0 = nil)
void SetItemOpen(u32 n, bool open);          // toggle a container's state
// set an entry's container (0 = top level); alerts on a non-container target
void PutItemIn(u32 entryId, u32 containerId);
void TakeItemOut(u32 n);                      // back to the top level
bool ContainerIsEmpty(Item *container);      // no entry points at it

void InitItems(void);
u32 ItemFlags(Card *def);   // the def's ITEM_* flags attribute
char *ItemOnUse(Card *def); // the def's onuse code, nil when absent
char *ItemOnEdit(Card *def); // the def's onedit code, nil when absent
void EditItemAt(u32 n);      // run onedit (correction; no consumption)

u32 NumItems(void);
Item *ItemAt(u32 n);
u32 AddItem(u32 nameHash, i32 quantity);  // returns the new/bumped entry's id (0 = a bundle)
// character creation's starting equipment: expand the class + background
// option-A `contains:` manifests with top-level names deduped at the max
// quantity offered (design.md "Character Creation"); either may be nil
void ExpandStartingEquipment(char *classManifest, char *bgManifest);
// restore an entry from a save (save.c): flags = equip<<0 | attune<<1 |
// open<<2 (a countable entry's count rides in state[0], not flags)
void RestoreItem(Card *def, u32 flags, u32 id, u32 containedIn, i32 *state, u32 stateLen);
void RebuildItemView(Item *item);  // ^SetState: viewdef is a function of state
void DropItemAt(u32 n);  // one unit; the entry leaves when it empties
void UseItemAt(u32 n);
void SetItemEquipped(u32 n, bool on);
void SetItemAttuned(u32 n, bool on);
u32 NumAttuned(void);
u32 ItemsVersion(void);               // bumps on any inventory change
void ObserveItems(void (*fn)(void));  // notified on any inventory change

// the current entity (see hooks.h SetCurrentEntity) when it's an item
// instance, verified against the table; nil when it's some other card
Item *CurrentItem(void);
Item *ItemForEntity(void *entity);  // the entity as an instance, or nil
void RunItemDefDetail(Card *def);   // the card detail (card_detail.c)
// the scan preview's presentation: the item detail with a footer button;
// true when the button closed it
bool RunItemDefDetailButton(Card *def, char *button);

// the entity's named state slot when it's an inventory instance; nil when
// the entity is some other card (the ^State resolution chain — see traps.c)
i32 *ItemStateSlot(void *entity, u32 nameHash);
void NotifyItemState(void);  // repaint rows bound to state

// ^Equipped -- 0|1 / ^Attuned -- 0|1 (against the current entity)
void TrapAddItem(CalcState *state);  // <quantity> <name> ^AddItem -- entryId
void TrapPutItemIn(CalcState *state);  // <entryId> <containerId> ^PutItemIn
void TrapEquipped(CalcState *state);
void TrapAttuned(CalcState *state);
