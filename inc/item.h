#pragma once
#include "calc.h"
#include "feature.h"  // HookDef, StatDef
#include "view.h"

#define ITEM_WEARABLE  1
#define ITEM_ATTUNABLE 2

/*
Items are the third member of the feature/effect family, with a lifecycle
keyed to possession. A definition carries flags, lifecycle expressions,
hooks, private state slots, and an optional widget row; see design.md
"Inventory".

Lifecycle expressions run at that item's transitions (not global hooks):
onAdd/onRemove at possession (weapons contribute attack records here),
onEquip/onUnequip for wearables, onAttune/onUnattune for attunables, and
onUse — whose single return value signals consumption (1 = decrement the
quantity, 0 = keep).

Private state is instance-scoped: named slots declared in the definition,
initialized per instance, read and written by ^State/^SetState against the
current entity — set while an item's expressions, hook callbacks (via the
hook owner), and widget bindings run. Stateless items stack into one entry
by quantity; stateful items never stack, so each instance keeps its own
state (two wands, two charge pools).
*/

typedef struct {
  char *name;
  char *description;
  u32 flags;
  char *viewDef;
  char *onAdd, *onRemove;
  char *onEquip, *onUnequip;
  char *onAttune, *onUnattune;
  char *onUse;
  u32 numHooks;
  HookDef *hooks;
  u32 numState;
  StatDef *state;  // named private slots with initial values
} ItemDef;

typedef struct {
  ItemDef *def;
  i32 quantity;
  bool equipped;
  bool attuned;
  i32 *state;  // per-instance values, parallel to def->state
  View *view;  // built widget row, or nil
} Item;

void InitItems(void);
void DefineItem(ItemDef *def);
u32 NumItemDefs(void);
ItemDef *GetItemDefAt(u32 n);
ItemDef *FindItemDef(u32 nameHash);

u32 NumItems(void);
Item *ItemAt(u32 n);
void AddItem(u32 nameHash, i32 quantity);
// restore an entry from a save (save.c): flags = quantity<<16 | equip<<0 | attune<<1
void RestoreItem(ItemDef *def, u32 flags, i32 *state, u32 stateLen);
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
void RunItemDefDetail(ItemDef *def);  // the card detail (card_detail.c)

// the entity's named state slot when it's an inventory instance; nil when
// the entity is some other card (the ^State resolution chain — see traps.c)
i32 *ItemStateSlot(void *entity, u32 nameHash);
void NotifyItemState(void);  // repaint rows bound to state

// ^Equipped -- 0|1 / ^Attuned -- 0|1 (against the current entity)
void TrapEquipped(CalcState *state);
void TrapAttuned(CalcState *state);
