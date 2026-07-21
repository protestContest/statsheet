#include "kit.h"
#include "sprite.h"
#include "attack.h"
#include "hooks.h"
#include "item.h"
#include "stats.h"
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
  if (item->equipped) *cur++ = 'E';
  if (item->attuned) *cur++ = 'A';
  *cur = 0;
}

// width the right-aligned trailers claim from the row, gaps included
static i16 TrailerWidth(Item *item)
{
  i16 width = 0;
  if (item->quantity > 1) {
    char buf[8] = {'x'};
    NumToString(item->quantity, buf + 1);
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

  for (u32 i = 0; i < NumItems(); i++) {
    Item *item = ItemAt(i);
    row = RowRect(rowFirstItem + i);
    if (!RectVisible(&row)) continue;

    SetColor(BLACK);
    MoveTo(row.left, row.top + info.ascent);
    Print(GetString(item->def->id));

    i16 right = row.right;
    if (item->quantity > 1) {
      char buf[8] = {'x'};
      NumToString(item->quantity, buf + 1);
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

static void LayoutList(ItemsPage *page)
{
  for (u32 i = 0; i < NumItems(); i++) {
    Item *item = ItemAt(i);
    if (!item->view) continue;
    Rect row = RowRect(rowFirstItem + i);
    i16 left = row.left + (i16)TextWidth(GetString(item->def->id)) + 8;
    i16 trailer = TrailerWidth(item);
    i16 right = row.right - trailer - (trailer ? colGap : 0);
    Point proposed;
    proposed.h = right - left;
    proposed.v = LineHeight();
    PlaceView(item->view, left, row.top);
    LayoutView(item->view, proposed);
  }

  i16 contentHeight = topPad + (rowFirstItem + NumItems())*rowPitch + topPad;
  SetRect(&page->list.bounds, 0, 0, SCREEN_W - SCROLL_BAR_WIDTH, contentHeight);
  page->scroll.contentHeight = contentHeight;
  i16 viewH = page->scroll.asView.bounds.bottom - page->scroll.asView.bounds.top;
  if (page->scroll.offset > contentHeight - viewH) page->scroll.offset = 0;
}

// the highest selectable row: the last entry, or gold when the bag is empty
static u32 LastSelectable(void)
{
  return NumItems() ? rowFirstItem + NumItems() - 1 : rowGold;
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

static void ItemsPageDraw(View *view)
{
  ItemsPage *page = (ItemsPage*)view;
  DrawPageShell("Items");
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

// [A] on an entry: the contextual item menu
static void RunItemMenu(ItemsPage *page)
{
  u32 n = page->selected - rowFirstItem;
  Item *item = ItemAt(n);
  Card *def = item->def;

  enum { actAttack, actUse, actEdit, actEquip, actAttune, actDrop };
  i16 acts[6];
  MenuItem items[6];
  u32 count = 0;

  if (OffersAttacks(item)) {
    items[count].label = "Attack";
    acts[count++] = actAttack;
  }
  if (ItemOnUse(def)) {
    items[count].label = "Use";
    acts[count++] = actUse;
  }
  if (ItemOnEdit(def)) {
    items[count].label = "Edit";
    acts[count++] = actEdit;
  }
  if (ItemFlags(def) & ITEM_WEARABLE) {
    items[count].label = item->equipped ? "Unequip" : "Equip";
    acts[count++] = actEquip;
  }
  if (ItemFlags(def) & ITEM_ATTUNABLE) {
    items[count].label = item->attuned ? "Unattune" : "Attune";
    acts[count++] = actAttune;
  }
  items[count].label = "Drop";
  acts[count++] = actDrop;

  for (u32 i = 0; i < count; i++) {
    items[i].handler = nil;
    items[i].detail = nil;
    items[i].disabled = false;
    // attuning is refused at the limit
    if (acts[i] == actAttune && !item->attuned
        && NumAttuned() >= (u32)StatValue("MaxAttuned")) {
      items[i].disabled = true;
    }
  }

  Menu menu;
  InitMenu(&menu, items, count);
  i32 choice = RunMenu(&menu);
  if (choice < 0) return;

  switch (acts[choice]) {
  case actAttack: RunAttackList(item); break;
  case actUse:    UseItemAt(n); break;
  case actEdit:   EditItemAt(n); break;
  case actEquip:  SetItemEquipped(n, !item->equipped); break;
  case actAttune: SetItemAttuned(n, !item->attuned); break;
  case actDrop:
    // dropping a stateful or attuned item destroys what can't be rebuilt
    // (charges, the attunement) — those confirm; a stackable loses nothing
    if (def->numSlots > 0 || item->attuned) {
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

  // autokey stops at the ends; wrapping around takes a fresh press.
  // The attunement row is display only: the cursor steps over it.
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
  if (KeyPressed(BTN_A)) {
    if (sel == rowGold) RunGoldEdit(page);
    else RunItemMenu(page);
  }
  if (KeyPressed(BTN_SELECT) && sel >= rowFirstItem) {
    RunItemDefDetail(ItemAt(sel - rowFirstItem)->def);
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
  "Adventuring Gear",
};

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
  MenuItem *items = Alloc(NumCardsOfType('I') * sizeof(MenuItem));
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
  if (added) AddItem(defs[choice]->id, 1);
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
    if (AddItemFromCategory(itemCategories[cat])) return;
  }
}

static void ItemsPageActivate(View *view, bool active)
{
  ItemsPage *page = (ItemsPage*)view;

  if (!active) {
    HideSprite(page->cursorSprite);
    return;
  }

  if (page->itemsSeen != ItemsVersion()) {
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
