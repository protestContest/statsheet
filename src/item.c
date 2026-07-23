#include "item.h"
#include "save.h"
#include "hooks.h"
#include "kit.h"
#include "ui.h"
#include "views.h"

/*
Item definitions are 'I' cards, loaded by the card layer (the ROM set and
scans alike); this module owns the inventory entries.
*/

static Item **items = 0;  // vec of instance pointers (stable addresses:
                          // instances are hook owners)
static u32 itemsVersion = 0;
static void (*changedFn)(void) = nil;

static u32 hFlags, hViewdef, hOnAdd, hOnRemove;
static u32 hOnEquip, hOnUnequip, hOnAttune, hOnUnattune, hOnUse, hOnEdit;

u32 ItemFlags(Card *def)
{
  return (u32)CardInt(def, hFlags, 0);
}

char *ItemOnUse(Card *def)
{
  return CardCode(def, hOnUse);
}

char *ItemOnEdit(Card *def)
{
  return CardCode(def, hOnEdit);
}

void ObserveItems(void (*fn)(void))
{
  changedFn = fn;
}

static void NotifyItems(void)
{
  itemsVersion++;
  if (changedFn) changedFn();
}

u32 NumItems(void)
{
  return VecCount(items);
}

Item *ItemAt(u32 n)
{
  Assert(n < VecCount(items));
  return items[n];
}

u32 ItemsVersion(void)
{
  return itemsVersion;
}

// entity pointers are untyped (spells and features own hooks too), so the
// getters verify against the instance table before handing out typed
// pointers — one link of the kind chain
Item *ItemForEntity(void *entity)
{
  for (u32 i = 0; i < VecCount(items); i++) {
    if (items[i] == (Item*)entity) return items[i];
  }
  return nil;
}

Item *CurrentItem(void)
{
  return ItemForEntity(CurrentEntity());
}

// lifecycle expressions run with the instance as the current entity
static void RunItemCode(Item *item, char *code)
{
  if (!code) return;
  void *prev = SetCurrentEntity(item);
  CalcState st;
  InitCalcState(&st);
  st.pc = (u8*)code;
  Eval(&st);
  Assert(st.top == 0);
  FreeContext(&st);
  SetCurrentEntity(prev);
}

// onuse leaves exactly one value: 1 consumes a unit, 0 keeps it
static i32 RunItemUse(Item *item)
{
  void *prev = SetCurrentEntity(item);
  CalcState st;
  InitCalcState(&st);
  st.pc = (u8*)ItemOnUse(item->def);
  Eval(&st);
  Assert(st.top == 1);
  i32 consumed = st.stack[0];
  st.top = 0;
  FreeContext(&st);
  SetCurrentEntity(prev);
  return consumed;
}

// (re)build the widget row from the def's viewdef, as this instance so
// state-reading widgets (^Label of a state slot, ^Charges) resolve against
// it. A def with no viewdef leaves view nil (the page draws just the name).
static void BuildItemView(Item *item)
{
  item->view = nil;
  char *viewDef = CardCode(item->def, hViewdef);
  if (!viewDef) return;
  void *prev = SetCurrentEntity(item);
  item->view = (View*)BuildWidgetRow(viewDef);
  SetCurrentEntity(prev);
}

// state changed: the viewdef is a pure function of state, so rebuild the
// row (a state-bound label refreshes; the page relayouts and repaints
// after). Called from ^SetState.
void RebuildItemView(Item *item)
{
  if (item->view) DestroyView(item->view);
  BuildItemView(item);
}

static Item *NewItem(Card *def, i32 quantity)
{
  Item *item = Alloc(sizeof(Item));
  item->def = def;
  item->quantity = quantity;
  item->equipped = false;
  item->attuned = false;
  item->open = false;
  item->container = nil;
  item->state = 0;
  for (u32 i = 0; i < def->numSlots; i++) {
    VecPush(item->state, CardSlots(def)[i].value);
  }
  item->view = nil;
  // in the table first: CurrentItem verifies entities against it, and the
  // view build and onadd both run as this instance
  VecPush(items, item);
  BuildItemView(item);
  RegisterCardHooks(def, SCOPE_ASSIGNED, item);
  RunItemCode(item, CardCode(def, hOnAdd));
  return item;
}

// <quantity> <name> ^AddItem: a card granting equipment (a class or
// background's starting gear, a pack's contents). An unknown name alerts
// rather than crashing — like ^GrantFeature, so an unauthored content
// item is reported, not fatal.
void TrapAddItem(CalcState *state)
{
  Assert(state->top >= 2);
  u32 name = (u32)state->stack[--state->top];
  i32 quantity = state->stack[--state->top];
  if (!FindCard('I', name)) {
    Alert("That item isn't in the app yet - add it at the table");
    return;
  }
  AddItem(name, quantity);
}

// a container (category Containers) holds other entries and carries an
// open/closed state, so it never stacks — each is its own entry
bool ItemIsContainer(Card *def)
{
  static u32 hCat = 0, hContainers = 0;
  if (!hCat) { hCat = HashStr("category"); hContainers = HashStr("Containers"); }
  return CardStringHash(def, hCat) == hContainers;
}

void SetItemOpen(u32 n, bool open)
{
  Assert(n < VecCount(items));
  items[n]->open = open;
  NotifyItems();
}

void PutItemInContainer(u32 itemN, u32 containerN)
{
  Assert(itemN < VecCount(items) && containerN < VecCount(items));
  items[itemN]->container = items[containerN];
  NotifyItems();
}

void TakeItemOut(u32 n)
{
  Assert(n < VecCount(items));
  items[n]->container = nil;
  NotifyItems();
}

bool ContainerIsEmpty(Item *container)
{
  for (u32 i = 0; i < VecCount(items); i++) {
    if (items[i]->container == container) return false;
  }
  return true;
}

// a bundle's contents run with no current entity — ^AddItem is global
static void RunContents(char *code)
{
  void *prev = SetCurrentEntity(nil);
  CalcState st;
  InitCalcState(&st);
  st.pc = (u8*)code;
  Eval(&st);
  Assert(st.top == 0);
  FreeContext(&st);
  SetCurrentEntity(prev);
}

/*
Stateless items stack: adding more of one raises its entry's quantity.
Stateful items get one entry per instance so each keeps its own state.
A PACK is a bundle: a `contents` code attribute expands into its items
(each a `^AddItem`) and the pack itself is not kept — the Backpack it
lists is one of those items.
*/
void AddItem(u32 nameHash, i32 quantity)
{
  Card *def = FindCard('I', nameHash);
  Assert(def && quantity > 0);

  char *contents = CardCode(def, HashStr("contents"));
  if (contents) {
    for (i32 n = 0; n < quantity; n++) RunContents(contents);
    return;  // the inner ^AddItem calls already notified
  }

  if (def->numSlots == 0 && !ItemIsContainer(def)) {
    for (u32 i = 0; i < VecCount(items); i++) {
      if (items[i]->def == def) {
        items[i]->quantity += quantity;
        NotifyItems();
        return;
      }
    }
    NewItem(def, quantity);
  } else {
    // stateful items and containers each get their own entry
    for (i32 n = 0; n < quantity; n++) NewItem(def, 1);
  }
  NotifyItems();
}

/*
Rebuild an inventory entry from a save (see save.c). flags packs quantity in
the high half and the equipped/attuned bits in the low half. State and the
worn/attuned status are restored directly, with hooks registered by scope —
no onadd/onequip/onattune re-run (their deltas are in the saved adjustments).
*/
void RestoreItem(Card *def, u32 flags, i32 *state, u32 stateLen)
{
  Item *item = Alloc(sizeof(Item));
  item->def = def;
  item->quantity = (i32)(flags >> 16);
  item->equipped = (flags & 1) != 0;
  item->attuned = (flags & 2) != 0;
  item->open = (flags & 4) != 0;
  item->container = nil;  // linked in a second pass once all entries exist
  item->state = 0;
  for (u32 i = 0; i < def->numSlots; i++) {
    VecPush(item->state, i < stateLen ? state[i] : CardSlots(def)[i].value);
  }
  item->view = nil;
  VecPush(items, item);
  BuildItemView(item);
  RegisterCardHooks(def, SCOPE_ASSIGNED, item);
  if (item->equipped) RegisterCardHooks(def, SCOPE_EQUIPPED, item);
  if (item->attuned) RegisterCardHooks(def, SCOPE_ATTUNED, item);
  NotifyItems();
}

// unwind and free a single entry (its contents handled by the caller)
static void RemoveOne(Item *item)
{
  Card *def = item->def;

  // leaving possession unwinds the deeper states first
  if (item->attuned) {
    RunItemCode(item, CardCode(def, hOnUnattune));
    item->attuned = false;
  }
  if (item->equipped) {
    RunItemCode(item, CardCode(def, hOnUnequip));
    item->equipped = false;
  }
  RunItemCode(item, CardCode(def, hOnRemove));
  UnregisterAllOwned(item);
  if (item->view) DestroyView(item->view);
  FreeVec(item->state);
  for (u32 i = 0; i < VecCount(items); i++) {
    if (items[i] == item) { VecDelete(items, i); break; }
  }
  Free(item);
}

// remove an entry and everything inside it — a dropped container takes
// its contents (and their contents) with it. Pointer-keyed so the vec
// shifts from nested removals don't matter.
static void RemoveEntry(u32 n)
{
  Item *item = items[n];
  for (bool more = true; more; ) {
    more = false;
    for (u32 i = 0; i < VecCount(items); i++) {
      if (items[i]->container == item) {
        RemoveEntry((u32)i);  // recurse: this content may be a container too
        more = true;
        break;               // the vec shifted; rescan
      }
    }
  }
  RemoveOne(item);
}

void DropItemAt(u32 n)
{
  Assert(n < VecCount(items));
  Item *item = items[n];
  item->quantity--;
  if (item->quantity <= 0) RemoveEntry(n);
  NotifyItems();
}

void UseItemAt(u32 n)
{
  Assert(n < VecCount(items));
  Item *item = items[n];
  if (!ItemOnUse(item->def)) return;
  if (RunItemUse(item)) {
    DropItemAt(n);
  } else {
    NotifyItems();  // state likely changed (charges)
  }
}

// the correction affordance — onedit; no consumption, unlike Use
void EditItemAt(u32 n)
{
  Assert(n < VecCount(items));
  Item *item = items[n];
  if (!ItemOnEdit(item->def)) return;
  RunItemCode(item, ItemOnEdit(item->def));
  NotifyItems();
}

// the equip window: register the item's equipped-scope hooks and run onequip
// on the way in, run onunequip and drop them on the way out (design.md "Cards")
void SetItemEquipped(u32 n, bool on)
{
  Assert(n < VecCount(items));
  Item *item = items[n];
  Card *def = item->def;
  Assert(ItemFlags(def) & ITEM_WEARABLE);
  if (item->equipped == on) return;
  item->equipped = on;
  if (on) {
    RegisterCardHooks(def, SCOPE_EQUIPPED, item);
    RunItemCode(item, CardCode(def, hOnEquip));
  } else {
    RunItemCode(item, CardCode(def, hOnUnequip));
    UnregisterCardHooks(def, SCOPE_EQUIPPED, item);
  }
  NotifyItems();
}

void SetItemAttuned(u32 n, bool on)
{
  Assert(n < VecCount(items));
  Item *item = items[n];
  Card *def = item->def;
  Assert(ItemFlags(def) & ITEM_ATTUNABLE);
  if (item->attuned == on) return;
  item->attuned = on;
  if (on) {
    RegisterCardHooks(def, SCOPE_ATTUNED, item);
    RunItemCode(item, CardCode(def, hOnAttune));
  } else {
    RunItemCode(item, CardCode(def, hOnUnattune));
    UnregisterCardHooks(def, SCOPE_ATTUNED, item);
  }
  NotifyItems();
}

u32 NumAttuned(void)
{
  u32 count = 0;
  for (u32 i = 0; i < VecCount(items); i++) {
    if (items[i]->attuned) count++;
  }
  return count;
}

// traps -------------------------------------------------------------------

// the entity's named slot when it's an inventory instance, nil otherwise —
// one link of ^State's resolution chain (see traps.c)
i32 *ItemStateSlot(void *entity, u32 nameHash)
{
  for (u32 i = 0; i < VecCount(items); i++) {
    if (items[i] != (Item*)entity) continue;
    Card *def = items[i]->def;
    for (u32 n = 0; n < def->numSlots; n++) {
      if (CardSlots(def)[n].name == nameHash) return &items[i]->state[n];
    }
    Assert(false);  // the entity is an item but the slot doesn't exist
  }
  return nil;
}

// state changed under a page or dialog: repaint rows bound to it
void NotifyItemState(void)
{
  NotifyItems();
}

void TrapEquipped(CalcState *state)
{
  Item *item = CurrentItem();
  Assert(item);
  state->stack[state->top++] = item->equipped ? 1 : 0;
}

void TrapAttuned(CalcState *state)
{
  Item *item = CurrentItem();
  Assert(item);
  state->stack[state->top++] = item->attuned ? 1 : 0;
}

void InitItems(void)
{
  hFlags = HashStr("flags");
  hViewdef = HashStr("viewdef");
  hOnAdd = HashStr("onadd");
  hOnRemove = HashStr("onremove");
  hOnEquip = HashStr("onequip");
  hOnUnequip = HashStr("onunequip");
  hOnAttune = HashStr("onattune");
  hOnUnattune = HashStr("onunattune");
  hOnUse = HashStr("onuse");
  hOnEdit = HashStr("onedit");

}
