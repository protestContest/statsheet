#include "kit.h"
#include "sprite.h"
#include "ui.h"
#include "views.h"
#include "spells.h"

/*
The slot-recovery dialog: a budget spent recovering expended slots (Arcane
Recovery, Expert Divination). Each row is a slot level drawn exactly like
the features page's charges element — every slot as a square, spent ones
filled from the left. [Up]/[Down] select a row; [Left] recovers a slot (a
fill clears) while the row's cost fits the remaining budget; [Right] undoes
one, refunding the budget. Used never rises above where it started: the
dialog only restores. [A] confirms, [B] cancels. A footer shows the
remaining budget live.

The ^PickSlots trap runs it over the slot levels 1..maxLevel with slots
spent, each costing its level, and pushes the slots recovered per level plus
a confirmed flag; the caller applies them with ^RestoreSlots.
*/

#define cursorTile 512
#define windowPad  6
#define gutter     12
#define labelGap   8
#define maxRows    9

typedef struct {
  u32 label;   // string hash
  i16 total, used, initUsed, cost;
} SlotRow;

typedef struct {
  View asView;
  SlotRow rows[maxRows];
  i16 numRows;
  i16 budget;   // remaining
  i16 sel;
  i16 labelW;
  char *info;   // provenance line, for unprompted appearances; may be nil
  bool confirmed;
} SlotDialog;

static SpriteDef cursorDef = { SpriteSize8x8, 0, 0, 1, {cursorTile} };
static u32 cursor;
static bool cursorMade = false;

// the rows start below the info line, when there is one
static i16 RowsTop(SlotDialog *d)
{
  return d->asView.bounds.top + windowPad
      + (d->info ? LineHeight() + 2 : 0);
}

static void PlaceRowCursor(SlotDialog *d)
{
  i16 lh = LineHeight();
  i16 y = RowsTop(d) + d->sel*lh + (lh - 8)/2 + 1;
  PlaceSprite(cursor, d->asView.bounds.left + windowPad, y);
}

static void DrawRow(SlotDialog *d, i16 i)
{
  SlotRow *row = &d->rows[i];
  Rect *b = &d->asView.bounds;
  FontInfo info;
  GetFontInfo(&info);
  i16 lh = LineHeight();
  i16 y = RowsTop(d) + i*lh;
  i16 left = b->left + windowPad + gutter;

  Rect area;
  SetRect(&area, left, y, b->right - windowPad, y + lh);
  SetBackground(WIN_BG);
  EraseRect(&area);

  SetColor(BLACK);
  MoveTo(left, y + info.ascent);
  Print(GetString(row->label));
  DrawCharges(left + d->labelW + labelGap, y + (lh - ChargeCellSize())/2,
      row->total, row->used);
}

static void DrawFooter(SlotDialog *d)
{
  Rect *b = &d->asView.bounds;
  FontInfo info;
  GetFontInfo(&info);
  i16 y = RowsTop(d) + d->numRows*LineHeight() + 2;
  i16 left = b->left + windowPad + gutter;

  Rect area;
  SetRect(&area, left, y, b->right - windowPad, y + LineHeight());
  SetBackground(WIN_BG);
  EraseRect(&area);

  char num[8];
  *NumToString(d->budget, num) = 0;
  SetColor(BLACK);
  MoveTo(left, y + info.ascent);
  Print("Recover: ");
  Print(num);
}

static void SlotDialogDraw(View *view)
{
  SlotDialog *d = (SlotDialog*)view;
  DrawWindow(&view->bounds);
  if (d->info) {
    FontInfo fontInfo;
    GetFontInfo(&fontInfo);
    SetColor(BLACK);
    MoveTo(view->bounds.left + windowPad + gutter,
        view->bounds.top + windowPad + fontInfo.ascent);
    Print(d->info);
  }
  for (i16 i = 0; i < d->numRows; i++) DrawRow(d, i);
  DrawFooter(d);
}

static bool SlotDialogInput(View *view, u16 input)
{
  SlotDialog *d = (SlotDialog*)view;
  SlotRow *row = &d->rows[d->sel];

  if (KeyFired(BTN_UP) && d->sel > 0) {
    d->sel--;
    PlaceRowCursor(d);
  }
  if (KeyFired(BTN_DOWN) && d->sel < d->numRows - 1) {
    d->sel++;
    PlaceRowCursor(d);
  }
  if (KeyFired(BTN_LEFT)) {  // recover one: the rightmost fill clears
    if (row->used > 0 && row->cost <= d->budget) {
      row->used--;
      d->budget -= row->cost;
      DrawRow(d, d->sel);
      DrawFooter(d);
    }
  }
  if (KeyFired(BTN_RIGHT)) {  // undo one, refunding the budget
    if (row->used < row->initUsed) {
      row->used++;
      d->budget += row->cost;
      DrawRow(d, d->sel);
      DrawFooter(d);
    }
  }
  if (KeyPressed(BTN_A)) {
    d->confirmed = true;
    return true;
  }
  if (KeyPressed(BTN_B)) return true;
  return false;
}

static void SlotDialogActivate(View *view, bool active)
{
  SlotDialog *d = (SlotDialog*)view;

  if (!active) {
    if (cursorMade) HideSprite(cursor);
    return;
  }
  if (!cursorMade) {
    cursor = NewSprite(&cursorDef);
    cursorMade = true;
  }
  PlaceRowCursor(d);
  ShowSprite(cursor);
}

static void RunSlotDialog(SlotDialog *d)
{
  i16 lh = LineHeight();
  i16 cellsW = 0;
  d->labelW = 0;
  for (i16 i = 0; i < d->numRows; i++) {
    d->labelW = Max(d->labelW, (i16)TextWidth(GetString(d->rows[i].label)));
    cellsW = Max(cellsW, ChargesWidth(d->rows[i].total));
  }
  i16 footerW = (i16)TextWidth("Recover: 88");
  i16 infoW = d->info ? (i16)TextWidth(d->info) : 0;

  i16 width = 2*windowPad + gutter
      + Max(Max((i16)(d->labelW + labelGap + cellsW), footerW), infoW);
  i16 height = 2*windowPad + (d->numRows + 1)*lh + 2
      + (d->info ? lh + 2 : 0);

  Rect bounds;
  bounds.left = SCREEN_W/2 - width/2;
  bounds.top = SCREEN_H/2 - height/2;
  bounds.right = bounds.left + width;
  bounds.bottom = bounds.top + height;

  InitView(&d->asView, &bounds, SlotDialogDraw, SlotDialogInput,
      SlotDialogActivate, nil);
  d->sel = 0;
  d->confirmed = false;
  Run(&d->asView);
}

// maxLevel budget info ^PickSlots -- counts confirmed: the dialog over the
// slot levels 1..maxLevel with slots spent, each costing its level; counts
// has one entry per level (the slots recovered there). It changes nothing.
// info is plain text (0 for none), shown at the top.
void TrapPickSlots(CalcState *state)
{
  Assert(state->top >= 3);
  u32 infoHash = (u32)state->stack[--state->top];
  char *infoStr = infoHash ? GetString(infoHash) : nil;
  i16 budget = (i16)state->stack[--state->top];
  i32 maxLevel = state->stack[--state->top];
  maxLevel = Max(0, Min(9, maxLevel));
  static char *labels[9] = {
    "Level 1", "Level 2", "Level 3", "Level 4", "Level 5",
    "Level 6", "Level 7", "Level 8", "Level 9",
  };

  SlotDialog d;
  i16 map[maxRows];  // dialog row -> level - 1
  d.numRows = 0;
  d.budget = budget;
  d.info = infoStr;
  for (i32 level = 1; level <= maxLevel; level++) {
    i16 total = (i16)SlotsTotal((i16)level), used = (i16)SlotsUsed((i16)level);
    if (total <= 0 || used <= 0) continue;
    SlotRow *row = &d.rows[d.numRows];
    row->label = HashStr(labels[level - 1]);
    row->total = total;
    row->used = row->initUsed = (i16)Min(used, total);
    row->cost = (i16)level;
    map[d.numRows++] = (i16)(level - 1);
  }

  bool confirmed = false;
  if (d.numRows > 0) {
    RunSlotDialog(&d);
    confirmed = d.confirmed;
  } else {
    Alert("No spell slots to recover");
  }

  i32 *counts = 0;
  VecMakeRoom(counts, 1);  // allocate even when empty (see calc list table)
  for (i32 i = 0; i < maxLevel; i++) VecPush(counts, 0);
  for (i16 j = 0; j < d.numRows; j++) {
    counts[map[j]] = d.rows[j].initUsed - d.rows[j].used;
  }

  state->stack[state->top++] = AddList(state, counts);
  state->stack[state->top++] = confirmed ? 1 : 0;
}
