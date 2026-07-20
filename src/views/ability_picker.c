#include "kit.h"
#include "sprite.h"
#include "stats.h"
#include "hooks.h"
#include "feature.h"
#include "ui.h"
#include "views.h"

/*
The point picker: ONE dialog shape for spending points across ability
rows — character creation's point-buy ("Choose Base Stats") and a
background's improvement ("Ability Bumps") are the same view with
different rows, budget, and cost model (design.md "UI Architecture").

A titled dialog: the points remaining on top, HOT rows of standard number
views ([Left]/[Right] adjust the selected row directly — no activation
step — clamped to the row's range and to what the budget affords), and a
spaced **Done** row committing. [Up]/[Down] move (the shared cursor
sprite; the edit arrows ride the selected row); [B] cancels with nothing
applied. Rows always display the resulting score; nothing commits to the
stats until Done.
*/

#define windowPad  8
#define gutter     12
#define rowGap     2
#define doneGap    6

#define MAX_ROWS 6

typedef struct {
  View asView;
  char *title;
  EditNumView nums[MAX_ROWS];
  char *labels[MAX_ROWS];
  i16 value[MAX_ROWS];
  i16 lo[MAX_ROWS], hi[MAX_ROWS];  // per-row range
  i16 count;    // rows; Done sits at index count
  i16 budget;
  i16 (*cost)(i16 row, i16 value);  // points a row's value holds
  bool confirmUnspent;  // Done with points left interposes a confirm
  i16 sel;
  bool confirmed;
} PointPicker;

static PointPicker *pp;  // the running instance, for the num callbacks

static i16 Spent(PointPicker *p)
{
  i16 spent = 0;
  for (i16 i = 0; i < p->count; i++) spent += p->cost(i, p->value[i]);
  return spent;
}

// layout: title bar, the points line, the rows, a gap, Done
static i16 PointsTop(PointPicker *p)
{
  return p->asView.bounds.top + 3 + DialogTitleHeight() + windowPad/2;
}

static i16 RowsTop(PointPicker *p)
{
  return PointsTop(p) + LineHeight() + rowGap + 2;
}

static Rect RowRect(PointPicker *p, i16 i)
{
  Rect *b = &p->asView.bounds;
  i16 y = RowsTop(p) + i*(LineHeight() + rowGap);
  if (i == p->count) y += doneGap;
  Rect r = { (i16)(b->left + windowPad + gutter), y,
             (i16)(b->right - windowPad), (i16)(y + LineHeight()) };
  return r;
}

static void PlaceCursor(PointPicker *p)
{
  Rect r = RowRect(p, p->sel);
  PlaceListCursor(p->asView.bounds.left + windowPad,
      (r.top + r.bottom)/2 - 4);
  ShowNumArrows(&p->nums[p->sel == p->count ? 0 : p->sel], p->sel != p->count);
}

static void DrawPoints(PointPicker *p)
{
  FontInfo info;
  GetFontInfo(&info);
  Rect *b = &p->asView.bounds;
  Rect r = { (i16)(b->left + windowPad), PointsTop(p),
             (i16)(b->right - windowPad), (i16)(PointsTop(p) + LineHeight()) };
  FillRect(&r, WIN_BG);
  char line[24] = "Points: ";
  *NumToString(p->budget - Spent(p), line + 8) = 0;
  SetColor(BLACK);
  MoveTo(r.left, r.top + info.ascent);
  Print(line);
}

static void DrawRow(PointPicker *p, i16 i)
{
  FontInfo info;
  GetFontInfo(&info);
  Rect r = RowRect(p, i);
  SetColor(BLACK);
  MoveTo(r.left, r.top + info.ascent);
  if (i == p->count) {
    Print("Done");
  } else {
    Print(p->labels[i]);
    DrawView((View*)&p->nums[i]);
  }
}

static void DrawPicker(View *view)
{
  PointPicker *p = (PointPicker*)view;
  DrawWindow(&view->bounds);
  DrawDialogTitle(&view->bounds, p->title);
  DrawPoints(p);
  for (i16 i = 0; i <= p->count; i++) DrawRow(p, i);
}

static i16 NumIndex(View *view)
{
  return (i16)((EditNumView*)view - pp->nums);
}

static i32 NumGet(View *view)
{
  return pp->value[NumIndex(view)];
}

static void NumSet(View *view, i32 value)
{
  i16 i = NumIndex(view);
  i16 v = (i16)Min(pp->hi[i], Max(pp->lo[i], value));
  i16 others = Spent(pp) - pp->cost(i, pp->value[i]);
  while (v > pp->lo[i] && others + pp->cost(i, v) > pp->budget) v--;
  pp->value[i] = v;
}

// the hot adjust: no activation step, arrows work on the selected row
static void Adjust(PointPicker *p, i16 delta)
{
  if (p->sel == p->count) return;
  NumSet((View*)&p->nums[p->sel], p->value[p->sel] + delta);
  DrawRow(p, p->sel);
  DrawPoints(p);
}

static bool PickerInput(View *view, u16 input)
{
  PointPicker *p = (PointPicker*)view;

  if (KeyFired(BTN_UP)) {
    p->sel = (i16)((p->sel + p->count) % (p->count + 1));
    PlaceCursor(p);
  }
  if (KeyFired(BTN_DOWN)) {
    p->sel = (i16)((p->sel + 1) % (p->count + 1));
    PlaceCursor(p);
  }
  if (KeyFired(BTN_RIGHT)) Adjust(p, 1);
  if (KeyFired(BTN_LEFT))  Adjust(p, -1);
  if (KeyPressed(BTN_A) && p->sel == p->count) {
    i16 left = p->budget - Spent(p);
    if (p->confirmUnspent && left > 0) {
      char msg[40];
      char *cur = NumToString(left, msg);
      *cur = 0;
      StrCat(msg, " points left - apply anyway?");
      // declined: the stack repaints the confirm's hole on pop, and
      // reactivation re-places the cursor — nothing of ours changed
      if (!RunConfirm(msg, "Apply", "Back")) return false;
    }
    p->confirmed = true;
    return true;
  }
  if (KeyPressed(BTN_B)) return true;  // cancel: nothing applied
  return false;
}

static void PickerActivate(View *view, bool active)
{
  PointPicker *p = (PointPicker*)view;
  if (!active) {
    HideListCursor();
    ShowNumArrows(&p->nums[0], false);
    return;
  }
  PlaceCursor(p);
  ShowListCursor();
}

// lays out and runs the configured picker; p->confirmed reports Done
static void RunPointPicker(PointPicker *p)
{
  pp = p;
  i16 w = Max(110, (i16)(TextWidth(p->title) + 4*windowPad));
  i16 h = (i16)(3 + DialogTitleHeight() + windowPad/2 + LineHeight() + rowGap + 2
      + (p->count + 1)*(LineHeight() + rowGap) + doneGap + windowPad);
  Rect bounds;
  SetRect(&bounds, (i16)((SCREEN_W - w)/2), (i16)((SCREEN_H - h)/2),
      (i16)((SCREEN_W - w)/2 + w), (i16)((SCREEN_H - h)/2 + h));
  InitView(&p->asView, &bounds, DrawPicker, PickerInput, PickerActivate, nil);

  for (i16 i = 0; i < p->count; i++) {
    Rect r = RowRect(p, i);
    Rect nr = { (i16)(r.right - 40), r.top, (i16)(r.right - 14), r.bottom };
    InitEditNumView(&p->nums[i], &nr);
    p->nums[i].getDisplayValue = NumGet;
    p->nums[i].getEditValue = NumGet;
    p->nums[i].setValue = NumSet;
  }

  Run(&p->asView);
  pp = nil;
}

// point-buy ---------------------------------------------------------------

#define buyBudget 27

static char *abilities[] = {"STR", "DEX", "CON", "INT", "WIS", "CHA"};

// total point cost of a score (2024 point buy: 8 costs 0 ... 15 costs 9)
static const i16 scoreCost[] = {0, 1, 2, 3, 4, 5, 7, 9};  // [score - 8]

static i16 BuyCost(i16 row, i16 value)
{
  return scoreCost[value - 8];
}

// creation's point-buy; on Done, commits the six scores and returns true
bool RunAbilityPicker(void)
{
  PointPicker p = {0};
  p.title = "Choose Base Stats";
  p.count = 6;
  p.budget = buyBudget;
  p.cost = BuyCost;
  // resume from the committed scores — creation stepping back into this
  // dialog (the EFFECTIVE values: stat edits land in the adjustment);
  // scores that don't fit the budget — the boot seeds — start over at 8s
  for (i16 i = 0; i < 6; i++) {
    p.labels[i] = abilities[i];
    p.lo[i] = 8;
    p.hi[i] = 15;
    p.value[i] = (i16)Min(15, Max(8, StatValue(abilities[i])));
  }
  if (Spent(&p) > buyBudget) {
    for (i16 i = 0; i < 6; i++) p.value[i] = 8;
  }

  RunPointPicker(&p);

  if (p.confirmed) {
    for (i16 i = 0; i < 6; i++) {
      UpdateStat(GetStat(abilities[i]), p.value[i]);
    }
  }
  return p.confirmed;
}

// ability bumps -----------------------------------------------------------

static i16 BumpCost(i16 row, i16 value)
{
  return value - pp->lo[row];
}

/*
<abilities> <slots> <total> <max> ^AbilityBumps: the same picker
distributing `total` points of ability increases across the listed
abilities, at most `max` onto any one (a background's improvement is
`3 2`: exactly the 2024 +2/+1 or +1/+1/+1 shapes). The abilities list
holds stat names ("CON"); the parallel slots list names state slots
REMEMBERING each applied bump, so re-running edits the earlier
distribution (rows run from the un-bumped base) and `^RevertBumps` can
reverse it. Done commits the difference — confirming first when points
are unspent — and pushes the row value: 1 with any bump applied, else
0; [B] changes nothing.
*/
void TrapAbilityBumps(CalcState *state)
{
  Assert(state->top >= 4);
  i16 maxPer = (i16)state->stack[--state->top];
  i16 total = (i16)state->stack[--state->top];
  i32 *slots = ClaimList(state, (u32)state->stack[--state->top]);
  i32 *list = ClaimList(state, (u32)state->stack[--state->top]);
  i16 count = (i16)VecCount(list);
  Assert(count >= 1 && count <= MAX_ROWS);
  Assert((i16)VecCount(slots) == count);
  void *entity = CurrentEntity();

  PointPicker p = {0};
  Stat *stats[MAX_ROWS];
  i32 *bump[MAX_ROWS];
  p.title = "Ability Scores";
  p.count = count;
  p.budget = total;
  p.cost = BumpCost;
  p.confirmUnspent = true;
  for (i16 i = 0; i < count; i++) {
    u32 hash = (u32)list[i];
    stats[i] = GetStatByID(hash);
    bump[i] = FeatureStateSlot(entity, (u32)slots[i]);
    Assert(bump[i]);
    p.labels[i] = GetString(hash);
    i16 cur = (i16)StatEffective(stats[i]);
    i16 base = (i16)(cur - *bump[i]);  // the un-bumped score
    p.lo[i] = base;
    p.hi[i] = (i16)Min(20, base + maxPer);
    p.value[i] = cur;
  }
  FreeVec(list);
  FreeVec(slots);

  RunPointPicker(&p);

  i32 any = 0;
  for (i16 i = 0; i < count; i++) {
    if (*bump[i]) any = 1;
  }
  if (p.confirmed) {
    any = 0;
    for (i16 i = 0; i < count; i++) {
      i16 newBump = (i16)(p.value[i] - p.lo[i]);
      if (newBump != *bump[i]) UpdateStat(stats[i], p.value[i]);
      *bump[i] = newBump;
      if (newBump) any = 1;
    }
  }
  state->stack[state->top++] = any;
}

// <abilities> <slots> ^RevertBumps: reverse and clear a remembered
// distribution — a background's onremove undoing its Ability Scores
void TrapRevertBumps(CalcState *state)
{
  Assert(state->top >= 2);
  i32 *slots = ClaimList(state, (u32)state->stack[--state->top]);
  i32 *list = ClaimList(state, (u32)state->stack[--state->top]);
  void *entity = CurrentEntity();
  for (u32 i = 0; i < VecCount(list); i++) {
    i32 *bump = FeatureStateSlot(entity, (u32)slots[i]);
    Assert(bump);
    if (!*bump) continue;
    Stat *stat = GetStatByID((u32)list[i]);
    UpdateStat(stat, stat->value + stat->adj - *bump);
    *bump = 0;
  }
  FreeVec(list);
  FreeVec(slots);
}
