#include "kit.h"
#include "sprite.h"
#include "ui.h"
#include "views.h"

#define cursorTile  512
#define gutterWidth 12  // room for the cursor left of the labels
#define windowPad   6

static SpriteDef cursorDef = {
  SpriteSize8x8,
  0,  // static sheet palette bank
  0,  // no animation
  1,
  {cursorTile}
};

// menus are modal, so every menu shares one cursor sprite
static u32 cursor;
static bool cursorMade = false;

static bool Scrolls(Menu *menu) { return menu->numItems > menu->maxVisible; }

static void PlaceMenuCursor(Menu *menu)
{
  Rect *b = &menu->asView.bounds;
  i16 lineHeight = LineHeight();
  i16 row = menu->selected - menu->offset;
  i16 y = b->top + windowPad + row*lineHeight + (lineHeight - 8)/2 + 1;
  PlaceSprite(cursor, b->left + windowPad, y);
}

// clamps offset so the selection is visible; returns whether it moved
static bool EnsureVisible(Menu *menu)
{
  u32 old = menu->offset;
  if (menu->selected < menu->offset) {
    menu->offset = menu->selected;
  } else if (menu->selected >= menu->offset + menu->maxVisible) {
    menu->offset = menu->selected - menu->maxVisible + 1;
  }
  return menu->offset != old;
}

static void DrawScrollbar(Menu *menu)
{
  if (!Scrolls(menu)) return;
  Rect *b = &menu->asView.bounds;

  Rect bar;
  SetRect(&bar, b->right - 3 - SCROLL_BAR_WIDTH, b->top + 3, b->right - 3, b->bottom - 3);
  FillRect(&bar, BLACK);

  Rect track;
  SetRect(&track, bar.left + 1, bar.top + 1, bar.left + 2, bar.bottom - 1);
  i16 trackH = track.bottom - track.top;
  i16 thumbH = Max(1, trackH * (i16)menu->maxVisible / (i16)menu->numItems);
  i16 maxOff = menu->numItems - menu->maxVisible;
  i16 thumbTop = track.top + (trackH - thumbH) * (i16)menu->offset / maxOff;

  Rect thumb;
  SetRect(&thumb, track.left, thumbTop, track.right, thumbTop + thumbH);
  FillRect(&thumb, LT_GRAY);
}

static void DrawItems(Menu *menu)
{
  FontInfo info;
  GetFontInfo(&info);
  i16 lineHeight = LineHeight();
  Rect *b = &menu->asView.bounds;

  i16 sb = Scrolls(menu) ? SCROLL_BAR_WIDTH + 2 : 0;
  Rect area;
  SetRect(&area, b->left + 3, b->top + windowPad, b->right - 3 - sb, b->bottom - windowPad);
  SetBackground(WIN_BG);
  EraseRect(&area);

  u32 last = Min(menu->offset + menu->maxVisible, menu->numItems);
  for (u32 i = menu->offset; i < last; i++) {
    MenuItem *item = &menu->items[i];
    i16 row = i - menu->offset;
    i16 baseline = b->top + windowPad + row*lineHeight + info.ascent;

    SetColor(item->disabled ? DK_GRAY : BLACK);
    MoveTo(b->left + windowPad + gutterWidth, baseline);
    Print(item->label);

    if (item->detail) {
      MoveTo(area.right - 4 - (i16)TextWidth(item->detail), baseline);
      Print(item->detail);
    }
  }
}

static void MenuDraw(View *view)
{
  Menu *menu = (Menu*)view;
  DrawWindow(&view->bounds);
  DrawItems(menu);
  DrawScrollbar(menu);
}

static bool MenuInput(View *view, u16 input)
{
  Menu *menu = (Menu*)view;

  // autokey stops at the ends; wrapping around takes a fresh press
  if (KeyFired(BTN_UP)) {
    if (menu->selected > 0) menu->selected--;
    else if (KeyPressed(BTN_UP)) menu->selected = menu->numItems - 1;
    if (EnsureVisible(menu)) { DrawItems(menu); DrawScrollbar(menu); }
    PlaceMenuCursor(menu);
  }
  if (KeyFired(BTN_DOWN)) {
    if (menu->selected < menu->numItems - 1) menu->selected++;
    else if (KeyPressed(BTN_DOWN)) menu->selected = 0;
    if (EnsureVisible(menu)) { DrawItems(menu); DrawScrollbar(menu); }
    PlaceMenuCursor(menu);
  }
  if (KeyPressed(BTN_SELECT) && menu->onSelect) {
    menu->onSelect(menu, menu->selected);
    DrawItems(menu);
    DrawScrollbar(menu);
    PlaceMenuCursor(menu);
  }
  if (KeyPressed(BTN_A) && !menu->items[menu->selected].disabled) {
    menu->chosen = true;
    return true;
  }
  if (KeyPressed(BTN_B)) {
    return true;
  }
  return false;
}

static void MenuActivate(View *view, bool active)
{
  Menu *menu = (Menu*)view;

  if (!active) {
    if (cursorMade) HideSprite(cursor);
    return;
  }

  if (!cursorMade) {
    cursor = NewSprite(&cursorDef);
    cursorMade = true;
  }
  menu->chosen = false;
  EnsureVisible(menu);
  PlaceMenuCursor(menu);
  ShowSprite(cursor);
}

void InitMenu(Menu *menu, MenuItem *items, u32 numItems)
{
  Assert(numItems > 0);

  i16 lineHeight = LineHeight();
  i16 labelWidth = 0;
  i16 detailWidth = 0;
  for (u32 i = 0; i < numItems; i++) {
    labelWidth = Max(labelWidth, (i16)TextWidth(items[i].label));
    if (items[i].detail) {
      detailWidth = Max(detailWidth, (i16)TextWidth(items[i].detail) + 10);
    }
  }
  labelWidth += detailWidth;

  // cap the visible rows to what fits on screen; the rest scroll
  u32 maxVisible = (SCREEN_H - 2*windowPad - 8) / lineHeight;
  if (maxVisible < 1) maxVisible = 1;
  u32 visible = Min(numItems, maxVisible);
  bool scrolls = numItems > maxVisible;

  i16 width = labelWidth + gutterWidth + 2*windowPad + (scrolls ? SCROLL_BAR_WIDTH + 2 : 0);
  i16 height = visible*lineHeight + 2*windowPad;

  Rect bounds;
  bounds.left = SCREEN_W/2 - width/2;
  bounds.top = SCREEN_H/2 - height/2;
  bounds.right = bounds.left + width;
  bounds.bottom = bounds.top + height;

  InitView((View*)menu, &bounds, MenuDraw, MenuInput, MenuActivate, nil);
  menu->items = items;
  menu->numItems = numItems;
  menu->selected = 0;
  menu->offset = 0;
  menu->maxVisible = maxVisible;
  menu->chosen = false;
  menu->onSelect = nil;
}

// The selection persists between runs, so reopening a menu starts on the
// last-chosen item.
i32 RunMenu(Menu *menu)
{
  Run((View*)menu);
  return menu->chosen ? (i32)menu->selected : -1;
}

// <labels> ^Menu: a menu built from a list of label hashes; pushes the
// chosen index, or -1 on dismiss. The generic chooser for feature code.
void TrapMenu(CalcState *state)
{
  Assert(state->top >= 1);
  i32 *labels = GetList(state, state->stack[--state->top]);

  MenuItem items[16];
  u32 count = Min(VecCount(labels), ArrayCount(items));
  for (u32 i = 0; i < count; i++) {
    items[i].label = GetString((u32)labels[i]);
    items[i].handler = nil;
    items[i].detail = nil;
    items[i].disabled = false;
  }

  Menu menu;
  InitMenu(&menu, items, count);
  state->stack[state->top++] = RunMenu(&menu);
}
