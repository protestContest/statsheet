#pragma once
#include "calc.h"
#include "card.h"
#include "view.h"
#include "instance.h"

#define ITEM_WEARABLE  1
#define ITEM_ATTUNABLE 2
#define ITEM_CONTAINER 4
#define ITEM_HOLDABLE  16

/*
Items are the inventory: a definition — an 'I' card — carries flags,
lifecycle expressions, hooks, private state slots, and an optional widget
row; each entry is an 'I' instance in the store (model.md "Equipment").

Lifecycle expressions run at that item's transitions (not global hooks):
onadd/onremove at possession, onequip/onunequip for wearables,
onattune/onunattune for attunables, and onuse — whose single return value
signals consumption (1 = decrement the quantity, 0 = keep).

An item's policy is about stacking: a `policy: many` def stacks as one
entry with a count (and declares no state; the packer rejects it); every
other def makes each acquisition its own entry, so a stateful item never
stacks (two wands, two charge pools). An entry's Source is its container.
*/
typedef Instance Item;

// a container is an Item whose def carries the `container` flag; it holds
// other entries (their Source is its id) and an open/closed state.
bool ItemIsContainer(Card *def);
u32  ItemCount(Item *item);      // a stack's count; 1 for any other entry
void RemoveItemInstance(Item *item);  // the kind's remover (instance.h)
Item *ItemById(u32 id);                       // the entry with that id, or nil (0 = nil)
void SetItemOpen(u32 n, bool open);          // toggle a container's state
// set an entry's container (0 = top level); alerts on a non-container target
void PutItemIn(u32 entryId, u32 containerId);
void PackLooseGear(void);  // creation's end: loose gear into the first container
void TakeItemOut(u32 n);                      // back to the top level
bool ContainerIsEmpty(Item *container);      // no entry points at it

void InitItems(void);
// an item's own Use time (each instance keeps its own, set from its card's
// `time` when added; ^SetTime changes it): "Action", "Bonus Action", "Reaction"
u32 ItemTime(Item *item);
void SetItemTime(Item *item, u32 time);
void TrapSetTime(CalcState *state);  // time ^SetTime
u32 ItemFlags(Card *def);   // the def's ITEM_* flags attribute
char *ItemOnUse(Card *def); // the def's onuse code, nil when absent
char *ItemOnEdit(Card *def); // the def's onedit code, nil when absent
void EditItemAt(u32 n);      // run onedit (correction; no consumption)

u32 NumItems(void);
Item *ItemAt(u32 n);
u32 AddItem(u32 nameHash, i32 quantity, u32 variant);  // returns the new/bumped entry's id (0 = a bundle)
// character creation's starting equipment: expand the class + background
// option-A `contains:` manifests with top-level names deduped at the max
// quantity offered (design.md "Character Creation"); either may be nil
// a restored entry (save.c): its row and hooks by scope, no lifecycle code
void RestoreItem(Item *item);
void RebuildItemView(Item *item);  // ^SetState: viewdef is a function of state
void DropItemAt(u32 n);  // one unit; the entry leaves when it empties
bool UseItemAt(u32 n);  // the Use; whether it went ahead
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

void NotifyItemState(void);  // repaint rows bound to state

// ^Equipped -- 0|1 / ^Attuned -- 0|1 (against the current entity)
void TrapAddItem(CalcState *state);
void TrapHasItem(CalcState *state);
void TrapRemoveItem(CalcState *state);
void TrapPay(CalcState *state);  // <quantity> <name> ^AddItem -- entryId
void TrapPutItemIn(CalcState *state);  // <entryId> <containerId> ^PutItemIn
void TrapEquipped(CalcState *state);
void TrapAttuned(CalcState *state);
