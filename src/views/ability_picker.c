#include "kit.h"
#include "sprite.h"
#include "stats.h"
#include "calc.h"
#include "card.h"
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
      *StrCat(msg, " points left - apply anyway?") = 0;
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

// the standard array ------------------------------------------------------

static char *abilities[] = {"STR", "DEX", "CON", "INT", "WIS", "CHA"};
// the scores creation writes: increases and the standard array go on the base
static char *bases[] = {"STRBase", "DEXBase", "CONBase", "INTBase", "WISBase", "CHABase"};

/*
Creation's ability step assigns the 2024 STANDARD ARRAY (design.md
"Character Creation"): each of the six values lands on exactly one
ability. A first visit PRE-SEEDS the class card's recommended spread
(the PHB's Standard Array by Class, its `abilities:` attribute) — no
class picked starts unassigned. Six ability rows plus a Done; [A] on a
row opens a menu of all six values (one another row holds is annotated
and stolen — the swap); Done is gated on every value assigned. The
background's +2/+1 does NOT run here — it is a Details setup row.
Nothing commits until Done; [B] cancels.
*/

static const i16 stdArray[6] = {15, 14, 13, 12, 10, 8};

typedef struct {
  View asView;
  i16 assigned[6];  // the value on each ability row, 0 = unassigned
  i16 sel;          // 0..5 rows, 6 = Done
  bool confirmed;
} ArrayPicker;

// a value is in the pool when no row holds it
static bool ArrPooled(ArrayPicker *a, i16 value)
{
  for (i16 i = 0; i < 6; i++) if (a->assigned[i] == value) return false;
  return true;
}

static i16 ArrRowsTop(View *v)
{
  return v->bounds.top + 3 + DialogTitleHeight() + windowPad/2;
}

static Rect ArrRowRect(View *v, i16 i)
{
  Rect *b = &v->bounds;
  i16 y = ArrRowsTop(v) + i*(LineHeight() + rowGap);
  if (i == 6) y += doneGap;
  Rect r = { (i16)(b->left + windowPad + gutter), y,
             (i16)(b->right - windowPad), (i16)(y + LineHeight()) };
  return r;
}

static void ArrPlaceCursor(ArrayPicker *a)
{
  Rect r = ArrRowRect(&a->asView, a->sel);
  PlaceListCursor(a->asView.bounds.left + windowPad, (r.top + r.bottom)/2 - 4);
}

static void ArrDrawRow(ArrayPicker *a, i16 i)
{
  FontInfo info;
  GetFontInfo(&info);
  Rect r = ArrRowRect(&a->asView, i);
  SetColor(BLACK);
  MoveTo(r.left, r.top + info.ascent);
  if (i == 6) { Print("Done"); return; }
  Print(abilities[i]);
  char val[6];
  if (a->assigned[i]) *NumToString(a->assigned[i], val) = 0;
  else { val[0] = '-'; val[1] = '-'; val[2] = 0; }
  MoveTo((i16)(r.right - TextWidth(val)), r.top + info.ascent);
  Print(val);
}

static void ArrDraw(View *view)
{
  ArrayPicker *a = (ArrayPicker*)view;
  DrawWindow(&view->bounds);
  DrawDialogTitle(&view->bounds, "Ability Scores");
  for (i16 i = 0; i <= 6; i++) ArrDrawRow(a, i);
}

// [A] on a row: the menu always offers all six values — a placed one is
// annotated with its ability, and choosing it moves it here (its old row
// reverts to unassigned); the row's own old value returns to the pool
static void ArrAssign(ArrayPicker *a, i16 row)
{
  MenuItem items[6];
  static char labels[6][16];  // "15 (STR)"
  for (i16 i = 0; i < 6; i++) {
    char *cur = NumToString(stdArray[i], labels[i]);
    for (i16 k = 0; k < 6; k++) {
      if (a->assigned[k] != stdArray[i]) continue;
      *cur++ = ' ';
      *cur++ = '(';
      for (char *s = abilities[k]; *s; s++) *cur++ = *s;
      *cur++ = ')';
    }
    *cur = 0;
    items[i].label = labels[i];
    items[i].handler = nil;
    items[i].detail = nil;
    items[i].disabled = false;
  }
  static char title[16];
  title[0] = 0;
  char *cur = StrCat(title, "Assign ");
  for (char *s = abilities[row]; *s; s++) *cur++ = *s;
  *cur = 0;
  Menu menu;
  InitMenuTitled(&menu, title, items, 6);
  i32 choice = RunMenu(&menu);
  if (choice < 0) return;
  i16 v = stdArray[choice];
  for (i16 k = 0; k < 6; k++) {
    if (k != row && a->assigned[k] == v) a->assigned[k] = 0;  // steal it
  }
  a->assigned[row] = v;
}

static bool ArrInput(View *view, u16 input)
{
  ArrayPicker *a = (ArrayPicker*)view;
  if (KeyFired(BTN_UP)) {
    a->sel = (i16)((a->sel + 6) % 7);
    ArrPlaceCursor(a);
  }
  if (KeyFired(BTN_DOWN)) {
    a->sel = (i16)((a->sel + 1) % 7);
    ArrPlaceCursor(a);
  }
  if (KeyPressed(BTN_A)) {
    if (a->sel == 6) {
      i16 pooled = 0;
      for (i16 i = 0; i < 6; i++) pooled += ArrPooled(a, stdArray[i]);
      if (pooled > 0) { Alert("Assign every value first"); return false; }
      a->confirmed = true;
      return true;
    }
    ArrAssign(a, a->sel);
    ArrDraw(view);
    ArrPlaceCursor(a);
    ShowListCursor();
  }
  if (KeyPressed(BTN_B)) return true;  // cancel: nothing committed
  return false;
}

static void ArrActivate(View *view, bool active)
{
  ArrayPicker *a = (ArrayPicker*)view;
  if (!active) { HideListCursor(); return; }
  ArrPlaceCursor(a);
  ShowListCursor();
}

// creation's standard-array assignment; on Done commits the six scores.
// `resume` (the rail's row already completed) reconstructs the committed
// assignment from the stats (never a first visit's dev-seeded values,
// which would present a pre-made spread); a first visit seeds the class
// card's recommended spread instead
bool RunAbilityPicker(bool resume)
{
  ArrayPicker a = {0};
  bool taken[6] = {0};
  if (resume) {
    for (i16 i = 0; i < 6; i++) {
      i16 v = (i16)StatEffective(GetStat(abilities[i]));
      for (i16 j = 0; j < 6; j++) {
        if (!taken[j] && stdArray[j] == v) { a.assigned[i] = v; taken[j] = true; break; }
      }
    }
  } else {
    // pre-seed the class's recommended spread (the PHB's Standard Array
    // by Class, the class card's abilities: attribute, STR..CHA order);
    // no class picked — the rail navigates freely — starts unassigned
    Card *klass = FindCard('F', (u32)StatValue("Class"));
    char *code = klass ? CardCode(klass, HashStr("abilities")) : nil;
    if (code) {
      CalcState st;
      InitCalcState(&st);
      st.pc = (u8*)code;
      Eval(&st);
      Assert(st.auxTop == 0);
      if (st.top == 1 && st.stack[0]) {
        i32 *list = GetList(&st, (u32)st.stack[0]);
        for (i16 i = 0; i < 6 && i < (i16)VecCount(list); i++) {
          a.assigned[i] = (i16)list[i];
        }
      }
      st.top = 0;
      FreeContext(&st);
    }
  }

  i16 w = 120;
  i16 h = (i16)(3 + DialogTitleHeight() + windowPad/2
      + 7*(LineHeight() + rowGap) + doneGap + windowPad);
  Rect bounds;
  SetRect(&bounds, (i16)((SCREEN_W - w)/2), (i16)((SCREEN_H - h)/2),
      (i16)((SCREEN_W - w)/2 + w), (i16)((SCREEN_H - h)/2 + h));
  InitView(&a.asView, &bounds, ArrDraw, ArrInput, ArrActivate, nil);
  Run(&a.asView);

  if (a.confirmed) {
    for (i16 i = 0; i < 6; i++) UpdateStat(GetStat(bases[i]), a.assigned[i]);
  }
  return a.confirmed;
}

// ability bumps -----------------------------------------------------------

static i16 BumpCost(i16 row, i16 value)
{
  return value - pp->lo[row];
}

/*
<abilities> <prechecked> <total> <max> ^AbilityBumps: the PURE picker
distributing `total` points of ability increases across the listed
abilities, at most `max` onto any one (a background's improvement is
`3 2`: exactly the 2024 +2/+1 or +1/+1/+1 shapes). abilities holds stat
names ("CON"); prechecked (a list id, 0 = none) is the currently applied
distribution — a parallel list of amounts (0 for none) — so rows run from
the un-bumped base (the effective score minus its current bump) and the
20 cap is honored. Returns the NEW distribution as a parallel list, or 0
on cancel. NO stats changed — the action applies (^RevertBumps old,
^ApplyBumps new). Done confirms first when points are unspent; [B]
cancels.
*/
void TrapAbilityBumps(CalcState *state)
{
  Assert(state->top >= 4);
  i16 maxPer = (i16)state->stack[--state->top];
  i16 total = (i16)state->stack[--state->top];
  u32 preId = (u32)state->stack[--state->top];
  // borrowed, not claimed: the bump action reuses its choices input (as
  // prechecked here, then for the revert) — the context frees the lists
  i32 *list = GetList(state, (u32)state->stack[--state->top]);
  i32 *prechecked = preId ? GetList(state, preId) : 0;  // 0 = none
  i16 count = (i16)VecCount(list);
  Assert(count >= 1 && count <= MAX_ROWS);

  PointPicker p = {0};
  Stat *stats[MAX_ROWS];
  p.title = "Ability Scores";
  p.count = count;
  p.budget = total;
  p.cost = BumpCost;
  p.confirmUnspent = true;
  for (i16 i = 0; i < count; i++) {
    u32 hash = (u32)list[i];
    stats[i] = GetStatByID(hash);
    i16 cur = (i16)StatEffective(stats[i]);
    i16 prev = i < (i16)VecCount(prechecked) ? (i16)prechecked[i] : 0;
    i16 base = (i16)(cur - prev);  // the un-bumped score
    p.labels[i] = GetString(hash);
    p.lo[i] = base;
    p.hi[i] = (i16)Min(20, base + maxPer);
    p.value[i] = cur;
  }

  RunPointPicker(&p);

  i32 *picks = 0;
  if (p.confirmed) {
    VecMakeRoom(picks, 1);  // the committed distribution, a parallel list
    for (i16 i = 0; i < count; i++) {
      VecPush(picks, (i32)(p.value[i] - p.lo[i]));
    }
  }
  state->stack[state->top++] = picks ? (i32)AddList(state, picks) : 0;
}

// <abilities> <amounts> ^ApplyBumps: apply a distribution — each ability
// += its amount, capped at 20. The choice-sheet action's forward half.
void TrapApplyBumps(CalcState *state)
{
  Assert(state->top >= 2);
  i32 *amounts = GetList(state, (u32)state->stack[--state->top]);
  i32 *list = GetList(state, (u32)state->stack[--state->top]);
  for (u32 i = 0; i < VecCount(list); i++) {
    i32 amount = i < VecCount(amounts) ? amounts[i] : 0;
    if (!amount) continue;
    Stat *stat = GetStatByID((u32)list[i]);
    UpdateStat(stat, Min(20, stat->value + stat->adj + amount));
  }
}

// <abilities> <amounts> ^RevertBumps: reverse a distribution — each
// ability -= its amount (the re-choose unwind and onremove's)
void TrapRevertBumps(CalcState *state)
{
  Assert(state->top >= 2);
  i32 *amounts = GetList(state, (u32)state->stack[--state->top]);
  i32 *list = GetList(state, (u32)state->stack[--state->top]);
  for (u32 i = 0; i < VecCount(list); i++) {
    i32 amount = i < VecCount(amounts) ? amounts[i] : 0;
    if (!amount) continue;
    Stat *stat = GetStatByID((u32)list[i]);
    UpdateStat(stat, stat->value + stat->adj - amount);
  }
}
