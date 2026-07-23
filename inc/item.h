#pragma once
#include "calc.h"
#include "card.h"
#include "view.h"

#define ITEM_WEARABLE  1
#define ITEM_ATTUNABLE 2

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
hook owner), and widget bindings run. Stateless items stack into one entry
by quantity; stateful items never stack, so each instance keeps its own
state (two wands, two charge pools).
*/

typedef struct Item {
  Card *def;
  i32 quantity;
  bool equipped;
  bool attuned;
  bool open;             // a container's open/closed state (design.md)
  struct Item *container;  // the container holding this entry, or nil (top-level)
  i32 *state;  // per-instance values, parallel to def->slots
  View *view;  // built widget row, or nil
} Item;

// a container is an Item whose def is category Containers; it holds other
// entries (their `container` points at it) and has an open/closed state.
bool ItemIsContainer(Card *def);
void SetItemOpen(u32 n, bool open);          // toggle a container's state
void PutItemInContainer(u32 itemN, u32 containerN);  // place an entry inside
void TakeItemOut(u32 n);                      // back to the top level
bool ContainerIsEmpty(Item *container);      // no entry points at it

void InitItems(void);
u32 ItemFlags(Card *def);   // the def's ITEM_* flags attribute
char *ItemOnUse(Card *def); // the def's onuse code, nil when absent
char *ItemOnEdit(Card *def); // the def's onedit code, nil when absent
void EditItemAt(u32 n);      // run onedit (correction; no consumption)

u32 NumItems(void);
Item *ItemAt(u32 n);
void AddItem(u32 nameHash, i32 quantity);
// restore an entry from a save (save.c): flags = quantity<<16 | equip<<0 | attune<<1
void RestoreItem(Card *def, u32 flags, i32 *state, u32 stateLen);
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

// the entity's named state slot when it's an inventory instance; nil when
// the entity is some other card (the ^State resolution chain — see traps.c)
i32 *ItemStateSlot(void *entity, u32 nameHash);
void NotifyItemState(void);  // repaint rows bound to state

// ^Equipped -- 0|1 / ^Attuned -- 0|1 (against the current entity)
void TrapAddItem(CalcState *state);  // <quantity> <name> ^AddItem
void TrapEquipped(CalcState *state);
void TrapAttuned(CalcState *state);
