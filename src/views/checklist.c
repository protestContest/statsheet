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

#define gutterWidth 22   // cursor sprite + check mark, before the label
#define windowPad   6
#define detailGap   10   // least space between a label and its source
#define maxWidth    220


static bool Scrolls(Checklist *cl) { return cl->numItems > cl->maxVisible; }

static i16 ItemsTop(Checklist *cl)
{
  i16 top = cl->asView.bounds.top + DialogTitleHeight() + windowPad;
  if (cl->info) top += LineHeight() + 2;
  return top;
}

static void PlaceCursor(Checklist *cl)
{
  i16 lh = LineHeight();
  i16 row = (i16)(cl->selected - cl->offset);
  i16 y = ItemsTop(cl) + row*lh + (lh - 8)/2 + 1;
  PlaceListCursor(cl->asView.bounds.left + windowPad, y);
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
// the next row still to do: unchecked and selectable
static u32 NextUndone(Checklist *cl, u32 from)
{
  for (u32 step = 1; step <= cl->numItems; step++) {
    u32 i = (from + step) % cl->numItems;
    if (!cl->done[i] && !cl->items[i].disabled) return i;
  }
  return from;
}



static void DrawScrollbar(Checklist *cl)
{
  if (!Scrolls(cl)) return;
  Rect *b = &cl->asView.bounds;
  Rect bar;
  SetRect(&bar, b->right - 3 - SCROLL_BAR_WIDTH, ItemsTop(cl),
      b->right - 3, b->bottom - windowPad);
  DrawListScrollbar(&bar, cl->numItems, cl->maxVisible, cl->offset);
}

static Rect ItemsArea(Checklist *cl)
{
  Rect *b = &cl->asView.bounds;
  i16 sb = Scrolls(cl) ? SCROLL_BAR_WIDTH + 2 : 0;
  Rect area;
  SetRect(&area, b->left + 3, ItemsTop(cl), b->right - 3 - sb,
      b->bottom - windowPad);
  return area;
}

// the live info line ("Choose N"), under the title, above the rows —
// repainted alone on a toggle (the count changes with every mark)
static void DrawInfoLine(Checklist *cl)
{
  if (!cl->info) return;
  FontInfo info;
  GetFontInfo(&info);
  i16 lh = LineHeight();
  Rect *b = &cl->asView.bounds;
  i16 top = ItemsTop(cl);
  Rect area = ItemsArea(cl);

  Rect ir;
  SetRect(&ir, b->left + 3, top - lh - 2, area.right, top - 2);
  if (!RectVisible(&ir)) return;
  SetBackground(WIN_BG);
  EraseRect(&ir);
  SetColor(BLACK);  // info is instruction, not secondary detail
  MoveTo(b->left + windowPad, top - lh - 2 + info.ascent);
  Print(cl->info);
}

// one row, erased and redrawn in place — a toggle's mark flip touches
// only its own row (no-op when scrolled out of view)

// a disabled row dims; a done row keeps its label black beside its check
// (its value, the detail, is gray like every detail)
static bool Dim(Checklist *cl, u32 i)
{
  return !cl->items[i].heading && cl->items[i].disabled;
}

static bool Checked(Checklist *cl, u32 i)
{
  return !cl->items[i].heading && cl->done[i];
}

static void DrawRow(Checklist *cl, u32 i)
{
  if (i < cl->offset || i >= cl->offset + cl->maxVisible) return;
  if (i >= cl->numItems) return;
  FontInfo info;
  GetFontInfo(&info);
  i16 lh = LineHeight();
  Rect area = ItemsArea(cl);
  i16 rowTop = ItemsTop(cl) + (i16)(i - cl->offset)*lh;

  Rect rowRect = { area.left, rowTop, area.right, (i16)(rowTop + lh) };
  if (!RectVisible(&rowRect)) return;
  SetBackground(WIN_BG);
  EraseRect(&rowRect);
  DrawListRow(cl->asView.bounds.left + windowPad + gutterWidth,
      area.right - 4, rowTop + info.ascent,
      cl->items[i].label, cl->items[i].detail, Dim(cl, i), Checked(cl, i));
}

static void DrawItems(Checklist *cl)
{
  FontInfo info;
  GetFontInfo(&info);
  i16 lh = LineHeight();
  Rect *b = &cl->asView.bounds;
  i16 top = ItemsTop(cl);

  Rect area = ItemsArea(cl);
  SetBackground(WIN_BG);
  EraseRect(&area);

  DrawInfoLine(cl);

  u32 last = Min(cl->offset + cl->maxVisible, cl->numItems);
  for (u32 i = cl->offset; i < last; i++) {
    i16 row = (i16)(i - cl->offset);
    i16 rowTop = top + row*lh;

    // a scroll step's clipped repaint renders only the exposed row
    Rect rowRect = { area.left, rowTop, area.right, (i16)(rowTop + lh) };
    if (!RectVisible(&rowRect)) continue;

    DrawListRow(b->left + windowPad + gutterWidth, area.right - 4,
        rowTop + info.ascent, cl->items[i].label, cl->items[i].detail,
        Dim(cl, i), Checked(cl, i));
  }
}

// blit-scroll to the current offset, repainting only the exposed strip
// (the menu's ScrollItems pattern)
static void ScrollItems(Checklist *cl, u32 oldOffset)
{
  if (cl->offset == oldOffset) return;
  Rect area = ItemsArea(cl);
  i16 delta = (i16)(((i32)cl->offset - (i32)oldOffset)*LineHeight());
  if (Abs(delta) >= area.bottom - area.top) {
    DrawItems(cl);
  } else {
    ScrollRect(&area, 0, (i16)(-delta));
    UpdateScreen();
  }
  DrawScrollbar(cl);
}

static void ChecklistDraw(View *view)
{
  Checklist *cl = (Checklist*)view;
  DrawWindow(&view->bounds);
  DrawDialogTitle(&view->bounds, cl->title);
  DrawItems(cl);
  DrawScrollbar(cl);
}

static bool ChecklistInput(View *view, u16 input)
{
  Checklist *cl = (Checklist*)view;

  if (KeyFired(BTN_UP)) {
    u32 old = cl->offset;
    if (cl->selected > 0) cl->selected--;
    else if (KeyPressed(BTN_UP)) cl->selected = cl->numItems - 1;
    EnsureVisible(cl);
    ScrollItems(cl, old);
    PlaceCursor(cl);
  }
  if (KeyFired(BTN_DOWN)) {
    u32 old = cl->offset;
    if (cl->selected < cl->numItems - 1) cl->selected++;
    else if (KeyPressed(BTN_DOWN)) cl->selected = 0;
    EnsureVisible(cl);
    ScrollItems(cl, old);
    PlaceCursor(cl);
  }
  // [Start] jumps to the last row: every checklist ends with Done
  if (KeyPressed(BTN_START) && cl->selected != cl->numItems - 1) {
    u32 old = cl->offset;
    cl->selected = cl->numItems - 1;
    EnsureVisible(cl);
    ScrollItems(cl, old);
    PlaceCursor(cl);
  }
  // [Left]/[Right] move by a full page of rows in a scrolling checklist
  if (Scrolls(cl)) {
    if (KeyFired(BTN_LEFT) && cl->selected > 0) {
      u32 old = cl->offset;
      cl->selected = cl->selected > cl->maxVisible
          ? cl->selected - cl->maxVisible : 0;
      EnsureVisible(cl);
      ScrollItems(cl, old);
      PlaceCursor(cl);
    }
    if (KeyFired(BTN_RIGHT) && cl->selected < cl->numItems - 1) {
      u32 old = cl->offset;
      cl->selected = Min(cl->selected + cl->maxVisible, cl->numItems - 1);
      EnsureVisible(cl);
      ScrollItems(cl, old);
      PlaceCursor(cl);
    }
  }
  if (KeyPressed(BTN_SELECT)) {
    // the covered pixels are the run stack's problem on pop; nothing of
    // ours changed, so no redraw here
    if (cl->onSelect) cl->onSelect(cl->selected);
    else ShowRowCard(cl->items, cl->numItems, cl->selected);
  }
  if (KeyPressed(BTN_A)) {
    if (cl->toggle) {
      if (cl->items[cl->selected].disabled) return false;
      // multi-select: flip the mark, then notify (run may veto by
      // flipping back — a full pick list refusing one more)
      u32 toggled = cl->selected;
      u32 old = cl->offset;
      cl->done[toggled] = !cl->done[toggled];
      if (cl->run) cl->run(toggled);
      if (cl->close) return true;
      EnsureVisible(cl);  // run may move the selection (jump to Done)
      // only the toggled row and the live count change; a selection jump
      // blit-scrolls like any cursor move — never the whole window
      ScrollItems(cl, old);
      DrawRow(cl, toggled);
      DrawInfoLine(cl);
      PlaceCursor(cl);
      return false;
    }
    if (cl->run) cl->run(cl->selected);
    if (cl->close) return true;  // a Done item dismissed us
    if (cl->manualAdvance) {
      // the run handler applied the cancel/advance rules: it set done[]
      // and moved selected onto the run row (which may have shifted as a
      // mid-sitting grant/revoke reshaped the list), and requested an
      // advance past a newly-checked row through `advance`
      if (cl->advance) cl->selected = NextUndone(cl, cl->selected);
    } else {
      cl->done[cl->selected] = true;
      cl->selected = NextUndone(cl, cl->selected);
    }
    EnsureVisible(cl);
    // one coalesced pass repaints everything the action dirtied — the
    // closed modal's hole, a grow's old footprint, and our new state
    InvalRect(&view->bounds);
    UpdateScreen();
    ShowListCursor();
    PlaceCursor(cl);
  }
  if (KeyPressed(BTN_B)) return true;
  return false;
}

static void ChecklistActivate(View *view, bool active)
{
  Checklist *cl = (Checklist*)view;
  if (!active) {
    HideListCursor();
    return;
  }
  EnsureVisible(cl);
  PlaceCursor(cl);
  ShowListCursor();
}

// the shared layout; reads cl->toggle and cl->info, which the Init
// wrappers set first (the gutter and height depend on them)
static void LayoutChecklist(Checklist *cl, char *title, MenuItem *items,
    bool *done, u32 numItems, void (*run)(u32 index))
{
  Assert(numItems > 0);
  i16 lh = LineHeight();

  // wide enough for the longest row — its label, the least gap, and its
  // source — clamped to maxWidth (drawing truncates labels to fit)
  i16 rowWidth = 0;
  for (u32 i = 0; i < numItems; i++) {
    i16 w = (i16)TextWidth(items[i].label);
    if (items[i].detail) w += detailGap + (i16)TextWidth(items[i].detail);
    rowWidth = Max(rowWidth, w);
  }
  i16 titleWidth = title ? (i16)TextWidth(title) : 0;

  u32 maxVisible = (SCREEN_H - DialogTitleHeight() - 2*windowPad - 8
      - (cl->info ? lh + 2 : 0)) / lh;
  if (maxVisible < 1) maxVisible = 1;
  u32 visible = Min(numItems, maxVisible);
  bool scrolls = numItems > maxVisible;

  i16 body = windowPad + gutterWidth + rowWidth + 4 + 3
      + (scrolls ? SCROLL_BAR_WIDTH + 2 : 0);
  // the info line (a toggle's "Choose N …") can be wider than any row
  i16 infoWidth = cl->info ? (i16)TextWidth(cl->info) + 2*windowPad : 0;
  i16 width = Min(maxWidth,
      Max(Max(Max(body, titleWidth + 2*windowPad), infoWidth), 120));
  i16 height = DialogTitleHeight() + visible*lh + 2*windowPad
      + (cl->info ? lh + 2 : 0);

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

void InitChecklist(Checklist *cl, char *title, MenuItem *items, bool *done,
    u32 numItems, void (*run)(u32 index))
{
  cl->close = false;
  cl->toggle = false;
  cl->manualAdvance = false;
  cl->advance = false;
  cl->info = nil;
  for (u32 i = 0; i < numItems; i++) done[i] = false;
  LayoutChecklist(cl, title, items, done, numItems, run);
}

// the multi-select shape: toggle mode + the live info line, set before
// layout so the gutter and height account for them. done[] is the
// caller's — pre-checked marks (a prepare list's current set) survive
void InitChecklistToggle(Checklist *cl, char *title, char *info,
    MenuItem *items, bool *done, u32 numItems, void (*run)(u32 index))
{
  cl->close = false;
  cl->toggle = true;
  cl->manualAdvance = false;
  cl->advance = false;
  cl->info = info;
  LayoutChecklist(cl, title, items, done, numItems, run);
}

/*
Swap in a grown item set mid-run — an item's action granted a feature
whose offers join the open list (action_menu.c). The layout is redone
(the shape may change), selection and handlers survive, and the old
window's footprint repaints through the run stack; the input path draws
the new window when the action returns.
*/
void ChecklistGrow(Checklist *cl, MenuItem *items, bool *done, u32 numItems)
{
  Rect old = cl->asView.bounds;
  u32 sel = cl->selected;
  void (*onSel)(u32 index) = cl->onSelect;
  LayoutChecklist(cl, cl->title, items, done, numItems, cl->run);
  cl->selected = sel;
  cl->onSelect = onSel;
  EnsureVisible(cl);
  // the old footprint repaints in the input path's coalesced update
  InvalRect(&old);
}

static Checklist *running = 0;

// a checklist item's handler asks the open checklist to finish — the
// built-in Done entry (action_menu.c)
void CloseRunningChecklist(void)
{
  if (running) running->close = true;
}

Checklist *RunningChecklist(void)
{
  return running;
}

void RunChecklist(Checklist *cl)
{
  Checklist *prev = running;
  running = cl;
  Run((View*)cl);
  running = prev;
}

/*
A generic multi-select: a toggle checklist over `num` labels with a cap.
`checked` (num+1 entries; the last is the Done row) carries the selection
in and out — the caller preseeds it and reads it back. The info line is a
static "Choose <cap> <noun>"; the check marks show progress, so it needn't
update. Toggling past the cap is vetoed.
*/
static bool *mcChecked;
static u32 mcNum, mcCap;

static void McToggled(u32 i)
{
  if (i == mcNum) { CloseRunningChecklist(); return; }  // the Done row
  u32 picked = 0;
  for (u32 j = 0; j < mcNum; j++) if (mcChecked[j]) picked++;
  if (mcChecked[i] && picked > mcCap) {
    mcChecked[i] = false;  // at the cap: veto the check
    return;
  }
  // the cap reached: jump the cursor to Done (the Choose-N idiom)
  if (picked >= mcCap) RunningChecklist()->selected = mcNum;
}

bool RunMultiChoose(char *title, char *noun, char **labels, u32 num,
    u32 cap, bool *checked, bool *disabled)
{
  MenuItem *items = NewMenuItems(num + 1);
  for (u32 i = 0; i < num; i++) {
    items[i].label = labels[i];
    items[i].handler = nil;
    items[i].detail = nil;
    items[i].disabled = disabled && disabled[i];
  }
  items[num].label = "Done";
  items[num].handler = nil;
  items[num].detail = nil;
  items[num].disabled = false;
  checked[num] = false;

  mcChecked = checked;
  mcNum = num;
  mcCap = cap;

  // the static info line: "Choose <cap> <noun>", built once
  static char info[40];
  char *end = info + sizeof info - 1;
  char *c = StrAppend(info, end, "Choose ");
  c = NumToString((i32)cap, c);  // at most 11 chars: fits after "Choose "
  c = StrAppend(c, end, " ");
  StrAppend(c, end, noun);

  Checklist cl;
  InitChecklistToggle(&cl, title, info, items, checked, num + 1, McToggled);
  RunChecklist(&cl);
  Free(items);
  // only the Done row sets close; [B] is a CANCEL — the caller must
  // discard checked[] (design.md "Leveling Up": cancel never commits)
  return cl.close;
}
