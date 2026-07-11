#include "item.h"
#include "hooks.h"
#include "kit.h"
#include "views.h"

static ItemDef **defined = 0;  // vec of definitions
static Item **items = 0;       // vec of instance pointers (stable addresses:
                               // instances are hook owners)
static u32 itemsVersion = 0;
static Item *currentItem = nil;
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

Item *CurrentItem(void)
{
  if (currentItem) return currentItem;
  return (Item*)HookOwner();  // only items register owned hooks today
}

void SetCurrentItem(Item *item)
{
  currentItem = item;
}

// lifecycle expressions run with the instance as the current entity
static void RunItemCode(Item *item, char *code)
{
  if (!code) return;
  Item *prev = currentItem;
  currentItem = item;
  CalcState st;
  InitCalcState(&st);
  st.pc = (u8*)code;
  Eval(&st);
  Assert(st.top == 0);
  FreeContext(&st);
  currentItem = prev;
}

// onUse leaves exactly one value: 1 consumes a unit, 0 keeps it
static i32 RunItemUse(Item *item)
{
  Item *prev = currentItem;
  currentItem = item;
  CalcState st;
  InitCalcState(&st);
  st.pc = (u8*)item->def->onUse;
  Eval(&st);
  Assert(st.top == 1);
  i32 consumed = st.stack[0];
  st.top = 0;
  FreeContext(&st);
  currentItem = prev;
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
  if (def->viewDef) {
    Item *prev = currentItem;
    currentItem = item;  // bindings may read state at build time
    item->view = (View*)BuildWidgetRow(def->viewDef);
    currentItem = prev;
  }
  for (u32 i = 0; i < def->numHooks; i++) {
    RegisterOwnedHook(def->hooks[i].name, def->hooks[i].action, item);
  }
  RunItemCode(item, def->onAdd);
  VecPush(items, item);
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
  for (u32 i = 0; i < def->numHooks; i++) {
    UnregisterOwnedHook(def->hooks[i].name, def->hooks[i].action, item);
  }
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

void SetItemEquipped(u32 n, bool on)
{
  Assert(n < VecCount(items));
  Item *item = items[n];
  Assert(item->def->flags & ITEM_WEARABLE);
  if (item->equipped == on) return;
  item->equipped = on;
  RunItemCode(item, on ? item->def->onEquip : item->def->onUnequip);
  NotifyItems();
}

void SetItemAttuned(u32 n, bool on)
{
  Assert(n < VecCount(items));
  Item *item = items[n];
  Assert(item->def->flags & ITEM_ATTUNABLE);
  if (item->attuned == on) return;
  item->attuned = on;
  RunItemCode(item, on ? item->def->onAttune : item->def->onUnattune);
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

static i32 *StateSlot(Item *item, u32 nameHash)
{
  ItemDef *def = item->def;
  for (u32 i = 0; i < def->numState; i++) {
    if (HashStr(def->state[i].name) == nameHash) return &item->state[i];
  }
  Assert(false);
  return 0;
}

// <"name"> ^State: a private state slot of the current entity
void TrapState(CalcState *state)
{
  Assert(state->top >= 1);
  u32 nameHash = (u32)state->stack[--state->top];
  Item *item = CurrentItem();
  Assert(item);
  state->stack[state->top++] = *StateSlot(item, nameHash);
}

// <value> <"name"> ^SetState
void TrapSetState(CalcState *state)
{
  Assert(state->top >= 2);
  u32 nameHash = (u32)state->stack[--state->top];
  i32 value = state->stack[--state->top];
  Item *item = CurrentItem();
  Assert(item);
  *StateSlot(item, nameHash) = value;
  NotifyItems();  // rows bound to state repaint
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
Weapons contribute their attack records from possession — nobody "equips" a
dagger. The record is a name and two spec-builder quotes (attack roll,
damage roll), evaluated fresh each time the attack is made so stat
references stay live. A versatile weapon adds its two-handed record too.
*/
static ItemDef quarterstaff = {
  "Quarterstaff",
  "Simple melee weapon, 1d6 bludgeoning, versatile (1d8)",
  0, nil,
  "{\"Quarterstaff\" [{4 {1 20 MeleeAttackMod}}] [{8 {1 6 ModSTR}}]} ^AddAttack"
  " {\"Quarterstaff (2H)\" [{4 {1 20 MeleeAttackMod}}] [{8 {1 8 ModSTR}}]} ^AddAttack",
  "\"Quarterstaff\" ^RemoveAttack \"Quarterstaff (2H)\" ^RemoveAttack",
  nil, nil, nil, nil, nil,
  0, nil,
  0, nil,
};

static ItemDef dagger = {
  "Dagger",
  "Simple melee weapon, 1d4 piercing, finesse, light, thrown (20/60)",
  0, nil,
  // finesse: the better of STR and DEX drives both rolls
  "{\"Dagger\" [{4 {1 20 FinesseAttackMod}}] [{8 {1 4 FinesseMod}}]} ^AddAttack",
  "\"Dagger\" ^RemoveAttack",
  nil, nil, nil, nil, nil,
  0, nil,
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
      " \"charges\" ^SetState"},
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

  // a starter loadout, until the inventory persists in the save
  AddItem(HashStr("Quarterstaff"), 1);
  AddItem(HashStr("Dagger"), 1);
  AddItem(HashStr("Potion of Healing"), 3);
  AddItem(HashStr("Wand of Magic Missiles"), 1);
}
