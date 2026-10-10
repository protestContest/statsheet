#include "kit.h"
#include "sprite.h"
#include "attack.h"
#include "hooks.h"
#include "item.h"
#include "stats.h"
#include "gear.h"
#include "ui.h"
#include "views.h"

#define cursorTile  512
#define sideMargin  10
#define topPad      4
#define colGap      6    // between the right-aligned trailers

#define rowPitch (LineHeight() + 2)

/*
The items page: everything scrolls together — gold on row 0 (its number
right-aligned and editable), then one row per inventory entry: name
leading, the definition's widgets, and right-aligned trailers
(worn/attuned markers, then the quantity at the edge). [A] on an entry
opens its menu: Attack (for weapons) / Use / Equip / Attune / Drop, each
shown only when applicable.
*/

static SpriteDef cursorDef = { SpriteSize8x8, 0, 0, 1, {cursorTile} };

static ItemsPage *itemsPage = 0;  // the single instance, for the observer

#define rowGold    0
#define rowFirstItem 1
#define indentW   12   // a contained entry's left inset per nesting level

/*
Display rows decouple from storage order: top-level entries (no container)
list in order, and an OPEN container's contents follow it, indented. The
visible list is rebuilt whenever the inventory changes.
*/
typedef struct { u16 item; u8 indent; } VisRow;
static VisRow *visRows = 0;  // vec, display order

static void RebuildVisible(void)
{
  FreeVec(visRows);
  visRows = 0;
  u32 n = NumItems();
  for (u32 i = 0; i < n; i++) {
    Item *it = ItemAt(i);
    if (it->source) continue;  // shown under its open container instead
    VisRow r = { (u16)i, 0 };
    VecPush(visRows, r);
    if (ItemIsContainer(it->def) && (it->flags & INST_OPEN)) {
      for (u32 j = 0; j < n; j++) {
        if (ItemAt(j)->source == it->id) {
          VisRow c = { (u16)j, 1 };
          VecPush(visRows, c);
        }
      }
    }
  }
}

static u32 NumVisible(void) { return VecCount(visRows); }
static u32 RowItemIndex(u32 row) { return visRows[row - rowFirstItem].item; }
static Item *RowItem(u32 row) { return ItemAt(RowItemIndex(row)); }
static i16 RowIndent(u32 row) { return (i16)visRows[row - rowFirstItem].indent * indentW; }

static i32 GoldGet(View *view)
{
  Stat *stat = GetStat("Gold");
  return stat->value + stat->adj;
}

static void GoldSet(View *view, i32 value)
{
  UpdateStat(GetStat("Gold"), Max(0, value));
}

static Rect RowRect(u32 row)
{
  Rect r;
  SetRect(&r, sideMargin, topPad + row*rowPitch,
      SCREEN_W - SCROLL_BAR_WIDTH - sideMargin, topPad + (row + 1)*rowPitch);
  return r;
}

// "E", "A", or both, for the trailer
static void ItemMarks(Item *item, char *buf)
{
  char *cur = buf;
  if ((item->flags & INST_EQUIPPED)) *cur++ = 'E';
  if ((item->flags & INST_ATTUNED)) *cur++ = 'A';
  *cur = 0;
}

// a container's right trailer: its direct content count, or "Empty"
static void ContainerTrailer(Item *item, char *buf)
{
  u32 count = 0;
  for (u32 j = 0; j < NumItems(); j++) {
    if (ItemAt(j)->source == item->id) count++;
  }
  if (count == 0) {
    CopyStr("Empty", buf);
    return;
  }
  char *cur = NumToString((i32)count, buf);
  CopyStr(count == 1 ? " item" : " items", cur);
}

// width the right-aligned trailers claim from the row, gaps included;
// a container's count/Empty trailer stands in for the quantity
static i16 TrailerWidth(Item *item)
{
  i16 width = 0;
  if (ItemIsContainer(item->def)) {
    char buf[12];
    ContainerTrailer(item, buf);
    width += (i16)TextWidth(buf);
  } else if (ItemCount(item) > 1) {
    char buf[8] = {'x'};
    NumToString((i32)ItemCount(item), buf + 1);
    width += (i16)TextWidth(buf);
  }
  char marks[3];
  ItemMarks(item, marks);
  if (marks[0]) {
    if (width) width += colGap;
    width += (i16)TextWidth(marks);
  }
  return width;
}

static void ItemsListDraw(View *view)
{
  FontInfo info;
  GetFontInfo(&info);

  Rect row = RowRect(rowGold);
  if (RectVisible(&row)) {
    SetColor(BLACK);
    MoveTo(row.left, row.top + info.ascent);
    Print("Gold");
    DrawView((View*)&itemsPage->gold);
  }

  for (u32 v = 0; v < NumVisible(); v++) {
    u32 r = rowFirstItem + v;
    Item *item = RowItem(r);
    row = RowRect(r);
    if (!RectVisible(&row)) continue;

    i16 nameX = row.left + RowIndent(r);
    SetColor(BLACK);
    MoveTo(nameX, row.top + info.ascent);
    Print(GetString(item->def->id));

    i16 right = row.right;
    if (ItemIsContainer(item->def)) {
      char buf[12];
      ContainerTrailer(item, buf);
      right -= (i16)TextWidth(buf);
      MoveTo(right, row.top + info.ascent);
      Print(buf);
      right -= colGap;
    } else if (ItemCount(item) > 1) {
      char buf[8] = {'x'};
      NumToString((i32)ItemCount(item), buf + 1);
      right -= (i16)TextWidth(buf);
      MoveTo(right, row.top + info.ascent);
      Print(buf);
      right -= colGap;
    }
    char marks[3];
    ItemMarks(item, marks);
    if (marks[0]) {
      right -= (i16)TextWidth(marks);
      MoveTo(right, row.top + info.ascent);
      Print(marks);
    }

    if (item->view) {
      void *prev = SetCurrentEntity(item);  // bindings read instance state
      DrawView(item->view);
      SetCurrentEntity(prev);
    }
  }
}

/*
The attunement strip, like the spellbook's slots: "Attuned" and a pip per
slot (MaxAttuned), filled for each item attuned, between the title and the
list, with a rule under it. Only while the character has attunement slots and
carries something that takes attunement.
*/
static bool HasAttunable(void)
{
  if (StatValue("MaxAttuned") <= 0) return false;
  for (u32 i = 0; i < NumItems(); i++) {
    if (ItemFlags(ItemAt(i)->def) & ITEM_ATTUNABLE) return true;
  }
  return false;
}

static i16 ContentTop(void) { return LineHeight() + 2; }
static i16 StripHeight(void) { return HasAttunable() ? (i16)(LineHeight() + 4) : 0; }

static void DrawAttunedStrip(void)
{
  i16 h = StripHeight();
  if (!h) return;
  FontInfo info;
  GetFontInfo(&info);
  i16 y = ContentTop() + 1;
  SetColor(BLACK);
  MoveTo(sideMargin, y + info.ascent);
  Print("Attuned");
  SetBackground(BG);  // DrawCharges erases its frame to the background
  DrawCharges(sideMargin + (i16)TextWidth("Attuned") + 6,
      y + (LineHeight() - ChargeCellSize())/2, StatValue("MaxAttuned"), (i32)NumAttuned());
  Rect rule = {0, (i16)(ContentTop() + h - 1), SCREEN_W, (i16)(ContentTop() + h)};
  FillRect(&rule, DK_GRAY);
}

static void LayoutList(ItemsPage *page)
{
  // the list starts under the attunement strip when there is one
  page->scroll.asView.bounds.top = (i16)(ContentTop() + StripHeight());
  RebuildVisible();
  for (u32 v = 0; v < NumVisible(); v++) {
    u32 r = rowFirstItem + v;
    Item *item = RowItem(r);
    if (!item->view) continue;
    Rect row = RowRect(r);
    i16 left = row.left + RowIndent(r)
        + (i16)TextWidth(GetString(item->def->id)) + 8;
    i16 trailer = TrailerWidth(item);
    i16 right = row.right - trailer - (trailer ? colGap : 0);
    Point proposed;
    proposed.h = right - left;
    proposed.v = LineHeight();
    PlaceView(item->view, left, row.top);
    LayoutView(item->view, proposed);
  }

  i16 contentHeight = topPad + (rowFirstItem + NumVisible())*rowPitch + topPad;
  SetRect(&page->list.bounds, 0, 0, SCREEN_W - SCROLL_BAR_WIDTH, contentHeight);
  page->scroll.contentHeight = contentHeight;
  i16 viewH = page->scroll.asView.bounds.bottom - page->scroll.asView.bounds.top;
  if (page->scroll.offset > contentHeight - viewH) page->scroll.offset = 0;
}

// the highest selectable row: the last visible entry, or gold when empty
static u32 LastSelectable(void)
{
  return NumVisible() ? rowFirstItem + NumVisible() - 1 : rowGold;
}

static void ClampSelection(ItemsPage *page)
{
  if (page->selected > LastSelectable()) page->selected = LastSelectable();
}

// positions the cursor sprite without surfacing it — safe from the
// observer, which may run while the page sits under a modal
static void MoveCursor(ItemsPage *page)
{
  Rect r = RowRect(page->selected);
  Rect *sb = &page->scroll.asView.bounds;
  OffsetRect(&r, sb->left, sb->top - page->scroll.offset);
  PlaceSprite(page->cursorSprite, r.left - sideMargin, (r.top + r.bottom)/2 - 4);
}

static void PlaceCursor(ItemsPage *page)
{
  MoveCursor(page);
  ShowSprite(page->cursorSprite);
}

static void MoveSelection(ItemsPage *page, u32 selected)
{
  page->selected = selected;
  Rect r = RowRect(selected);
  r.top -= topPad;
  r.bottom += topPad;
  ScrollToVisible(&page->scroll, &r);
  PlaceCursor(page);
}

/*
Left/Right page the VIEW, not the cursor: the scroll jumps by a window
and the cursor lands on the first fully visible row. Pinned at an end,
the press falls back to the extreme row.
*/
static void PageScroll(ItemsPage *page, i32 dir)
{
  u32 last = LastSelectable();
  Rect *sb = &page->scroll.asView.bounds;
  i16 viewH = sb->bottom - sb->top;
  i16 old = page->scroll.offset;
  ScrollBy(&page->scroll, (i16)(dir*viewH));
  if (page->scroll.offset == old) {
    MoveSelection(page, dir < 0 ? rowGold : last);
    return;
  }
  i16 top = page->scroll.offset;
  i16 bottom = (i16)(top + viewH);
  u32 sel = dir < 0 ? rowGold : last;
  for (u32 i = rowGold; i <= last; i++) {
    Rect r = RowRect(i);
    if (r.top >= top && r.bottom <= bottom) {
      sel = i;
      break;
    }
  }
  page->selected = sel;
  PlaceCursor(page);
}

static void ItemsPageDraw(View *view)
{
  ItemsPage *page = (ItemsPage*)view;
  DrawPageShell("Items");
  DrawAttunedStrip();
  DrawView((View*)&page->scroll);
}

static void RefreshItemsPage(ItemsPage *page)
{
  page->itemsSeen = ItemsVersion();
  LayoutList(page);
  ClampSelection(page);
  RedrawPage();
  PlaceCursor(page);
}

// is `maybe` somewhere above `of` in the container chain? (a cycle guard
// for Put-item-in)
static bool IsAncestor(Item *maybe, Item *of)
{
  for (Item *c = ItemById(of->source); c; c = ItemById(c->source)) {
    if (c == maybe) return true;
  }
  return false;
}

// a top-level entry, not the container and not one of its ancestors
static bool CanPutIn(Item *cand, Item *container)
{
  return !cand->source && cand != container && !IsAncestor(cand, container);
}

static u32 PutCandidateCount(Item *container)
{
  u32 count = 0;
  for (u32 i = 0; i < NumItems(); i++) {
    if (CanPutIn(ItemAt(i), container)) count++;
  }
  return count;
}

// choose a non-contained entry to place inside the container
static void RunPutItemIn(u32 containerN)
{
  Item *container = ItemAt(containerN);
  u32 *cand = Alloc(NumItems() * sizeof(u32));
  MenuItem *mi = NewMenuItems(NumItems());
  u32 count = 0;
  for (u32 i = 0; i < NumItems(); i++) {
    if (!CanPutIn(ItemAt(i), container)) continue;
    cand[count] = i;
    mi[count].label = GetString(ItemAt(i)->def->id);
    mi[count].handler = nil;
    mi[count].detail = nil;
    mi[count].disabled = false;
    count++;
  }
  if (count) {
    Menu menu;
    InitMenuTitled(&menu, "Put in", mi, count);
    i32 choice = RunMenu(&menu);
    if (choice >= 0) PutItemIn(ItemAt(cand[choice])->id, container->id);
  }
  Free(cand);
  Free(mi);
}

// [A] on an entry: the contextual item menu
static void RunItemMenu(ItemsPage *page)
{
  u32 n = RowItemIndex(page->selected);
  Item *item = ItemAt(n);
  Card *def = item->def;
  bool container = ItemIsContainer(def);

  enum { actOpen, actAttack, actUse, actEdit, actEquip, actAttune,
         actPutIn, actTakeOut, actSell, actDrop };
  i16 acts[11];
  MenuItem items[11] = {0};
  u32 count = 0;

  if (container) {  // a container leads with Open/Close
    items[count].label = (item->flags & INST_OPEN) ? "Close" : "Open";
    acts[count++] = actOpen;
  }
  if (OffersAttacks(item)) {
    items[count].label = "Attack";
    acts[count++] = actAttack;
  }
  if (ItemOnUse(def) || ItemIsTool(def)) {
    items[count].label = "Use";
    acts[count++] = actUse;
  }
  {  // every item has its own price to correct
    items[count].label = "Edit";
    acts[count++] = actEdit;
  }
  if (ItemFlags(def) & (ITEM_WEARABLE | ITEM_HOLDABLE)) {
    items[count].label = (item->flags & INST_EQUIPPED) ? "Unequip" : "Equip";
    acts[count++] = actEquip;
  }
  if (ItemFlags(def) & ITEM_ATTUNABLE) {
    items[count].label = (item->flags & INST_ATTUNED) ? "Unattune" : "Attune";
    acts[count++] = actAttune;
  }
  if (container && PutCandidateCount(item)) {  // above Drop
    items[count].label = "Put item in";
    acts[count++] = actPutIn;
  }
  if (item->source) {  // a contained entry can be taken back out
    items[count].label = "Take out";
    acts[count++] = actTakeOut;
  }
  // the sale price (model.md "Equipment"): treasure (gems, art objects, trade
  // goods) its full price, "valuables… retain their full value"; anything
  // else half, "Equipment fetches half its cost when sold". The prompt
  // confirms it
  static char saleText[16];
  bool treasure = CardStringHash(def, HashStr("category")) == HashStr("Treasure");
  i32 sale = treasure ? (i32)item->price : (i32)item->price / 2;
  StrAppend(NumToString(sale, saleText), saleText + sizeof saleText - 1, " GP");
  if (!container || ContainerIsEmpty(item)) {  // a full one: empty it first
    items[count].label = "Sell";
    acts[count++] = actSell;
  }
  items[count].label = "Drop";
  acts[count++] = actDrop;

  for (u32 i = 0; i < count; i++) {
    items[i].handler = nil;
    items[i].detail = acts[i] == actSell ? saleText : nil;
    items[i].disabled = false;
    // attuning is refused at the limit
    if (acts[i] == actAttune && !(item->flags & INST_ATTUNED)
        && NumAttuned() >= (u32)StatValue("MaxAttuned")) {
      items[i].disabled = true;
    }
  }

  Menu menu;
  InitMenu(&menu, items, count);
  i32 choice = RunMenu(&menu);
  if (choice < 0) return;

  switch (acts[choice]) {
  case actOpen:   SetItemOpen(n, !(item->flags & INST_OPEN)); break;
  case actAttack: RunAttackList(item, HashStr("Attack")); break;
  case actUse:    UseItemAt(n); break;
  case actEdit:   EditItemAt(n); break;
  case actEquip:  SetItemEquipped(n, !(item->flags & INST_EQUIPPED)); break;
  case actAttune: SetItemAttuned(n, !(item->flags & INST_ATTUNED)); break;
  case actPutIn:  RunPutItemIn(n); break;
  case actTakeOut: TakeItemOut(n); break;
  case actSell: {
    i32 gold = RunNumberPrompt("Sell for (GP)", sale, 0, 999999);
    if (gold < 0) break;
    UpdateStat(GetStat("Gold"), StatValue("Gold") + gold);
    DropItemAt(n);  // one unit: a stack keeps the rest
    break;
  }
  case actDrop:
    // dropping a stateful or attuned item destroys what can't be rebuilt
    // (charges, the attunement) — those confirm; so does a non-empty
    // container, which takes its contents with it; a stackable loses nothing
    if (def->numSlots > 0 || (item->flags & INST_ATTUNED)
        || (container && !ContainerIsEmpty(item))) {
      static char prompt[48];
      prompt[0] = 0;
      char *cur = StrCat(prompt, "Drop ");
      *cur = 0;  // StrCat appends at the terminator
      cur = StrCat(cur, GetString(def->id));
      *cur++ = '?';
      *cur = 0;
      if (!RunConfirm(prompt, "Drop", "Cancel")) break;
    }
    DropItemAt(n);
    break;
  }
  RefreshItemsPage(page);
}

// The gold number's bounds are scroll-content coordinates, so they translate
// to screen space for the modal run and restore after (the roll dialog's
// field pattern); the box repaints before the next frame shows.
static void RunGoldEdit(ItemsPage *page)
{
  Rect *sb = &page->scroll.asView.bounds;
  Rect saved = page->gold.asView.bounds;
  OffsetRect(&page->gold.asView.bounds, sb->left, sb->top - page->scroll.offset);
  Run((View*)&page->gold);
  page->gold.asView.bounds = saved;
  InvalRect(sb);
  UpdateScreen();
  PlaceCursor(page);
}

static bool ItemsPageInput(View *view, u16 input)
{
  ItemsPage *page = (ItemsPage*)view;
  u32 last = LastSelectable();
  u32 sel = page->selected;

  // autokey stops at the ends; wrapping around takes a fresh press
  if (KeyFired(BTN_UP)) {
    if (sel == rowFirstItem) MoveSelection(page, rowGold);
    else if (sel > rowFirstItem) MoveSelection(page, sel - 1);
    else if (KeyPressed(BTN_UP) && last != rowGold) MoveSelection(page, last);
  }
  if (KeyFired(BTN_DOWN)) {
    if (sel == rowGold && last != rowGold) MoveSelection(page, rowFirstItem);
    else if (sel >= rowFirstItem && sel < last) MoveSelection(page, sel + 1);
    else if (sel == last && KeyPressed(BTN_DOWN)) MoveSelection(page, rowGold);
  }
  // left/right page the view (see PageScroll)
  if (KeyFired(BTN_LEFT)) PageScroll(page, -1);
  if (KeyFired(BTN_RIGHT)) PageScroll(page, 1);
  if (KeyPressed(BTN_A)) {
    if (sel == rowGold) RunGoldEdit(page);
    else RunItemMenu(page);
  }
  if (KeyPressed(BTN_SELECT) && sel >= rowFirstItem) {
    RunItemDefDetail(RowItem(sel)->def);
  }
  return false;
}

// inventory changes push through here, so the page stays current even when
// the change happens under an open dialog (a used charge repainting pips)
static void ItemsChanged(void)
{
  ItemsPage *page = itemsPage;
  if (!page || !PageIsCurrent(&page->asView)) return;
  page->itemsSeen = ItemsVersion();
  LayoutList(page);
  ClampSelection(page);
  InvalRect(&page->scroll.asView.bounds);
  MoveCursor(page);
}

// the page's action menu extra: adds any defined item to the inventory,
// browsed by category
static char *itemCategories[] = {
  "Weapons", "Armor", "Tools", "Consumable", "Containers", "Magical",
  "Adventuring Gear", "Treasure",
};

/*
Adding an item by hand (model.md "Equipment"): a card with variants asks
which, the plain item first; its price asks "Pay N Gold?"; then its setup
rows open, if it has any.
*/
static void AddItemByHand(Card *def)
{
  u32 variant = CardVariant(def);
  u32 nv;
  i32 *variants = CardList(def, HashStr("variants"), &nv);
  if (variants && !variant) {
    MenuItem *vitems = NewMenuItems(nv + 1);
    for (u32 i = 0; i <= nv; i++) {
      vitems[i] = (MenuItem){0};
      vitems[i].label = GetString(i ? (u32)variants[i - 1] : def->id);
    }
    Menu vmenu;
    InitMenuTitled(&vmenu, GetString(def->id), vitems, nv + 1);
    i32 pick = RunMenu(&vmenu);
    Free(vitems);
    if (pick < 0) return;
    variant = pick ? (u32)variants[pick - 1] : 0;
  }
  u32 id = AddItem(def->id, 1, variant);
  i32 price = ItemPrice(def, variant);
  if (price > 0) {
    static char msg[32];
    char *c = StrAppend(msg, msg + sizeof msg - 1, "Pay ");
    c = NumToString(price, c);
    StrAppend(c, msg + sizeof msg - 1, " Gold?");
    if (RunConfirm(msg, "Pay", "Free")) {
      if (StatValue("Gold") < price) Alert("Not enough Gold");
      else UpdateStat(GetStat("Gold"), StatValue("Gold") - price);
    }
  }
  Item *item = ItemById(id);
  if (item) RunFeatureSetup(item, GetString(def->id));  // no rows: nothing opens
}

static Card **addItemDefs;  // the open menu's rows, for [Select]

static void AddItemSelect(Menu *menu, i32 index)
{
  RunItemDefDetail(addItemDefs[index]);
}

// lists one category's items; true = one was added (close the browse)
static bool AddItemFromCategory(char *category)
{
  u32 want = HashStr(category);
  Card **defs = Alloc(NumCardsOfType('I') * sizeof(Card*));
  MenuItem *items = NewMenuItems(NumCardsOfType('I'));
  addItemDefs = defs;
  u32 count = 0;
  for (u32 i = 0; i < NumCardsOfType('I'); i++) {
    Card *def = CardOfTypeAt('I', i);
    if (CardStringHash(def, HashStr("category")) != want) continue;
    defs[count] = def;
    items[count].label = GetString(def->id);
    items[count].handler = nil;
    items[count].detail = nil;
    items[count].disabled = false;
    count++;
  }
  Menu menu;
  InitMenuTitled(&menu, category, items, count);
  menu.onSelect = AddItemSelect;
  i32 choice = RunMenu(&menu);
  Free(items);
  bool added = choice >= 0;
  if (added) AddItemByHand(defs[choice]);
  Free(defs);
  addItemDefs = 0;
  return added;
}

static void AddItemAction(void)
{
  MenuItem items[ArrayCount(itemCategories)] = {0};
  for (u32 i = 0; i < ArrayCount(itemCategories); i++) {
    items[i].label = itemCategories[i];
  }
  Menu menu;
  InitMenu(&menu, items, ArrayCount(itemCategories));
  // [B] in a category's list returns here; picking an item closes both
  for (;;) {
    i32 cat = RunMenu(&menu);
    if (cat < 0) return;
    if (AddItemFromCategory(itemCategories[cat])) { SetPendingMenuLeaf(nil); return; }
  }
}

static void ItemsPageActivate(View *view, bool active)
{
  ItemsPage *page = (ItemsPage*)view;

  if (!active) {
    HideSprite(page->cursorSprite);
    return;
  }

  // the items changed, or the strip came or went (Max attuned edited)
  bool strip = page->scroll.asView.bounds.top != ContentTop() + StripHeight();
  if (page->itemsSeen != ItemsVersion() || strip) {
    page->itemsSeen = ItemsVersion();
    LayoutList(page);
    ClampSelection(page);
    RedrawPage();
  }
  PlaceCursor(page);
}

void InitItemsPage(ItemsPage *page)
{
  Rect bounds = {0, 0, SCREEN_W, SCREEN_H};
  itemsPage = page;
  InitView(&page->asView, &bounds, ItemsPageDraw, ItemsPageInput,
      ItemsPageActivate, nil);
  page->selected = rowGold;
  page->itemsSeen = ItemsVersion();
  page->cursorSprite = NewSprite(&cursorDef);
  ObserveItems(ItemsChanged);
  SetPageAction(&page->asView, "Add Item", AddItemAction);

  // the gold row's editable number, right-aligned in content coordinates
  Rect goldRow = RowRect(rowGold);
  Rect goldBounds;
  i16 goldW = (i16)TextWidth("00000") + 6;
  SetRect(&goldBounds, goldRow.right - goldW, goldRow.top,
      goldRow.right, goldRow.top + LineHeight());
  InitEditNumView(&page->gold, &goldBounds);
  page->gold.getDisplayValue = GoldGet;
  page->gold.getEditValue = GoldGet;
  page->gold.setValue = GoldSet;

  Rect listBounds = {0, 0, SCREEN_W - SCROLL_BAR_WIDTH, 0};
  InitView(&page->list, &listBounds, ItemsListDraw, nil, nil, nil);

  Rect scrollBounds = {0, LineHeight() + 2, SCREEN_W, SCREEN_H};
  InitScrollView(&page->scroll, &scrollBounds, &page->list, 0);
  LayoutList(page);
}
