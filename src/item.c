#include "item.h"
#include "instance.h"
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

u32 NumItems(void)
{
  return VecCount(items);
}

Item *ItemAt(u32 n)
{
  Assert(n < VecCount(items));
  return items[n];
}

// the entry with this id, or nil (0 is the top-level sentinel — never an id,
// so a stale id held in card state dangles harmlessly instead of aliasing)
Item *ItemById(u32 id)
{
  if (id == 0) return nil;
  for (u32 i = 0; i < VecCount(items); i++) {
    if (items[i]->id == id) return items[i];
  }
  return nil;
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
  Assert(st.auxTop == 0);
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

// the def carries the `countable` flag: acquisitions stack as one entry
// whose count is its first state slot (the packer guarantees a countable
// def has exactly that one slot)
bool ItemCountable(Card *def)
{
  return (ItemFlags(def) & ITEM_COUNTABLE) != 0;
}

// a countable entry's count (its state-0 slot); every other entry is one
u32 ItemCount(Item *item)
{
  return ItemCountable(item->def) ? (u32)item->state[0] : 1;
}

static Item *NewItem(Card *def, i32 count, Item *parent)
{
  Item *item = Alloc(sizeof(Item));
  item->def = def;
  item->id = NewInstanceId();
  item->containedIn = parent ? parent->id : 0;
  item->equipped = false;
  item->attuned = false;
  item->open = false;
  item->state = 0;
  for (u32 i = 0; i < def->numSlots; i++) {
    VecPush(item->state, CardSlots(def)[i].value);
  }
  if (ItemCountable(def)) item->state[0] = count;  // the count is state slot 0
  item->view = nil;
  // in the table first: CurrentItem verifies entities against it, and the
  // view build and onadd both run as this instance
  VecPush(items, item);
  BuildItemView(item);
  RegisterCardHooks(def, SCOPE_ASSIGNED, item);
  RunItemCode(item, CardCode(def, hOnAdd));
  return item;
}

// <quantity> <name> ^AddItem -- entryId: a card granting equipment (a class
// or background's starting gear), leaving the new or quantity-bumped entry's
// id. An unknown name alerts rather than crashing — like ^GrantFeature, so an
// unauthored item is reported, not fatal — and leaves 0 (no entry).
void TrapAddItem(CalcState *state)
{
  Assert(state->top >= 2);
  u32 name = (u32)state->stack[--state->top];
  i32 quantity = state->stack[--state->top];
  u32 id = 0;
  if (!FindCard('I', name)) {
    Alert("That item isn't in the app yet - add it at the table");
  } else {
    id = AddItem(name, quantity);
  }
  state->stack[state->top++] = (i32)id;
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

// a container holds other entries and carries an open/closed state, so it
// never stacks — each is its own entry
bool ItemIsContainer(Card *def)
{
  return (ItemFlags(def) & ITEM_CONTAINER) != 0;
}

void SetItemOpen(u32 n, bool open)
{
  Assert(n < VecCount(items));
  items[n]->open = open;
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
    // this is the one containedIn write after creation, so refusing a
    // cycle here keeps the forest acyclic — every containedIn walk
    // (child recursion, counts, this one) relies on that to terminate
    for (Item *c = container; c; c = ItemById(c->containedIn)) {
      if (c == entry) {
        Alert("Can't put a container inside itself");
        return;
      }
    }
  }
  entry->containedIn = containerId;
  NotifyItems();
}

void TakeItemOut(u32 n)
{
  Assert(n < VecCount(items));
  items[n]->containedIn = 0;
  NotifyItems();
}

bool ContainerIsEmpty(Item *container)
{
  for (u32 i = 0; i < VecCount(items); i++) {
    if (items[i]->containedIn == container->id) return false;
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

static Item *AddItemIn(Card *def, i32 quantity, Item *parent);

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

// expand a {...} manifest into `parent` (nil = top level), advancing
// *p past it; a sub-manifest fills each unit of its container
static void ExpandManifest(char **p, Item *parent)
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
    if (!def) {
      Alert("That item isn't in the app yet - add it at the table");
      if (**p == '{') SkipManifest(p);
    } else if (**p != '{') {
      AddItemIn(def, quantity, parent);
    } else if (!ItemIsContainer(def)) {
      Alert("That item isn't a container - its contents were skipped");
      AddItemIn(def, quantity, parent);
      SkipManifest(p);
    } else {
      // every unit gets its own entry and its own copy of the contents
      char *end = *p;
      for (i32 n = 0; n < quantity; n++) {
        end = *p;
        ExpandManifest(&end, NewItem(def, 1, parent));
      }
      *p = end;
    }
  }
}

/*
Countable items stack: adding more of one raises its entry's count (state
slot 0) — but only within the same container; a stack in the chest and one
loose are two entries. Every other def (stateful, container, plain single
gear) gets its own entry per acquisition, so a stateful item never stacks.
A def with a `contains:` manifest seeds it on arrival: a container fills
each of its units; on anything else the manifest makes a BUNDLE (an
equipment pack) — it expands where the item would have landed and no entry
is kept.
*/
static Item *AddItemIn(Card *def, i32 quantity, Item *parent)
{
  Assert(quantity > 0);
  char *manifest = CardCode(def, hContains);

  if (manifest && !ItemIsContainer(def)) {
    for (i32 n = 0; n < quantity; n++) {
      char *p = manifest;
      ExpandManifest(&p, parent);
    }
    return nil;
  }

  if (ItemCountable(def)) {
    u32 parentId = parent ? parent->id : 0;
    for (u32 i = 0; i < VecCount(items); i++) {
      if (items[i]->def == def && items[i]->containedIn == parentId) {
        items[i]->state[0] += quantity;  // the count is state slot 0
        NotifyItemState();
        return items[i];
      }
    }
    return NewItem(def, quantity, parent);
  }

  Item *item = nil;
  for (i32 n = 0; n < quantity; n++) {
    item = NewItem(def, 1, parent);
    if (manifest) {
      char *p = manifest;
      ExpandManifest(&p, item);
    }
  }
  return item;
}

u32 AddItem(u32 nameHash, i32 quantity)
{
  Card *def = FindCard('I', nameHash);
  Assert(def && quantity > 0);
  Item *item = AddItemIn(def, quantity, nil);
  NotifyItems();
  return item ? item->id : 0;  // a bundle keeps no entry: 0
}

/*
Character creation's starting equipment (design.md "Character Creation"):
the picked class and background cards each carry their option-A gear as a
`contains:` manifest; expand both with TOP-LEVEL names deduplicated at the
MAX quantity offered — a Quarterstaff in both yields one, so a re-picked
background leaves no orphaned gear. Nested container contents belong to
their own entry and aren't deduped across the two sources. Either manifest
may be nil (no card, or no gear).
*/
typedef struct { u32 name; i32 quantity; char *sub; } StartEntry;

static void CollectStartEntries(char *manifest, StartEntry **out)
{
  if (!manifest) return;
  char *p = manifest;
  SkipWs(&p);
  Assert(*p == '{');
  p++;
  for (;;) {
    SkipWs(&p);
    if (*p == '}') return;
    Assert(*p == '"');
    p++;
    char *name = p;
    while (*p && *p != '"') p++;
    Assert(*p == '"');
    u32 nameHash = Hash(name, (u32)(p - name));
    p++;
    SkipWs(&p);
    i32 quantity = 0;
    while (*p >= '0' && *p <= '9') quantity = quantity * 10 + (*p++ - '0');
    if (quantity == 0) quantity = 1;
    SkipWs(&p);
    char *sub = nil;
    if (*p == '{') { sub = p; SkipManifest(&p); }
    // dedup at the max quantity; keep the first sub-manifest a name carries
    StartEntry *hit = nil;
    for (u32 i = 0; i < VecCount(*out); i++) {
      if ((*out)[i].name == nameHash) { hit = &(*out)[i]; break; }
    }
    if (hit) {
      if (quantity > hit->quantity) hit->quantity = quantity;
      if (!hit->sub) hit->sub = sub;
    } else {
      StartEntry e = { nameHash, quantity, sub };
      VecPush(*out, e);
    }
  }
}

void ExpandStartingEquipment(char *classManifest, char *bgManifest)
{
  StartEntry *entries = 0;
  CollectStartEntries(classManifest, &entries);
  CollectStartEntries(bgManifest, &entries);
  for (u32 i = 0; i < VecCount(entries); i++) {
    u32 name = entries[i].name;
    i32 qty = entries[i].quantity;
    char *sub = entries[i].sub;
    Card *def = FindCard('I', name);
    if (!def) {
      Alert("That item isn't in the app yet - add it at the table");
    } else if (!sub) {
      AddItemIn(def, qty, nil);
    } else if (!ItemIsContainer(def)) {
      Alert("That item isn't a container - its contents were skipped");
      AddItemIn(def, qty, nil);
    } else {
      for (i32 n = 0; n < qty; n++) {
        char *end = sub;
        ExpandManifest(&end, NewItem(def, 1, nil));
      }
    }
  }
  FreeVec(entries);
  NotifyItems();
}

/*
Rebuild an inventory entry from a save (see save.c). flags carries only the
equipped/attuned/open bits now — a countable entry's count rides in its
state array (slot 0). State and the worn/attuned status are restored
directly, with hooks registered by scope — no onadd/onequip/onattune re-run
(their deltas are in the saved adjustments).
*/
void RestoreItem(Card *def, u32 flags, u32 id, u32 containedIn,
                 i32 *state, u32 stateLen)
{
  Item *item = Alloc(sizeof(Item));
  item->def = def;
  item->id = id;
  item->containedIn = containedIn;  // an id: valid by construction, no remap
  item->equipped = (flags & 1) != 0;
  item->attuned = (flags & 2) != 0;
  item->open = (flags & 4) != 0;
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

// remove an entry and everything sourced by it — the unified cascade takes
// its contents (entries whose containedIn is its id) and their contents, for
// nesting (design.md "The instance model"). The id is captured before the
// entry frees, since the cascade runs after.
static void RemoveEntry(Item *item)
{
  u32 id = item->id;
  RemoveOne(item);
  CascadeBySource(id);
}

// the cascade's item leg: drop every entry contained in `sourceId`. Called
// only through CascadeBySource, and re-entered by RemoveEntry for nesting.
void DropItemsBySource(u32 sourceId)
{
  for (bool more = true; more; ) {
    more = false;
    for (u32 i = 0; i < VecCount(items); i++) {
      if (items[i]->containedIn == sourceId) {
        RemoveEntry(items[i]);  // recurse: this content may be a container too
        more = true;
        break;                  // the vec shifted; rescan
      }
    }
  }
}

void DropItemAt(u32 n)
{
  Assert(n < VecCount(items));
  Item *item = items[n];
  // a countable stack decrements its count; at one (or a non-countable
  // entry) the entry leaves, taking any contents with it
  if (ItemCountable(item->def) && item->state[0] > 1) {
    item->state[0]--;
  } else {
    RemoveEntry(item);
  }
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
  hContains = HashStr("contains");
}
