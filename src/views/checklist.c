#include "kit.h"
#include "sprite.h"
#include "ui.h"
#include "views.h"

/*
A checklist (design.md "Leveling Up" / "UI Architecture"): a menu whose items
are one-time steps. [A] runs the selected item's handler in place, checks it
off, and advances to the next unrun item; [B] leaves. Modeled on the menu,
with a title bar and per-item check marks.
*/

#define cursorTile  512
#define gutterWidth 12
#define windowPad   6

static SpriteDef cursorDef = { SpriteSize8x8, 0, 0, 1, {cursorTile} };
static u32 cursor;
static bool cursorMade = false;

static bool Scrolls(Checklist *cl) { return cl->numItems > cl->maxVisible; }
static i16 ItemsTop(Checklist *cl)
{
  return cl->asView.bounds.top + DialogTitleHeight() + windowPad;
}

static void PlaceCursor(Checklist *cl)
{
  i16 lh = LineHeight();
  i16 row = (i16)(cl->selected - cl->offset);
  i16 y = ItemsTop(cl) + row*lh + (lh - 8)/2 + 1;
  PlaceSprite(cursor, cl->asView.bounds.left + windowPad, y);
}

static bool EnsureVisible(Checklist *cl)
{
  u32 old = cl->offset;
  if (cl->selected < cl->offset) cl->offset = cl->selected;
  else if (cl->selected >= cl->offset + cl->maxVisible) {
    cl->offset = cl->selected - cl->maxVisible + 1;
  }
  return cl->offset != old;
}

// next not-done item after `from` (wrapping); `from` itself if all are done
static u32 NextUndone(Checklist *cl, u32 from)
{
  for (u32 step = 1; step <= cl->numItems; step++) {
    u32 i = (from + step) % cl->numItems;
    if (!cl->done[i]) return i;
  }
  return from;
}

// a small check mark drawn in the row's left gutter
static void DrawCheck(i16 x, i16 y)
{
  SetColor(BLACK);
  MoveTo(x, y + 2);
  LineTo(x + 2, y + 5);
  LineTo(x + 6, y - 2);
}

static void DrawItems(Checklist *cl)
{
  FontInfo info;
  GetFontInfo(&info);
  i16 lh = LineHeight();
  Rect *b = &cl->asView.bounds;
  i16 top = ItemsTop(cl);

  i16 sb = Scrolls(cl) ? SCROLL_BAR_WIDTH + 2 : 0;
  Rect area;
  SetRect(&area, b->left + 3, top, b->right - 3 - sb, b->bottom - windowPad);
  SetBackground(WIN_BG);
  EraseRect(&area);

  u32 last = Min(cl->offset + cl->maxVisible, cl->numItems);
  for (u32 i = cl->offset; i < last; i++) {
    i16 row = (i16)(i - cl->offset);
    i16 baseline = top + row*lh + info.ascent;

    if (cl->done[i]) DrawCheck(b->left + windowPad + 1, baseline);

    SetColor(cl->done[i] ? DK_GRAY : BLACK);
    MoveTo(b->left + windowPad + gutterWidth, baseline);
    Print(cl->items[i].label);
  }
}

static void ChecklistDraw(View *view)
{
  Checklist *cl = (Checklist*)view;
  DrawWindow(&view->bounds);
  DrawDialogTitle(&view->bounds, cl->title);
  DrawItems(cl);
}

static bool ChecklistInput(View *view, u16 input)
{
  Checklist *cl = (Checklist*)view;

  if (KeyFired(BTN_UP)) {
    if (cl->selected > 0) cl->selected--;
    else if (KeyPressed(BTN_UP)) cl->selected = cl->numItems - 1;
    if (EnsureVisible(cl)) DrawItems(cl);
    PlaceCursor(cl);
  }
  if (KeyFired(BTN_DOWN)) {
    if (cl->selected < cl->numItems - 1) cl->selected++;
    else if (KeyPressed(BTN_DOWN)) cl->selected = 0;
    if (EnsureVisible(cl)) DrawItems(cl);
    PlaceCursor(cl);
  }
  if (KeyPressed(BTN_SELECT) && cl->onSelect) {
    cl->onSelect(cl->selected);
    ChecklistDraw(view);  // the card detail covered us
    ShowSprite(cursor);
    PlaceCursor(cl);
  }
  if (KeyPressed(BTN_A)) {
    if (cl->run) cl->run(cl->selected);
    cl->done[cl->selected] = true;
    cl->selected = NextUndone(cl, cl->selected);
    EnsureVisible(cl);
    // the handler may have shown a modal over us; repaint the whole view
    ChecklistDraw(view);
    ShowSprite(cursor);
    PlaceCursor(cl);
  }
  if (KeyPressed(BTN_B)) return true;
  return false;
}

static void ChecklistActivate(View *view, bool active)
{
  Checklist *cl = (Checklist*)view;
  if (!active) {
    if (cursorMade) HideSprite(cursor);
    return;
  }
  if (!cursorMade) {
    cursor = NewSprite(&cursorDef);
    cursorMade = true;
  }
  EnsureVisible(cl);
  PlaceCursor(cl);
  ShowSprite(cursor);
}

void InitChecklist(Checklist *cl, char *title, MenuItem *items, bool *done,
    u32 numItems, void (*run)(u32 index))
{
  Assert(numItems > 0);
  i16 lh = LineHeight();

  i16 labelWidth = 0;
  for (u32 i = 0; i < numItems; i++) {
    labelWidth = Max(labelWidth, (i16)TextWidth(items[i].label));
  }
  i16 titleWidth = title ? (i16)TextWidth(title) : 0;

  u32 maxVisible = (SCREEN_H - DialogTitleHeight() - 2*windowPad - 8) / lh;
  if (maxVisible < 1) maxVisible = 1;
  u32 visible = Min(numItems, maxVisible);
  bool scrolls = numItems > maxVisible;

  i16 body = labelWidth + gutterWidth + 2*windowPad + (scrolls ? SCROLL_BAR_WIDTH + 2 : 0);
  i16 width = Max(body, titleWidth + 2*windowPad);
  i16 height = DialogTitleHeight() + visible*lh + 2*windowPad;

  Rect bounds;
  bounds.left = SCREEN_W/2 - width/2;
  bounds.top = SCREEN_H/2 - height/2;
  bounds.right = bounds.left + width;
  bounds.bottom = bounds.top + height;

  InitView((View*)cl, &bounds, ChecklistDraw, ChecklistInput, ChecklistActivate, nil);
  cl->title = title;
  cl->items = items;
  cl->done = done;
  cl->numItems = numItems;
  cl->run = run;
  cl->onSelect = nil;
  cl->selected = 0;
  cl->offset = 0;
  cl->maxVisible = maxVisible;
}

void RunChecklist(Checklist *cl)
{
  for (u32 i = 0; i < cl->numItems; i++) cl->done[i] = false;
  Run((View*)cl);
}
