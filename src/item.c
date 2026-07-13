#include "item.h"
#include "save.h"
#include "hooks.h"
#include "kit.h"
#include "views.h"

static ItemDef **defined = 0;  // vec of definitions
static Item **items = 0;       // vec of instance pointers (stable addresses:
                               // instances are hook owners)
static u32 itemsVersion = 0;
static void (*changedFn)(void) = nil;

void ObserveItems(void (*fn)(void))
{
  changedFn = fn;
}

static void NotifyItems(void)
{
  itemsVersion++;
  if (changedFn) changedFn();
}

void DefineItem(ItemDef *def)
{
  VecPush(defined, def);
}

u32 NumItemDefs(void)
{
  return VecCount(defined);
}

ItemDef *GetItemDefAt(u32 n)
{
  Assert(n < VecCount(defined));
  return defined[n];
}

ItemDef *FindItemDef(u32 nameHash)
{
  for (u32 i = 0; i < VecCount(defined); i++) {
    if (HashStr(defined[i]->name) == nameHash) return defined[i];
  }
  return nil;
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

// onUse leaves exactly one value: 1 consumes a unit, 0 keeps it
static i32 RunItemUse(Item *item)
{
  void *prev = SetCurrentEntity(item);
  CalcState st;
  InitCalcState(&st);
  st.pc = (u8*)item->def->onUse;
  Eval(&st);
  Assert(st.top == 1);
  i32 consumed = st.stack[0];
  st.top = 0;
  FreeContext(&st);
  SetCurrentEntity(prev);
  return consumed;
}

static Item *NewItem(ItemDef *def, i32 quantity)
{
  Item *item = Alloc(sizeof(Item));
  item->def = def;
  item->quantity = quantity;
  item->equipped = false;
  item->attuned = false;
  item->state = 0;
  for (u32 i = 0; i < def->numState; i++) {
    VecPush(item->state, def->state[i].value);
  }
  item->view = nil;
  // in the table first: CurrentItem verifies entities against it, and the
  // view build and onAdd both run as this instance
  VecPush(items, item);
  if (def->viewDef) {
    void *prev = SetCurrentEntity(item);  // bindings may read state at build
    item->view = (View*)BuildWidgetRow(def->viewDef);
    SetCurrentEntity(prev);
  }
  RegisterScopeHooks(def->hooks, def->numHooks, SCOPE_ASSIGNED, item);
  RunItemCode(item, def->onAdd);
  return item;
}

/*
Stateless items stack: adding more of one raises its entry's quantity.
Stateful items get one entry per instance so each keeps its own state.
*/
void AddItem(u32 nameHash, i32 quantity)
{
  ItemDef *def = FindItemDef(nameHash);
  Assert(def && quantity > 0);

  if (def->numState == 0) {
    for (u32 i = 0; i < VecCount(items); i++) {
      if (items[i]->def == def) {
        items[i]->quantity += quantity;
        NotifyItems();
        return;
      }
    }
    NewItem(def, quantity);
  } else {
    for (i32 n = 0; n < quantity; n++) NewItem(def, 1);
  }
  NotifyItems();
}

/*
Rebuild an inventory entry from a save (see save.c). flags packs quantity in
the high half and the equipped/attuned bits in the low half. State and the
worn/attuned status are restored directly, with hooks registered by scope —
no onAdd/onEquip/onAttune re-run (their deltas are in the saved adjustments).
*/
void RestoreItem(ItemDef *def, u32 flags, i32 *state, u32 stateLen)
{
  Item *item = Alloc(sizeof(Item));
  item->def = def;
  item->quantity = (i32)(flags >> 16);
  item->equipped = (flags & 1) != 0;
  item->attuned = (flags & 2) != 0;
  item->state = 0;
  for (u32 i = 0; i < def->numState; i++) {
    VecPush(item->state, i < stateLen ? state[i] : def->state[i].value);
  }
  item->view = nil;
  VecPush(items, item);
  if (def->viewDef) {
    void *prev = SetCurrentEntity(item);
    item->view = (View*)BuildWidgetRow(def->viewDef);
    SetCurrentEntity(prev);
  }
  RegisterScopeHooks(def->hooks, def->numHooks, SCOPE_ASSIGNED, item);
  if (item->equipped) RegisterScopeHooks(def->hooks, def->numHooks, SCOPE_EQUIPPED, item);
  if (item->attuned) RegisterScopeHooks(def->hooks, def->numHooks, SCOPE_ATTUNED, item);
  NotifyItems();
}

static void RemoveEntry(u32 n)
{
  Item *item = items[n];
  ItemDef *def = item->def;

  // leaving possession unwinds the deeper states first
  if (item->attuned) {
    RunItemCode(item, def->onUnattune);
    item->attuned = false;
  }
  if (item->equipped) {
    RunItemCode(item, def->onUnequip);
    item->equipped = false;
  }
  RunItemCode(item, def->onRemove);
  UnregisterAllOwned(item);
  if (item->view) DestroyView(item->view);
  FreeVec(item->state);
  Free(item);
  VecDelete(items, n);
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
  if (!item->def->onUse) return;
  if (RunItemUse(item)) {
    DropItemAt(n);
  } else {
    NotifyItems();  // state likely changed (charges)
  }
}

// the equip window: register the item's equipped-scope hooks and run onEquip
// on the way in, run onUnequip and drop them on the way out (design.md "Cards")
void SetItemEquipped(u32 n, bool on)
{
  Assert(n < VecCount(items));
  Item *item = items[n];
  ItemDef *def = item->def;
  Assert(def->flags & ITEM_WEARABLE);
  if (item->equipped == on) return;
  item->equipped = on;
  if (on) {
    RegisterScopeHooks(def->hooks, def->numHooks, SCOPE_EQUIPPED, item);
    RunItemCode(item, def->onEquip);
  } else {
    RunItemCode(item, def->onUnequip);
    UnregisterScopeHooks(def->hooks, def->numHooks, SCOPE_EQUIPPED, item);
  }
  NotifyItems();
}

void SetItemAttuned(u32 n, bool on)
{
  Assert(n < VecCount(items));
  Item *item = items[n];
  ItemDef *def = item->def;
  Assert(def->flags & ITEM_ATTUNABLE);
  if (item->attuned == on) return;
  item->attuned = on;
  if (on) {
    RegisterScopeHooks(def->hooks, def->numHooks, SCOPE_ATTUNED, item);
    RunItemCode(item, def->onAttune);
  } else {
    RunItemCode(item, def->onUnattune);
    UnregisterScopeHooks(def->hooks, def->numHooks, SCOPE_ATTUNED, item);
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
    ItemDef *def = items[i]->def;
    for (u32 n = 0; n < def->numState; n++) {
      if (HashStr(def->state[n].name) == nameHash) return &items[i]->state[n];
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

// ROM-defined items ---------------------------------------------------------

/*
Weapons offer their attacks through "listattacks" entries in their hook
arrays, so the offer lives exactly while possessed — nobody "equips" a
dagger. Each entry answers (action, label, description); the action builds
the attack record with stat references resolving live and runs the flow
with ^Attack. A versatile weapon carries an entry per grip.
*/
static HookDef quarterstaffHooks[] = {
  {"listattacks",
      "[{\"Quarterstaff\" {4 {1 20 MeleeAttackMod}} {8 {1 6 ModSTR}}"
      " \"Bludgeoning\"} ^Attack]"
      " \"Quarterstaff\" \"1d6 Bludgeoning\" ^Format", SCOPE_ASSIGNED},
  {"listattacks",
      "[{\"Quarterstaff (2H)\" {4 {1 20 MeleeAttackMod}} {8 {1 8 ModSTR}}"
      " \"Bludgeoning\"} ^Attack]"
      " \"Quarterstaff (2H)\" \"1d8 Bludgeoning\" ^Format", SCOPE_ASSIGNED},
};

static ItemDef quarterstaff = {
  "Quarterstaff",
  "Simple melee weapon, 1d6 bludgeoning, versatile (1d8)",
  0, nil,
  nil, nil,
  nil, nil, nil, nil, nil,
  ArrayCount(quarterstaffHooks), quarterstaffHooks,
  0, nil,
};

// finesse: the better of STR and DEX drives both rolls
static HookDef daggerHooks[] = {
  {"listattacks",
      "[{\"Dagger\" {4 {1 20 FinesseAttackMod}} {8 {1 4 FinesseMod}}"
      " \"Piercing\"} ^Attack]"
      " \"Dagger\" \"1d4 Piercing\" ^Format", SCOPE_ASSIGNED},
};

static ItemDef dagger = {
  "Dagger",
  "Simple melee weapon, 1d4 piercing, finesse, light, thrown (20/60)",
  0, nil,
  nil, nil,
  nil, nil, nil, nil, nil,
  ArrayCount(daggerHooks), daggerHooks,
  0, nil,
};

// worn AC changes apply as deltas, the effects convention
static ItemDef shield = {
  "Shield",
  "+2 AC while wielded",
  ITEM_WEARABLE, nil,
  nil, nil,
  "AC 2 + \"AC\" ^Set",
  "AC 2 - \"AC\" ^Set",
  nil, nil, nil,
  0, nil,
  0, nil,
};

/*
The potion heals through the roll dialog (item dice always roll for real)
and the ^Heal trap (caps and temp-HP ordering); a dismissed dialog leaves
the potion unconsumed.
*/
static ItemDef healingPotion = {
  "Potion of Healing",
  "Drink to regain 2d4 + 2 hit points",
  0, nil,
  nil, nil, nil, nil, nil, nil,
  "{16 {2 4 2}} {0 0} 0 \"Healing\" 0 ^Roll"
  " : 0 < [_ 0] ?"
  " ^Heal 1",
  0, nil,
  0, nil,
};

/*
The wand: attunable, 7 charges in private state shown as pips on its row,
recharging at rest through its own hook (owned, so ^State reaches this
instance). Use expends a charge and casts through the normal machinery.
*/
static HookDef wandHooks[] = {
  {"longrest",
      "\"charges\" ^State 4 + 6 ^Rand +"
      " : 7 > [_ 7 \"charges\" ^SetState] ?"
      " \"charges\" ^SetState", SCOPE_ASSIGNED},
};

static StatDef wandState[] = {
  {"charges", 7},
};

static ItemDef wand = {
  "Wand of Magic Missiles",
  "7 charges; expend 1 to cast Magic Missile. Regains 1d6+4 at dawn",
  ITEM_ATTUNABLE,
  "^Spacing [7 7 \"charges\" ^State -] ^Charges",
  nil, nil, nil, nil, nil, nil,
  "^Attuned 1 < [\"Not attuned\" ^Alert 0] ?"
  " \"charges\" ^State 1 < [\"No charges\" ^Alert 0] ?"
  " \"charges\" ^State 1 - \"charges\" ^SetState"
  " \"Magic Missile\" 0 ^ExpendCast 0",
  ArrayCount(wandHooks), wandHooks,
  ArrayCount(wandState), wandState,
};

void InitItems(void)
{
  DefineItem(&quarterstaff);
  DefineItem(&dagger);
  DefineItem(&shield);
  DefineItem(&healingPotion);
  DefineItem(&wand);

  if (HasSave()) return;  // a saved game restores the inventory
  // a starter loadout, until level-up and card scanning build the real one
  AddItem(HashStr("Quarterstaff"), 1);
  AddItem(HashStr("Dagger"), 1);
  AddItem(HashStr("Potion of Healing"), 3);
  AddItem(HashStr("Wand of Magic Missiles"), 1);
}
