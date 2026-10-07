#include "kit.h"
#include "sprite.h"
#include "ui.h"
#include "views.h"

#define gutterWidth 12  // room for the cursor left of the labels
#define windowPad   6

// a leaf item's action, carried while its menu chain unwinds
static void (*pendingLeaf)(void);

static void NoLeaf(void) {}

// a hierarchical item that finished its work unwinds the chain: with the
// action to run over the main screen, or with nothing more to do
void SetPendingMenuLeaf(void (*fn)(void)) { pendingLeaf = fn ? fn : NoLeaf; }

void (*TakePendingMenuLeaf(void))(void)
{
  void (*fn)(void) = pendingLeaf;
  pendingLeaf = nil;
  return fn;
}

static bool Scrolls(Menu *menu) { return menu->numItems > menu->maxVisible; }

// the flush top of the scrolling area: right under the title/info of a
// titled menu, so they clip scrolled pixels with no seam; else the
// window's own top pad
static i16 AreaTop(Menu *menu)
{
  Rect *b = &menu->asView.bounds;
  if (!menu->title && !menu->info) return b->top + windowPad;
  i16 top = b->top + 3;
  if (menu->title) top += DialogTitleHeight();
  if (menu->info) top += LineHeight() + 2;
  return top;
}

// rows tile the scroll area from its top edge — the whole-row blit
// scroll (ScrollRect + a one-line exposed-strip repaint) depends on this,
// so no internal offset here. Flush under the title, which clips the
// scrolled pixels.
static i16 ItemsTop(Menu *menu)
{
  return AreaTop(menu);
}

static void PlaceMenuCursor(Menu *menu)
{
  Rect *b = &menu->asView.bounds;
  i16 lineHeight = LineHeight();
  i16 row = menu->selected - menu->offset;
  i16 y = ItemsTop(menu) + row*lineHeight + (lineHeight - 8)/2 + 1;
  PlaceListCursor(b->left + windowPad, y);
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
  // spans the scroll area — flush under the title, matching the rows
  SetRect(&bar, b->right - 3 - SCROLL_BAR_WIDTH, AreaTop(menu),
      b->right - 3, b->bottom - 3);
  DrawListScrollbar(&bar, menu->numItems, menu->maxVisible, menu->offset);
}

static Rect ItemsArea(Menu *menu)
{
  Rect *b = &menu->asView.bounds;
  i16 sb = Scrolls(menu) ? SCROLL_BAR_WIDTH + 2 : 0;
  Rect area;
  SetRect(&area, b->left + 3, AreaTop(menu), b->right - 3 - sb, b->bottom - windowPad);
  return area;
}

static void DrawItems(Menu *menu)
{
  FontInfo info;
  GetFontInfo(&info);
  i16 lineHeight = LineHeight();
  Rect *b = &menu->asView.bounds;

  Rect area = ItemsArea(menu);
  SetBackground(WIN_BG);
  EraseRect(&area);

  u32 last = Min(menu->offset + menu->maxVisible, menu->numItems);
  for (u32 i = menu->offset; i < last; i++) {
    MenuItem *item = &menu->items[i];
    i16 row = i - menu->offset;
    i16 top = ItemsTop(menu) + row*lineHeight;

    // a scroll step's clipped repaint renders only the exposed row
    Rect rowRect = { area.left, top, area.right, (i16)(top + lineHeight) };
    if (!RectVisible(&rowRect)) continue;

    DrawListRow(b->left + windowPad + gutterWidth, area.right - 4,
        top + info.ascent, item->label, item->detail, item->disabled, false);

    i32 total, used;
    if (menu->rowCharges && menu->rowCharges(menu, i, &total, &used)) {
      DrawCharges(area.right - 4 - ChargesWidth(total),
          top + (lineHeight - ChargeCellSize())/2, total, used);
    }
  }
}

// Scroll the item area to the current offset: blit the surviving rows,
// then repaint only the exposed strip through the run stack's clipped
// pass — the scroll view's pattern (ScrollTo). A jump with no survivors
// (a wrap, a page skip) falls back to the full redraw.
static void ScrollItems(Menu *menu, u32 oldOffset)
{
  if (menu->offset == oldOffset) return;
  Rect area = ItemsArea(menu);
  i16 delta = (i16)(((i32)menu->offset - (i32)oldOffset)*LineHeight());
  if (Abs(delta) >= area.bottom - area.top) {
    DrawItems(menu);
  } else {
    ScrollRect(&area, 0, (i16)(-delta));
    UpdateScreen();
  }
  DrawScrollbar(menu);
}

static void MenuDraw(View *view)
{
  Menu *menu = (Menu*)view;
  DrawWindow(&view->bounds);
  if (menu->title) DrawDialogTitle(&view->bounds, menu->title);
  if (menu->info) {
    FontInfo fi;
    GetFontInfo(&fi);
    SetColor(GRAY);
    // the info line sits just under the title, above the scroll area
    i16 y = view->bounds.top + 3 + (menu->title ? DialogTitleHeight() : 0);
    MoveTo(view->bounds.left + windowPad, y + fi.ascent);
    Print(menu->info);
  }
  DrawItems(menu);
  DrawScrollbar(menu);
}

static bool MenuInput(View *view, u16 input)
{
  Menu *menu = (Menu*)view;

  // autokey stops at the ends; wrapping around takes a fresh press
  if (KeyFired(BTN_UP)) {
    u32 old = menu->offset;
    if (menu->selected > 0) menu->selected--;
    else if (KeyPressed(BTN_UP)) menu->selected = menu->numItems - 1;
    EnsureVisible(menu);
    ScrollItems(menu, old);
    PlaceMenuCursor(menu);
  }
  if (KeyFired(BTN_DOWN)) {
    u32 old = menu->offset;
    if (menu->selected < menu->numItems - 1) menu->selected++;
    else if (KeyPressed(BTN_DOWN)) menu->selected = 0;
    EnsureVisible(menu);
    ScrollItems(menu, old);
    PlaceMenuCursor(menu);
  }
  // [Left]/[Right] move by a full page of rows in a scrolling menu
  if (Scrolls(menu)) {
    if (KeyFired(BTN_LEFT) && menu->selected > 0) {
      u32 old = menu->offset;
      menu->selected = menu->selected > menu->maxVisible
          ? menu->selected - menu->maxVisible : 0;
      EnsureVisible(menu);
      ScrollItems(menu, old);
      PlaceMenuCursor(menu);
    }
    if (KeyFired(BTN_RIGHT) && menu->selected < menu->numItems - 1) {
      u32 old = menu->offset;
      menu->selected = Min(menu->selected + menu->maxVisible,
          menu->numItems - 1);
      EnsureVisible(menu);
      ScrollItems(menu, old);
      PlaceMenuCursor(menu);
    }
  }
  if (KeyPressed(BTN_SELECT) && menu->onSelect) {
    menu->onSelect(menu, menu->selected);
    if (menu->close) return true;  // the callback dismissed us (cancelled)
    DrawItems(menu);
    DrawScrollbar(menu);
    PlaceMenuCursor(menu);
  }
  if (KeyPressed(BTN_A) && !menu->items[menu->selected].disabled) {
    MenuItem *item = &menu->items[menu->selected];
    if (item->handler && item->leaf) {
      // a LEAF action: unwind the whole chain first; the outermost owner
      // runs it over the main screen (TakePendingMenuLeaf)
      pendingLeaf = item->handler;
      return true;
    }
    if (item->handler) {
      // a HIERARCHICAL item runs in place: this menu stays on the run
      // stack beneath whatever it opens, so [B] above walks BACK here
      item->handler();
      if (pendingLeaf) return true;  // a leaf below is unwinding us too
      DrawItems(menu);
      DrawScrollbar(menu);
      PlaceMenuCursor(menu);
      ShowListCursor();
      return false;
    }
    menu->chosen = true;  // a plain item: choose and close; the caller
    return true;          // dispatches on RunMenu's return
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
    HideListCursor();
    return;
  }

  menu->chosen = false;
  EnsureVisible(menu);
  PlaceMenuCursor(menu);
  ShowListCursor();
}

// the shared layout; reads menu->info, which the Init wrappers set first
static void LayoutMenu(Menu *menu, char *title, MenuItem *items, u32 numItems)
{
  if (numItems == 0) {  // nothing to show: RunMenu answers -1
    menu->items = items;
    menu->numItems = 0;
    menu->chosen = false;
    return;
  }

  i16 lineHeight = LineHeight();
  i16 titleH = title ? 3 + DialogTitleHeight() : 0;
  i16 infoH = menu->info ? lineHeight + 2 : 0;
  i16 labelWidth = 0;
  i16 detailWidth = 0;
  for (u32 i = 0; i < numItems; i++) {
    labelWidth = Max(labelWidth, (i16)TextWidth(items[i].label));
    if (items[i].detail) {
      detailWidth = Max(detailWidth, (i16)TextWidth(items[i].detail) + 10);
    }
  }
  labelWidth += detailWidth;
  if (title) labelWidth = Max(labelWidth, (i16)TextWidth(title));
  if (menu->info) labelWidth = Max(labelWidth, (i16)TextWidth(menu->info));

  // cap the visible rows to what fits on screen; the rest scroll
  u32 maxVisible = (SCREEN_H - 2*windowPad - 8 - titleH - infoH) / lineHeight;
  if (maxVisible < 1) maxVisible = 1;
  u32 visible = Min(numItems, maxVisible);
  bool scrolls = numItems > maxVisible;

  // mirrors the draw geometry (label at windowPad+gutter, detail ending
  // 4px inside the 3px frame margin), so the longest row never truncates
  i16 width = Min(SCREEN_W - 16,
      windowPad + gutterWidth + labelWidth + 4 + 3
      + (scrolls ? SCROLL_BAR_WIDTH + 2 : 0));
  // the scroll area (AreaTop .. bottom-windowPad) must be exactly
  // visible*lineHeight so rows tile it with no slack — the blit-scroll
  // depends on it. A titled/info menu's rows sit flush under the header
  // (AreaTop = titleH+infoH), an untitled menu's under a top windowPad.
  i16 areaTopOff = (title || menu->info) ? titleH + infoH : windowPad;
  i16 height = areaTopOff + visible*lineHeight + windowPad;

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
  menu->close = false;
  menu->title = title;
  menu->onSelect = nil;
  menu->rowCharges = nil;
}

void InitMenuTitled(Menu *menu, char *title, MenuItem *items, u32 numItems)
{
  menu->info = nil;
  LayoutMenu(menu, title, items, numItems);
}

// title plus a short message under it ("Choose a skill...")
void InitMenuMsg(Menu *menu, char *title, char *info, MenuItem *items,
    u32 numItems)
{
  menu->info = info;
  LayoutMenu(menu, title, items, numItems);
}

void InitMenu(Menu *menu, MenuItem *items, u32 numItems)
{
  InitMenuTitled(menu, nil, items, numItems);
}

// widen a laid-out menu for row decorations (charges strips) the labels
// didn't account for; recentered, capped like the layout
void WidenMenu(Menu *menu, i16 extra)
{
  Rect *b = &menu->asView.bounds;
  i16 width = Min(SCREEN_W - 16, (i16)(b->right - b->left + extra));
  b->left = SCREEN_W/2 - width/2;
  b->right = b->left + width;
}

// The selection persists between runs, so reopening a menu starts on the
// last-chosen item.
i32 RunMenu(Menu *menu)
{
  if (menu->numItems == 0) return -1;
  Run((View*)menu);
  return menu->chosen ? (i32)menu->selected : -1;
}

// <labels> ^Menu: a menu built from a list of label hashes; pushes the
// chosen index, or -1 on dismiss. The generic chooser for feature code.
void TrapMenu(CalcState *state)
{
  Assert(state->top >= 1);
  i32 *labels = GetList(state, state->stack[--state->top]);

  u32 count = VecCount(labels);
  MenuItem *items = Alloc(count * sizeof(MenuItem));
  for (u32 i = 0; i < count; i++) {
    items[i].label = GetString((u32)labels[i]);
    items[i].handler = nil;
    items[i].detail = nil;
    items[i].disabled = false;
  }

  Menu menu;
  InitMenu(&menu, items, count);
  state->stack[state->top++] = RunMenu(&menu);
  Free(items);
}

// <title> <info> <labels> <disabled> <current> ^Choose: ^Menu with a title
// bar and a short message under it ("Skillful" / "Choose a skill to become
// proficient in"). `disabled` is a parallel 0/1 list (a list id, 0 = none)
// dimming rows [A] won't take — Magic Initiate's Spell List disables lists
// ^Granted says are taken. `current` is the previously chosen label's hash
// (0 = none): the menu opens with it selected, so re-running a setup item
// shows its remembered pick. Pushes the chosen index, -1 on cancel.
void TrapChoose(CalcState *state)
{
  Assert(state->top >= 5);
  u32 current = (u32)state->stack[--state->top];
  u32 disabledId = (u32)state->stack[--state->top];
  i32 *labels = GetList(state, state->stack[--state->top]);
  u32 info = (u32)state->stack[--state->top];
  u32 title = (u32)state->stack[--state->top];
  i32 *disabled = disabledId ? GetList(state, disabledId) : 0;  // 0 = none

  u32 count = VecCount(labels);
  MenuItem *items = Alloc(count * sizeof(MenuItem));
  for (u32 i = 0; i < count; i++) {
    items[i].label = GetString((u32)labels[i]);
    items[i].handler = nil;
    items[i].detail = nil;
    items[i].disabled = disabled && i < VecCount(disabled) && disabled[i];
  }

  Menu menu;
  // info 0 = no message line, the hash convention everywhere
  InitMenuMsg(&menu, GetString(title), info ? GetString(info) : nil,
      items, count);
  if (current) {
    for (u32 i = 0; i < count; i++) {
      if ((u32)labels[i] == current) menu.selected = i;
    }
  }
  state->stack[state->top++] = RunMenu(&menu);
  Free(items);
}
