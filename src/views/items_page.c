#include "kit.h"
#include "sprite.h"
#include "item.h"
#include "stats.h"
#include "views.h"

#define cursorTile  512
#define sideMargin  10
#define topPad      4
#define markerW     12   // the E/A column before the name

#define rowPitch (LineHeight() + 2)

/*
The items page: gold on a fixed, editable row up top (with the attunement
count beside it), then one scrolling row per inventory entry — worn/attuned
markers, name, quantity, and the definition's widgets. [A] on an entry
opens its menu: Use / Equip or Unequip / Attune or Unattune / Drop, each
shown only when applicable. Selection index 0 is the gold row.
*/

static SpriteDef cursorDef = { SpriteSize8x8, 0, 0, 1, {cursorTile} };

static ItemsPage *itemsPage = 0;  // the single instance, for the observer

static i16 GoldRowTop(void) { return LineHeight() + 4; }

static i32 GoldGet(View *view)
{
  Stat *stat = GetStat("Gold");
  return stat->value + stat->adj;
}

static void GoldSet(View *view, i32 value)
{
  UpdateStat(GetStat("Gold"), Max(0, value));
}
static i16 ScrollTop(void) { return GoldRowTop() + LineHeight() + 4; }

// the entry's leading text: "Potion of Healing x3"
static void ItemLabel(Item *item, char *buf, u32 size)
{
  char *cur = buf;
  for (char *p = item->def->name; *p && (u32)(cur - buf) < size - 8; p++) {
    *cur++ = *p;
  }
  if (item->quantity > 1) {
    *cur++ = ' ';
    *cur++ = 'x';
    cur = NumToString(item->quantity, cur);
  }
  *cur = 0;
}

static void ItemsListDraw(View *view)
{
  FontInfo info;
  GetFontInfo(&info);
  for (u32 i = 0; i < NumItems(); i++) {
    Item *item = ItemAt(i);
    Rect row;
    SetRect(&row, sideMargin, topPad + i*rowPitch,
        SCREEN_W - SCROLL_BAR_WIDTH - sideMargin, topPad + (i + 1)*rowPitch);
    if (!RectVisible(&row)) continue;

    SetColor(BLACK);
    if (item->equipped || item->attuned) {
      char marks[3] = {0};
      char *m = marks;
      if (item->equipped) *m++ = 'E';
      if (item->attuned) *m++ = 'A';
      MoveTo(row.left, row.top + info.ascent);
      Print(marks);
    }

    char label[48];
    ItemLabel(item, label, sizeof(label));
    MoveTo(row.left + markerW, row.top + info.ascent);
    Print(label);

    if (item->view) {
      SetCurrentItem(item);  // bindings read this instance's state
      DrawView(item->view);
      SetCurrentItem(nil);
    }
  }
}

static void LayoutList(ItemsPage *page)
{
  FontInfo info;
  GetFontInfo(&info);
  i16 rowRight = SCREEN_W - SCROLL_BAR_WIDTH - sideMargin;
  for (u32 i = 0; i < NumItems(); i++) {
    Item *item = ItemAt(i);
    if (!item->view) continue;
    char label[48];
    ItemLabel(item, label, sizeof(label));
    i16 left = sideMargin + markerW + (i16)TextWidth(label) + 8;
    Point proposed;
    proposed.h = rowRight - left;
    proposed.v = LineHeight();
    PlaceView(item->view, left, topPad + i*rowPitch);
    LayoutView(item->view, proposed);
  }

  i16 contentHeight = topPad + NumItems()*rowPitch + topPad;
  SetRect(&page->list.bounds, 0, 0, SCREEN_W - SCROLL_BAR_WIDTH, contentHeight);
  page->scroll.contentHeight = contentHeight;
  i16 viewH = page->scroll.asView.bounds.bottom - page->scroll.asView.bounds.top;
  if (page->scroll.offset > contentHeight - viewH) page->scroll.offset = 0;
}

static Rect SelectedRow(ItemsPage *page)
{
  Rect row;
  u32 i = page->selected - 1;  // item index; 0 is the gold row
  SetRect(&row, sideMargin, topPad + i*rowPitch,
      SCREEN_W - SCROLL_BAR_WIDTH - sideMargin, topPad + (i + 1)*rowPitch);
  return row;
}

static void MoveCursor(ItemsPage *page)
{
  if (page->selected == 0) {
    PlaceSprite(page->cursorSprite, sideMargin - 10,
        GoldRowTop() + LineHeight()/2 - 4);
    return;
  }
  if (page->selected > NumItems()) {
    HideSprite(page->cursorSprite);
    return;
  }
  Rect r = SelectedRow(page);
  Rect *sb = &page->scroll.asView.bounds;
  OffsetRect(&r, sb->left, sb->top - page->scroll.offset);
  PlaceSprite(page->cursorSprite, r.left - sideMargin, (r.top + r.bottom)/2 - 4);
}

static void PlaceCursor(ItemsPage *page)
{
  MoveCursor(page);
  if (page->selected <= NumItems()) ShowSprite(page->cursorSprite);
}

static void MoveSelection(ItemsPage *page, u32 selected)
{
  page->selected = selected;
  if (selected > 0) {
    Rect r = SelectedRow(page);
    r.top -= topPad;
    r.bottom += topPad;
    ScrollToVisible(&page->scroll, &r);
  }
  PlaceCursor(page);
}

static void DrawGoldRow(ItemsPage *page)
{
  FontInfo info;
  GetFontInfo(&info);
  i16 top = GoldRowTop();

  Rect area;
  SetRect(&area, sideMargin, top, SCREEN_W - sideMargin, top + LineHeight());
  SetBackground(BG);
  EraseRect(&area);
  SetColor(BLACK);
  MoveTo(sideMargin, top + info.ascent);
  Print("Gold");
  SetBackground(BG);
  DrawView((View*)&page->gold);

  // the attunement count, against its adjustable limit
  char buf[16];
  char *cur = buf;
  cur = NumToString(NumAttuned(), cur);
  *cur++ = '/';
  cur = NumToString(StatValue("MaxAttuned"), cur);
  *cur = 0;
  MoveTo(SCREEN_W/2 - (i16)TextWidth(buf)/2, top + info.ascent);
  Print("Attuned ");
  Print(buf);
}

static void ItemsPageDraw(View *view)
{
  ItemsPage *page = (ItemsPage*)view;
  DrawPageShell("Items");
  DrawGoldRow(page);
  DrawView((View*)&page->scroll);
}

static void RefreshItemsPage(ItemsPage *page)
{
  page->itemsSeen = ItemsVersion();
  LayoutList(page);
  if (page->selected > NumItems()) page->selected = NumItems();
  RedrawPage();
  PlaceCursor(page);
}

// [A] on an entry: the contextual item menu
static void RunItemMenu(ItemsPage *page)
{
  u32 n = page->selected - 1;
  Item *item = ItemAt(n);
  ItemDef *def = item->def;

  enum { actUse, actEquip, actAttune, actDrop };
  i16 acts[4];
  MenuItem items[4];
  u32 count = 0;

  if (def->onUse) {
    items[count].label = "Use";
    acts[count++] = actUse;
  }
  if (def->flags & ITEM_WEARABLE) {
    items[count].label = item->equipped ? "Unequip" : "Equip";
    acts[count++] = actEquip;
  }
  if (def->flags & ITEM_ATTUNABLE) {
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
  case actUse:    UseItemAt(n); break;
  case actEquip:  SetItemEquipped(n, !item->equipped); break;
  case actAttune: SetItemAttuned(n, !item->attuned); break;
  case actDrop:   DropItemAt(n); break;
  }
  RefreshItemsPage(page);
}

static bool ItemsPageInput(View *view, u16 input)
{
  ItemsPage *page = (ItemsPage*)view;
  u32 count = NumItems();  // selection 0..count (gold + entries)

  u32 sel = page->selected;

  // autokey stops at the ends; wrapping around takes a fresh press
  if (KeyFired(BTN_UP)) {
    if (sel > 0) MoveSelection(page, sel - 1);
    else if (KeyPressed(BTN_UP)) MoveSelection(page, count);
  }
  if (KeyFired(BTN_DOWN)) {
    if (sel < count) MoveSelection(page, sel + 1);
    else if (KeyPressed(BTN_DOWN)) MoveSelection(page, 0);
  }
  if (KeyPressed(BTN_A)) {
    if (sel == 0) {
      Run((View*)&page->gold);
      RedrawPage();
      PlaceCursor(page);
    } else if (sel <= count) {
      RunItemMenu(page);
    }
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
  if (page->selected > NumItems()) page->selected = NumItems();
  InvalRect(&page->scroll.asView.bounds);
  MoveCursor(page);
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
    if (page->selected > NumItems()) page->selected = NumItems();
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
  page->selected = 0;
  page->itemsSeen = ItemsVersion();
  page->cursorSprite = NewSprite(&cursorDef);
  ObserveItems(ItemsChanged);

  // the gold row's editable number, fixed in screen coordinates
  Rect goldBounds;
  i16 goldW = (i16)TextWidth("00000") + 6;
  SetRect(&goldBounds, SCREEN_W - sideMargin - goldW, GoldRowTop(),
      SCREEN_W - sideMargin, GoldRowTop() + LineHeight());
  InitEditNumView(&page->gold, &goldBounds);
  page->gold.getDisplayValue = GoldGet;
  page->gold.getEditValue = GoldGet;
  page->gold.setValue = GoldSet;

  Rect listBounds = {0, 0, SCREEN_W - SCROLL_BAR_WIDTH, 0};
  InitView(&page->list, &listBounds, ItemsListDraw, nil, nil, nil);

  Rect scrollBounds = {0, ScrollTop(), SCREEN_W, SCREEN_H};
  InitScrollView(&page->scroll, &scrollBounds, &page->list, 0);
  LayoutList(page);
}
