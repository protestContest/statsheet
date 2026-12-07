#include "item.h"
#include "prof.h"
#include "instance.h"
#include "save.h"
#include "hooks.h"
#include "combat.h"
#include "gear.h"
#include "stats.h"
#include "kit.h"
#include "ui.h"
#include "views.h"

/*
Item definitions are 'I' cards, loaded by the card layer (the ROM set and
scans alike); this module owns the inventory entries.
*/

static u32 itemsVersion = 0;
static void (*changedFn)(void) = nil;

static u32 hFlags, hViewdef, hOnAdd, hOnRemove;
static u32 hOnEquip, hOnUnequip, hOnAttune, hOnUnattune, hOnUse, hOnEdit;
static u32 hContains;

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

u32 NumItems(void) { return NumOfKind('I'); }

Item *ItemAt(u32 n) { return NthOfKind('I', n); }

// the live entry with this id, or nil (0 is the top-level sentinel — never
// an id, so a stale id held in card state dangles harmlessly)
Item *ItemById(u32 id)
{
  Instance *inst = InstanceById(id);
  return inst && inst->def->type == 'I' ? inst : nil;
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
  Instance *inst = InstanceForEntity(entity);
  return inst && inst->def->type == 'I' ? inst : nil;
}

Item *CurrentItem(void)
{
  return ItemForEntity(CurrentEntity());
}

// onuse leaves exactly one value: 1 consumes a unit, 0 keeps it, -1 backed out
static i32 RunItemUse(Item *item)
{
  void *prev = SetCurrentEntity(item);
  CalcState st;
  InitCalcState(&st);
  st.pc = (u8*)ItemOnUse(item->def);
  Eval(&st);
  Assert(st.top == 1);
  Assert(st.auxTop == 0);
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
  if (!viewDef) {
    if (HasPools(item->def)) item->view = PoolRow(item, nil);
    return;
  }
  void *prev = SetCurrentEntity(item);
  item->view = (View*)BuildWidgetRow(nil, viewDef);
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

u32 ItemCount(Item *item)
{
  return item->count;
}

static const char *times[] = {"Action", "Bonus", "React"};

u32 ItemTime(Item *item)
{
  return HashStr((char*)times[item->time < 3 ? item->time : 0]);
}

void SetItemTime(Item *item, u32 time)
{
  item->time = 0;
  for (u8 i = 0; i < 3; i++) if (HashStr((char*)times[i]) == time) item->time = i;
}

// time ^SetTime: Self's own Use time (a Healing Word scroll's Bonus Action)
void TrapSetTime(CalcState *state)
{
  Assert(state->top >= 1);
  u32 time = (u32)state->stack[--state->top];
  Item *item = CurrentItem();
  if (!item) return;
  SetItemTime(item, time);
  NotifyItems();
}

static Item *NewItem(Card *def, i32 count, Item *parent, u32 variant)
{
  Item *item = NewInstance(def, variant, parent ? parent->id : 0);
  item->count = (u16)count;
  item->price = (u32)Max(0, ItemPrice(def, variant));  // its own, editable
  SetItemTime(item, CardStringHash(def, HashStr("time")));
  BuildItemView(item);
  RegisterCardHooks(def, SCOPE_ASSIGNED, item);
  RunInstanceCode(item, CardCode(def, hOnAdd));
  FillPools(item);
  return item;
}

/*
Stacking (model.md "Items stack"): an item whose card has no state and no
onadd/onremove stacks with its identical copies: one entry with a count. Two
entries are identical with the same card, variant, container, price and Use
time, neither equipped nor attuned, and nothing sourced from either (an empty
container stacks; one holding something doesn't). Stateless, an entry only
changes by the player's own act, so a stack splits and merges only then:
equipping or attuning one unit splits it off, undoing it merges it back.
*/
static bool Stackable(Card *def)
{
  return def->numSlots == 0 && !CardCode(def, hOnAdd) && !CardCode(def, hOnRemove);
}

static bool HasDependents(Item *item)
{
  for (u32 i = 0; i < NumInstances(); i++) {
    Instance *inst = InstanceAt(i);
    if (inst->source == item->id && !inst->removing) return true;
  }
  return false;
}

static bool Loose(Item *item)  // free to stack: not worn, held or attuned
{
  return !(item->flags & (INST_EQUIPPED | INST_ATTUNED)) && !item->removing
      && Stackable(item->def) && !HasDependents(item);
}

// fold an entry into an identical older one; the survivor
static Item *MergeItem(Item *item)
{
  if (!item || !Loose(item)) return item;
  for (u32 i = 0; i < NumItems(); i++) {
    Item *other = ItemAt(i);
    if (other == item || other->def != item->def || other->variant != item->variant
        || other->source != item->source || other->price != item->price
        || ItemTime(other) != ItemTime(item) || !Loose(other)) continue;
    Item *keep = other->id < item->id ? other : item;
    Item *gone = keep == other ? item : other;
    keep->count = (u16)(keep->count + gone->count);
    RemoveItemInstance(gone);
    return keep;
  }
  return item;
}

// one unit of a stack as its own entry (the stack keeps the rest)
static Item *SplitItem(Item *item)
{
  if (item->count <= 1) return item;
  item->count--;
  Item *one = NewItem(item->def, 1, ItemById(item->source), item->variant);
  one->price = item->price;
  SetItemTime(one, ItemTime(item));
  return one;
}

// a container whose last content left: it may stack again
static void SettleContainer(u32 id)
{
  Item *container = ItemById(id);
  if (container) MergeItem(container);
}

// <quantity> <name> ^AddItem -- entryId: a card granting equipment (a class
// or background's starting gear), leaving the new or quantity-bumped entry's
// id. An unknown name alerts rather than crashing — like ^GrantFeature, so an
// unauthored item is reported, not fatal — and leaves 0 (no entry).
// variant n name ^AddItem -- entry (0 when unknown, with an alert)
void TrapAddItem(CalcState *state)
{
  Assert(state->top >= 3);
  u32 name = (u32)state->stack[--state->top];
  i32 quantity = state->stack[--state->top];
  u32 variant = (u32)state->stack[--state->top];
  u32 id = 0;
  if (!FindCard('I', name)) {
    Alert("That item isn't in the app yet - add it at the table");
  } else {
    id = AddItem(name, quantity, variant);
  }
  state->stack[state->top++] = (i32)id;
}

// name ^HasItem -- count: how many of the item you carry, any variant
void TrapHasItem(CalcState *state)
{
  Assert(state->top >= 1);
  u32 name = (u32)state->stack[--state->top];
  i32 count = 0;
  for (u32 i = 0; i < NumItems(); i++) {
    Item *item = ItemAt(i);
    if (item->def->id == name && !item->removing) count += item->count;
  }
  state->stack[state->top++] = count;
}

// one unit of the item: Self's own instance first when it's that item,
// then (variant 0) a plain copy, then the newest
static Item *RemovalPick(u32 name, u32 variant)
{
  Item *self = CurrentItem();
  bool any = variant == 0;
  if (self && self->def->id == name && !self->removing && (any || self->variant == variant)) return self;
  Item *pick = nil;
  for (u32 pass = 0; pass < 2 && !pick; pass++) {
    for (u32 i = 0; i < NumItems(); i++) {
      Item *item = ItemAt(i);
      if (item->def->id != name || item->removing) continue;
      bool match = any ? (pass == 1 || item->variant == 0) : item->variant == variant;
      if (match && (!pick || item->id > pick->id)) pick = item;
    }
  }
  return pick;
}

// variant n name ^RemoveItem: up to n units (variant 0: any, plain first)
void TrapRemoveItem(CalcState *state)
{
  Assert(state->top >= 3);
  u32 name = (u32)state->stack[--state->top];
  i32 n = state->stack[--state->top];
  u32 variant = (u32)state->stack[--state->top];
  for (; n > 0; n--) {
    Item *item = RemovalPick(name, variant);
    if (!item) break;
    if (item->count > 1) item->count--;
    else RemoveItemInstance(item);
  }
  NotifyItems();
}

// amount ^Pay -- 1/0: spend Gold after a confirm; alerts when short
void TrapPay(CalcState *state)
{
  Assert(state->top >= 1);
  i32 amount = state->stack[--state->top];
  i32 ok = 0;
  if (StatValue("Gold") < amount) {
    Alert("Not enough Gold");
  } else {
    static char msg[32];
    char *c = StrAppend(msg, msg + sizeof msg - 1, "Pay ");
    c = NumToString(amount, c);
    StrAppend(c, msg + sizeof msg - 1, " Gold?");
    if (RunConfirm(msg, "Pay", "Cancel")) {
      UpdateStat(GetStat("Gold"), StatValue("Gold") - amount);
      ok = 1;
    }
  }
  state->stack[state->top++] = ok;
}

// <entryId> <containerId> ^PutItemIn: set the entry's container (0 lifts it to
// top level), the manifest and the item menu's move actions composed. A target
// not flagged `container` alerts — an authoring bug the player should see, like
// ^AddItem's unknown name — and the move is refused.
void TrapPutItemIn(CalcState *state)
{
  Assert(state->top >= 2);
  u32 containerId = (u32)state->stack[--state->top];
  u32 entryId = (u32)state->stack[--state->top];
  PutItemIn(entryId, containerId);
}

// a container holds other entries and carries an open/closed state; empty,
// it stacks like any stateless item
bool ItemIsContainer(Card *def)
{
  return (ItemFlags(def) & ITEM_CONTAINER) != 0;
}

void SetItemOpen(u32 n, bool open)
{
  Item *item = ItemAt(n);
  item->flags = open ? item->flags | INST_OPEN : item->flags & ~INST_OPEN;
  NotifyItems();
}

void PutItemIn(u32 entryId, u32 containerId)
{
  Item *entry = ItemById(entryId);
  if (!entry) return;  // a stale id dangles harmlessly
  if (containerId != 0) {
    Item *container = ItemById(containerId);
    if (!container || !ItemIsContainer(container->def)) {
      Alert("That item isn't a container");
      return;
    }
    if (container->count > 1) {  // one of a stack of empty containers takes it
      if (container == entry) {
        Alert("Can't put a container inside itself");
        return;
      }
      container = SplitItem(container);
      containerId = container->id;
    }
    // this is the one Source write after creation, so refusing a
    // cycle here keeps the forest acyclic — every container walk
    // (child recursion, counts, this one) relies on that to terminate
    for (Item *c = container; c; c = ItemById(c->source)) {
      if (c == entry) {
        Alert("Can't put a container inside itself");
        return;
      }
    }
  }
  u32 from = entry->source;
  entry->source = containerId;
  MergeItem(entry);
  SettleContainer(from);
  NotifyItems();
}

/*
Creation's end (design.md "Character Creation"): loose starting gear goes into
the first container carried, the Backpack, except what you'd wear or wield:
weapons, armor and shields, and wearable or holdable items (clothing, a focus).
*/
void PackLooseGear(void)
{
  u32 pack = 0;
  for (u32 i = 0; i < NumItems() && !pack; i++) {
    Item *item = ItemAt(i);
    if (!item->source && ItemIsContainer(item->def)) pack = item->id;
  }
  if (!pack) return;
  u32 *ids = 0;  // by id: entries merge as they move, shifting the indices
  for (u32 i = 0; i < NumItems(); i++) {
    Item *item = ItemAt(i);
    WeaponData w;
    ArmorData a;
    if (item->source || ItemIsContainer(item->def)) continue;
    if (WeaponDataOf(item->def, &w) || (ArmorDataOf(item->def, &a) && a.type != ARMOR_NONE)) continue;
    if (ItemFlags(item->def) & (ITEM_WEARABLE | ITEM_HOLDABLE)) continue;
    VecPush(ids, item->id);
  }
  for (u32 i = 0; i < VecCount(ids); i++) PutItemIn(ids[i], pack);
  FreeVec(ids);
}

void TakeItemOut(u32 n)
{
  Item *item = ItemAt(n);
  u32 from = item->source;
  item->source = 0;
  MergeItem(item);
  SettleContainer(from);
  NotifyItems();
}

bool ContainerIsEmpty(Item *container)
{
  for (u32 i = 0; i < NumInstances(); i++) {
    if (InstanceAt(i)->source == container->id && !InstanceAt(i)->removing
        && InstanceAt(i)->def->type == 'I') return false;
  }
  return true;
}

/*
The `contains:` manifest (design.md "Inventory"): a braced run of quoted
names, each with an optional quantity and an optional braced sub-manifest
that fills the just-added container. Syntax errors assert (an authoring
bug, named by the crash diagnostics); unknown names alert (until custom
def-less entries exist, when the design has them seed one instead).
*/

static Item *AddItemIn(Card *def, i32 quantity, Item *parent, u32 variant);
static Item *AddItemInner(Card *def, i32 quantity, Item *parent, u32 variant, char *manifest);

static void SkipWs(char **p)
{
  while (**p == ' ' || **p == '\t' || **p == '\n' || **p == '\r') (*p)++;
}

// step past a balanced {...}, honoring quoted names
static void SkipManifest(char **p)
{
  i32 depth = 0;
  do {
    char c = *(*p)++;
    Assert(c);
    if (c == '"') {
      while (**p && **p != '"') (*p)++;
      Assert(**p);
      (*p)++;
    }
    else if (c == '{') depth++;
    else if (c == '}') depth--;
  } while (depth > 0);
}

// "Gold" n in a manifest adds Gold
static void AddGold(i32 n)
{
  UpdateStat(GetStat("Gold"), StatValue("Gold") + n);
}

// expand a {...} manifest into `parent` (nil = top level), advancing
// *p past it; a sub-manifest fills each unit of its container. A pack's
// manifest (pack) puts the rest of its items in the first container it lists.
static void ExpandManifestIn(char **p, Item *parent, bool pack)
{
  SkipWs(p);
  Assert(**p == '{');
  (*p)++;
  for (;;) {
    SkipWs(p);
    if (**p == '}') { (*p)++; return; }
    Assert(**p == '"');
    (*p)++;
    char *name = *p;
    while (**p && **p != '"') (*p)++;
    Assert(**p == '"');
    u32 nameHash = Hash(name, (u32)(*p - name));
    (*p)++;
    SkipWs(p);
    i32 quantity = 0;
    while (**p >= '0' && **p <= '9') quantity = quantity * 10 + (*(*p)++ - '0');
    if (quantity == 0) quantity = 1;
    SkipWs(p);

    Card *def = FindCard('I', nameHash);
    if (nameHash == HashStr("Gold")) {
      AddGold(quantity);
    } else if (!def) {
      Alert("That item isn't in the app yet - add it at the table");
      if (**p == '{') SkipManifest(p);
    } else if (**p != '{') {
      Item *added = AddItemIn(def, quantity, parent, 0);
      if (pack && added && ItemIsContainer(def)) {
        parent = added;  // the pack's container takes the rest
        pack = false;
      }
    } else if (!ItemIsContainer(def)) {
      Alert("That item isn't a container - its contents were skipped");
      AddItemIn(def, quantity, parent, 0);
      SkipManifest(p);
    } else {
      // every unit gets its own entry and its own copy of the contents
      char *end = *p;
      for (i32 n = 0; n < quantity; n++) {
        end = *p;
        ExpandManifestIn(&end, NewItem(def, 1, parent, 0), false);
      }
      *p = end;
    }
  }
}

static void ExpandManifest(char **p, Item *parent)
{
  ExpandManifestIn(p, parent, false);
}

/*
A stateless item stacks with an identical entry (MergeItem); any other gets an
entry per unit, so a stateful item never stacks.
A def with a `contains:` manifest seeds it on arrival: a container fills
each of its units; on anything else the manifest makes a BUNDLE (an
equipment pack) — it expands where the item would have landed and no entry
is kept.
*/
static Item *AddItemIn(Card *def, i32 quantity, Item *parent, u32 variant)
{
  Assert(quantity > 0);
  char *manifest = CardCode(def, hContains);
  // a manifest that lists itself (or a cycle) would recurse without end
  static u32 depth;
  if (manifest && depth >= 8) {
    Alert("That item's contents list contains itself");
    return nil;
  }
  depth++;
  Item *added = AddItemInner(def, quantity, parent, variant, manifest);
  depth--;
  return added;
}

static Item *AddItemInner(Card *def, i32 quantity, Item *parent, u32 variant, char *manifest)
{

  if (manifest && !ItemIsContainer(def)) {  // a pack: its items, no row
    for (i32 n = 0; n < quantity; n++) {
      char *p = manifest;
      ExpandManifestIn(&p, parent, true);
    }
    return nil;
  }

  if (Stackable(def) && !manifest) return MergeItem(NewItem(def, quantity, parent, variant));

  Item *item = nil;
  for (i32 n = 0; n < quantity; n++) {
    item = NewItem(def, 1, parent, variant);
    if (manifest) {
      char *p = manifest;
      ExpandManifest(&p, item);
    }
  }
  return item;
}

u32 AddItem(u32 nameHash, i32 quantity, u32 variant)
{
  Card *def = FindCard('I', nameHash);
  Assert(def && quantity > 0);
  Item *item = AddItemIn(def, quantity, nil, variant);
  NotifyItems();
  return item ? item->id : 0;  // a bundle keeps no entry: 0
}

/*
The attuned window (model.md "Equipment"): a wearable or holdable item works
only while it's equipped, so its window is open while it's attuned and
equipped; anything else's while it's attuned. onattune / onunattune fire as
the window opens and closes, and attuned-scope hooks live inside it.
*/
static bool AttunedWindow(Item *item)
{
  if (!(item->flags & INST_ATTUNED)) return false;
  bool worn = ItemFlags(item->def) & (ITEM_WEARABLE | ITEM_HOLDABLE);
  return !worn || (item->flags & INST_EQUIPPED);
}

static void OpenAttunedWindow(Item *item)
{
  RegisterCardHooks(item->def, SCOPE_ATTUNED, item);
  RunInstanceCode(item, CardCode(item->def, hOnAttune));
}

static void CloseAttunedWindow(Item *item)
{
  RunInstanceCode(item, CardCode(item->def, hOnUnattune));
  UnregisterCardHooks(item->def, SCOPE_ATTUNED, item);
}

// a restored entry (save.c): the row and hooks by scope — no onadd,
// onequip or onattune re-run (their deltas are in the saved adjustments)
void RestoreItem(Item *item)
{
  BuildItemView(item);
  RegisterCardHooks(item->def, SCOPE_ASSIGNED, item);
  if (item->flags & INST_EQUIPPED) RegisterCardHooks(item->def, SCOPE_EQUIPPED, item);
  if (AttunedWindow(item)) RegisterCardHooks(item->def, SCOPE_ATTUNED, item);
  NotifyItems();
}

// two-phase (model.md "Execution rules"); leaving possession unwinds the
// deeper states first, and the cascade takes its contents
void RemoveItemInstance(Item *item)
{
  if (item->removing) return;
  item->removing = true;
  Card *def = item->def;
  if (AttunedWindow(item)) CloseAttunedWindow(item);
  item->flags &= ~INST_ATTUNED;
  if (item->flags & INST_EQUIPPED) {
    RunInstanceCode(item, CardCode(def, hOnUnequip));
    ApplyArmor(item, -1);
    item->flags &= ~INST_EQUIPPED;
    // dropping worn gear is taking it off (Bracers of Defense watch armor)
    FireHook2("equip.after", (i32)item->id, 0);
  }
  RunInstanceCode(item, CardCode(def, hOnRemove));
  FinishRemove(item);
  NotifyItems();
}

void DropItemAt(u32 n)
{
  Item *item = ItemAt(n);
  // a stack decrements its count; at one (or any other entry) the entry
  // leaves, taking any contents with it
  if (item->count > 1) {
    item->count--;
    NotifyItems();
  } else {
    u32 from = item->source;
    RemoveItemInstance(item);
    SettleContainer(from);
  }
}

// an item's Use spends its own time once it went ahead (a cast inside it,
// a scroll's, spends nothing more); -1 backs out, spending nothing. Returns
// whether it went ahead
bool UseItemAt(u32 n)
{
  Item *item = ItemAt(n);
  if (!ItemOnUse(item->def) && ItemIsTool(item->def)) return UseTool(item);
  if (!ItemOnUse(item->def)) return false;
  u32 id = item->id;
  if (!MayAct(ItemTime(item))) return false;
  BeginEntry(ItemTime(item));
  i32 consumed = RunItemUse(item);
  EndEntry(consumed >= 0);
  Item *still = ItemById(id);  // its Use may have removed it
  if (consumed > 0 && still) {
    for (u32 i = 0; i < NumItems(); i++) if (ItemAt(i) == still) { DropItemAt(i); break; }
  } else {
    NotifyItems();  // state likely changed (charges)
  }
  return consumed >= 0;
}

// the correction affordance — onedit; no consumption, unlike Use
void EditItemAt(u32 n)
{
  RunInstanceEdit(ItemAt(n));
  NotifyItems();
}

/*
Armor you aren't trained with, or whose STR you lack: one confirm saying what
it costs, only when something applies (model.md "Equipment").
*/
static bool ArmorConfirm(Item *item)
{
  ArmorData a;
  if (!ArmorDataOf(item->def, &a)) return true;
  bool untrained = ProfTier(PROF_ARMOR, item->def->id) <= 0;
  bool weak = a.str && StatValue("STR") < a.str;
  if (!untrained && !weak) return true;
  static char msg[160];
  char *end = msg + sizeof msg - 1;
  char *c = StrAppend(msg, end, GetString(item->def->id));
  if (untrained) c = StrAppend(c, end, ": not trained\n(Disadvantage on STR and DEX\ntests; casting warns)");
  if (weak) {
    c = StrAppend(c, end, untrained ? "\nNeeds STR " : ": needs STR ");
    c = NumToString(a.str, c);
    c = StrAppend(c, end, " (-10 Speed)");
  }
  StrAppend(c, end, "\nEquip anyway?");
  return RunConfirm(msg, "Equip", "Cancel");
}

/*
Equipping (model.md "Equipment"): one shield and one suit of armor at a time
(the engine's rules, so cards don't repeat them), then equip.before (a card
can veto), the equip window (equipped-scope hooks, onequip, armor's work on
the AC inputs), the attuned window as it follows, and equip.after.
*/
static void EquipItem(Item *item, bool on);

void SetItemEquipped(u32 n, bool on)
{
  Item *item = ItemAt(n);
  if (on) item = SplitItem(item);  // one unit of a stack is equipped
  u32 id = item->id;
  EquipItem(item, on);
  MergeItem(ItemById(id));  // unequipped (or refused): rejoin its stack
  NotifyItems();
}

static void EquipItem(Item *item, bool on)
{
  Card *def = item->def;
  Assert(ItemFlags(def) & (ITEM_WEARABLE | ITEM_HOLDABLE));
  if (((item->flags & INST_EQUIPPED) != 0) == on) return;
  ArmorData a;
  if (on && ArmorDataOf(def, &a)) {
    if (a.type == ARMOR_SHIELD && StatValue("WieldingShield") > 0) {
      Alert("You can benefit from only one shield at a time");
      return;
    }
    if (a.type != ARMOR_SHIELD && StatValue("ArmorType") > 0) {
      Alert("You're already wearing armor");
      return;
    }
  }
  if (on && !ArmorConfirm(item)) return;
  bool outer = BeginVeto();
  FireHook2("equip.before", (i32)item->id, on);
  if (EndVeto(outer)) return;

  bool window = AttunedWindow(item);
  if (!on && window) CloseAttunedWindow(item);
  item->flags ^= INST_EQUIPPED;
  if (on) {
    RegisterCardHooks(def, SCOPE_EQUIPPED, item);
    RunInstanceCode(item, CardCode(def, hOnEquip));
    ApplyArmor(item, 1);
  } else {
    RunInstanceCode(item, CardCode(def, hOnUnequip));
    ApplyArmor(item, -1);
    UnregisterCardHooks(def, SCOPE_EQUIPPED, item);
  }
  if (on && !window && AttunedWindow(item)) OpenAttunedWindow(item);
  FireHook2("equip.after", (i32)item->id, on);
  NotifyItems();
}

void SetItemAttuned(u32 n, bool on)
{
  Item *item = ItemAt(n);
  Assert(ItemFlags(item->def) & ITEM_ATTUNABLE);
  if (on) item = SplitItem(item);
  if (((item->flags & INST_ATTUNED) != 0) == on) return;
  bool window = AttunedWindow(item);
  item->flags ^= INST_ATTUNED;
  if (!window && AttunedWindow(item)) OpenAttunedWindow(item);
  if (window && !AttunedWindow(item)) CloseAttunedWindow(item);
  MergeItem(item);
  NotifyItems();
}

u32 NumAttuned(void)
{
  u32 count = 0;
  for (u32 i = 0; i < NumItems(); i++) {
    if (ItemAt(i)->flags & INST_ATTUNED) count++;
  }
  return count;
}

// traps -------------------------------------------------------------------

// state changed under a page or dialog: repaint rows bound to it
void NotifyItemState(void)
{
  NotifyItems();
}

void TrapEquipped(CalcState *state)
{
  Item *item = CurrentItem();
  Assert(item);
  state->stack[state->top++] = item->flags & INST_EQUIPPED ? 1 : 0;
}

void TrapAttuned(CalcState *state)
{
  Item *item = CurrentItem();
  Assert(item);
  state->stack[state->top++] = item->flags & INST_ATTUNED ? 1 : 0;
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
  hContains = HashStr("contains");
}
