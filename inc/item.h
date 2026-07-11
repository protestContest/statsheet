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
void DropItemAt(u32 n);  // one unit; the entry leaves when it empties
void UseItemAt(u32 n);
void SetItemEquipped(u32 n, bool on);
void SetItemAttuned(u32 n, bool on);
u32 NumAttuned(void);
u32 ItemsVersion(void);               // bumps on any inventory change
void ObserveItems(void (*fn)(void));  // notified on any inventory change

// the current entity, for state traps and widget bindings; the items page
// sets it around row draws, and hook firing supplies it via HookOwner
Item *CurrentItem(void);
void SetCurrentItem(Item *item);

// <"name"> ^State -- value / <value> <"name"> ^SetState /
// ^Equipped -- 0|1 / ^Attuned -- 0|1 (all against the current entity)
void TrapState(CalcState *state);
void TrapSetState(CalcState *state);
void TrapEquipped(CalcState *state);
void TrapAttuned(CalcState *state);
