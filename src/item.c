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
  if (!viewDef) {
    if (HasPools(item->def)) item->view = PoolRow(item, nil);
    return;
  }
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

u32 ItemCount(Item *item)
{
  return item->count;
}

static Item *NewItem(Card *def, i32 count, Item *parent, u32 variant)
{
  Item *item = NewInstance(def, variant, parent ? parent->id : 0);
  item->count = (u16)count;
  BuildItemView(item);
  RegisterCardHooks(def, SCOPE_ASSIGNED, item);
  RunInstanceCode(item, CardCode(def, hOnAdd));
  FillPools(item);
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
    id = AddItem(name, quantity, 0);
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
  entry->source = containerId;
  NotifyItems();
}

void TakeItemOut(u32 n)
{
  ItemAt(n)->source = 0;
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
      AddItemIn(def, quantity, parent, 0);
    } else if (!ItemIsContainer(def)) {
      Alert("That item isn't a container - its contents were skipped");
      AddItemIn(def, quantity, parent, 0);
      SkipManifest(p);
    } else {
      // every unit gets its own entry and its own copy of the contents
      char *end = *p;
      for (i32 n = 0; n < quantity; n++) {
        end = *p;
        ExpandManifest(&end, NewItem(def, 1, parent, 0));
      }
      *p = end;
    }
  }
}

/*
A `policy: many` item stacks: adding more of one raises its entry's count —
but only within the same container; a stack in the chest and one loose are
two entries. Every other def (stateful, container, plain single
gear) gets its own entry per acquisition, so a stateful item never stacks.
A def with a `contains:` manifest seeds it on arrival: a container fills
each of its units; on anything else the manifest makes a BUNDLE (an
equipment pack) — it expands where the item would have landed and no entry
is kept.
*/
static Item *AddItemIn(Card *def, i32 quantity, Item *parent, u32 variant)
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

  if (PolicyMany(def)) {
    u32 parentId = parent ? parent->id : 0;
    for (u32 i = 0; i < NumInstances(); i++) {
      Item *it = InstanceAt(i);
      if (it->def == def && it->variant == variant && it->source == parentId
          && !it->removing) {
        it->count = (u16)(it->count + quantity);
        NotifyItemState();
        return it;
      }
    }
    return NewItem(def, quantity, parent, variant);
  }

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
      AddItemIn(def, qty, nil, 0);
    } else if (!ItemIsContainer(def)) {
      Alert("That item isn't a container - its contents were skipped");
      AddItemIn(def, qty, nil, 0);
    } else {
      for (i32 n = 0; n < qty; n++) {
        char *end = sub;
        ExpandManifest(&end, NewItem(def, 1, nil, 0));
      }
    }
  }
  FreeVec(entries);
  NotifyItems();
}

// a restored entry (save.c): the row and hooks by scope — no onadd,
// onequip or onattune re-run (their deltas are in the saved adjustments)
void RestoreItem(Item *item)
{
  BuildItemView(item);
  RegisterCardHooks(item->def, SCOPE_ASSIGNED, item);
  if (item->flags & INST_EQUIPPED) RegisterCardHooks(item->def, SCOPE_EQUIPPED, item);
  if (item->flags & INST_ATTUNED) RegisterCardHooks(item->def, SCOPE_ATTUNED, item);
  NotifyItems();
}

// two-phase (model.md "Execution rules"); leaving possession unwinds the
// deeper states first, and the cascade takes its contents
void RemoveItemInstance(Item *item)
{
  if (item->removing) return;
  item->removing = true;
  Card *def = item->def;
  if (item->flags & INST_ATTUNED) {
    RunInstanceCode(item, CardCode(def, hOnUnattune));
    item->flags &= ~INST_ATTUNED;
  }
  if (item->flags & INST_EQUIPPED) {
    RunInstanceCode(item, CardCode(def, hOnUnequip));
    item->flags &= ~INST_EQUIPPED;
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
    RemoveItemInstance(item);
  }
}

void UseItemAt(u32 n)
{
  Item *item = ItemAt(n);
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
  RunInstanceEdit(ItemAt(n));
  NotifyItems();
}

// the equip window: register the item's equipped-scope hooks and run onequip
// on the way in, run onunequip and drop them on the way out (design.md "Cards")
void SetItemEquipped(u32 n, bool on)
{
  Item *item = ItemAt(n);
  Card *def = item->def;
  Assert(ItemFlags(def) & ITEM_WEARABLE);
  if (((item->flags & INST_EQUIPPED) != 0) == on) return;
  item->flags ^= INST_EQUIPPED;
  if (on) {
    RegisterCardHooks(def, SCOPE_EQUIPPED, item);
    RunInstanceCode(item, CardCode(def, hOnEquip));
  } else {
    RunInstanceCode(item, CardCode(def, hOnUnequip));
    UnregisterCardHooks(def, SCOPE_EQUIPPED, item);
  }
  NotifyItems();
}

void SetItemAttuned(u32 n, bool on)
{
  Item *item = ItemAt(n);
  Card *def = item->def;
  Assert(ItemFlags(def) & ITEM_ATTUNABLE);
  if (((item->flags & INST_ATTUNED) != 0) == on) return;
  item->flags ^= INST_ATTUNED;
  if (on) {
    RegisterCardHooks(def, SCOPE_ATTUNED, item);
    RunInstanceCode(item, CardCode(def, hOnAttune));
  } else {
    RunInstanceCode(item, CardCode(def, hOnUnattune));
    UnregisterCardHooks(def, SCOPE_ATTUNED, item);
  }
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
