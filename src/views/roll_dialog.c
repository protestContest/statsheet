#include "kit.h"
#include "sprite.h"
#include "ui.h"
#include "views.h"
#include "hooks.h"

#define maxDice     40
#define maxResults  (2*MAX_DICE_GROUPS*maxDice + 1)
#define maxOffers   3

#define cursorTile  512
#define arrowTile   513  // down arrow; the up arrow is the same tile V-flipped
#define dieBaseTile 576  // first OBJ tile past the resident static sheet
#define dieFrames   4
#define dieTiles    64   // 64x64 object = 8x8 tiles per frame
#define animTicks   60   // roll animation duration in ticks

#define dieSize     48   // die art is 48x48 within the 64x64 object
#define winWidth    200

#define colCount    0
#define colDie      1
#define colMod      2

#define fieldPitch  (LineHeight() + 14)
#define checkPitch  (LineHeight() + 6)
#define labelGap    5   // between a checkbox and its label

static const i16 dieTypes[] = {4, 6, 8, 10, 12, 20, 100};
static const char *dieRes[] = {
  "d4.gif", "d6.gif", "d8.gif", "d10.gif", "d12.gif", "d20.gif", "d10.gif",
};

/*
One dialog serves every roll; the type bits select its options. Selection
moves through the group fields, the option checkboxes, the results row (once
rolled), and the buttons. The results are a snapshot of the spec as rolled;
editing the spec afterward doesn't disturb them until the next roll.

The dialog is also the roll flow from design.md: the preroll hook fires
before it opens and the postroll hook when the dice land; offered actions
appear as buttons beside the default one. Choosing an offer runs the action
over the open dialog, so dialogs the action shows (a die picker) stack above
it. An action that cancels just returns, leaving the dialog intact; one that
proceeds calls ^DismissModal and starts the next flow with ^Reroll.
*/

typedef struct {
  u8 *action;  // a quote in the callback's code
  u32 label;   // string hash for the button
} HookOffer;

typedef struct {
  View asView;
  char *title;
  u32 type;
  DiceGroup groups[MAX_DICE_GROUPS];
  i16 numGroups;
  i16 sel;
  bool editing;    // the selected field is being edited
  i16 editSaved;   // field value on entering edit, for cancel
  bool pressed;    // a button is held down
  bool animating;
  u32 animEnd;
  // the roll, snapshotted when the dice land
  bool rolled;
  i32 results[maxResults];
  i16 numResults;
  i16 keptSlot;    // boxed result slot for a two-die test, -1 otherwise
  i32 total;
  i16 nat;
  // the flow
  HookOffer preOffers[maxOffers];
  HookOffer postOffers[maxOffers];
  i16 numPreOffers, numPostOffers;
  bool autoRoll;    // a ^Reroll entry: roll immediately on activation
  // layout, computed per visit
  i16 rowsTop, checksTop, dieY, natTop, resultsTop, buttonTop, colCenter;
  i16 dieLoaded;   // die index currently in the sprite, -1 if none
} RollDialog;

static RollDialog dialog;
static bool inited = false;
static bool seeded = false;

static SpriteDef cursorDef = { SpriteSize8x8, 0, 0, 1, {cursorTile} };
static SpriteDef arrowDef = { SpriteSize8x8, 0, 0, 1, {arrowTile} };
static SpriteDef dieDef = {
  SpriteSize64x64, 1, 5, dieFrames,
  {dieBaseTile, dieBaseTile + dieTiles, dieBaseTile + 2*dieTiles, dieBaseTile + 3*dieTiles},
};

static u32 cursor;
static u32 upArrow;
static u32 downArrow;
static u32 dieSprite;
static bool spritesMade = false;

static bool IsTest(RollDialog *d) { return (d->type & ROLL_D20TEST) != 0; }
static i16 NumFields(RollDialog *d) { return d->numGroups*3; }
static i16 NumChecks(RollDialog *d) { return IsTest(d) ? 2 : 1; }

/*
Buttons: hook offers, then the default button. The default is "Roll" before
rolling; after, "OK" (dismiss) for typed rolls, or "Reroll" for a generic
roll, which can be rolled again freely.
*/
static HookOffer *CurOffers(RollDialog *d)
{
  return d->rolled ? d->postOffers : d->preOffers;
}

static i16 CurNumOffers(RollDialog *d)
{
  return d->rolled ? d->numPostOffers : d->numPreOffers;
}

static i16 NumButtons(RollDialog *d) { return CurNumOffers(d) + 1; }

static char *DefaultLabel(RollDialog *d)
{
  if (!d->rolled) return "Roll";
  return d->type == 0 ? "Reroll" : "OK";
}

static char *ButtonLabel(RollDialog *d, i16 button)
{
  if (button < CurNumOffers(d)) return GetString(CurOffers(d)[button].label);
  return DefaultLabel(d);
}

static bool ButtonRolls(RollDialog *d) { return !d->rolled || d->type == 0; }

// selection indices, in navigation order
static i16 SelChecks(RollDialog *d) { return NumFields(d); }
static i16 SelResults(RollDialog *d) { return NumFields(d) + NumChecks(d); }
static i16 SelButtons(RollDialog *d) { return SelResults(d) + (d->rolled ? 1 : 0); }
static bool OnChecks(RollDialog *d) { return d->sel >= SelChecks(d) && d->sel < SelResults(d); }
static bool OnResults(RollDialog *d) { return d->rolled && d->sel == SelResults(d); }
static bool OnButtons(RollDialog *d) { return d->sel >= SelButtons(d); }

static void PlaceCursor(RollDialog *d);

/* Roll shape: a test with exactly one advantage bit set rolls two test dice
(when the first group is still 1d20); crit doubles every pool group's dice. */

static u32 CheckBit(RollDialog *d, i16 check)
{
  if (!IsTest(d)) return ROLL_CRIT;
  return check == 0 ? ROLL_ADV : ROLL_DISADV;
}

static bool TwoTestDice(RollDialog *d)
{
  u32 mode = d->type & (ROLL_ADV | ROLL_DISADV);
  return IsTest(d) && (mode == ROLL_ADV || mode == ROLL_DISADV)
      && d->groups[0].count == 1 && dieTypes[d->groups[0].dieIndex] == 20;
}

static i16 CritMul(RollDialog *d)
{
  return (!IsTest(d) && (d->type & ROLL_CRIT)) ? 2 : 1;
}

// layout ----------------------------------------------------------------

static i16 RowWidth(void)
{
  return (i16)TextWidth("00") + 6 + 12 + (i16)TextWidth("d100") + 6 + 12
       + (i16)TextWidth("+00") + 6;
}

static i16 CheckSize(void) { return LineHeight() - 2; }

static i16 RowsLeft(RollDialog *d)
{
  return d->asView.bounds.right - 12 - RowWidth();
}

static void FieldRect(RollDialog *d, i16 field, Rect *out)
{
  Rect *b = &d->asView.bounds;
  i16 group = field / 3;
  i16 col = field % 3;
  i16 top = d->rowsTop + group*fieldPitch;
  i16 h = LineHeight() + 4;

  i16 countW = (i16)TextWidth("00") + 6;
  i16 dieW = (i16)TextWidth("d100") + 6;
  i16 modW = (i16)TextWidth("+00") + 6;

  i16 x = b->right - 12 - RowWidth();
  if (col >= colDie) x += countW + 12;
  if (col >= colMod) x += dieW + 12;

  i16 w = col == colCount ? countW : col == colDie ? dieW : modW;
  SetRect(out, x, top, x + w, top + h);
}

static void CheckRect(RollDialog *d, i16 check, Rect *out)
{
  i16 top = d->checksTop + check*checkPitch;
  i16 left = RowsLeft(d);
  SetRect(out, left - 3, top - 1, d->asView.bounds.right - 9, top + LineHeight() + 2);
}

static void ResultsRect(RollDialog *d, Rect *out)
{
  Rect *b = &d->asView.bounds;
  SetRect(out, b->left + 8, d->resultsTop, b->right - 8, d->resultsTop + LineHeight() + 4);
}

static i16 ButtonWidth(RollDialog *d, i16 button)
{
  return Max(44, (i16)TextWidth(ButtonLabel(d, button)) + 14);
}

static void ButtonRect(RollDialog *d, i16 button, Rect *out)
{
  // right-aligned; the default button is rightmost
  i16 right = d->asView.bounds.right - 10;
  for (i16 i = NumButtons(d) - 1; i > button; i--) {
    right -= ButtonWidth(d, i) + 8;
  }
  SetRect(out, right - ButtonWidth(d, button), d->buttonTop, right, d->buttonTop + 18);
}

// drawing ---------------------------------------------------------------

// loads the die art for the top group's die type if it isn't already loaded
static void LoadDie(RollDialog *d)
{
  i16 idx = d->groups[0].dieIndex;
  if (idx == d->dieLoaded) return;
  SetSpriteTiles(dieSprite, (char*)dieRes[idx]);
  d->dieLoaded = idx;
}

static void DrawFields(RollDialog *d)
{
  FontInfo info;
  GetFontInfo(&info);
  SetBackground(WIN_BG);

  for (i16 f = 0; f < NumFields(d); f++) {
    DiceGroup *g = &d->groups[f/3];
    Rect r;
    FieldRect(d, f, &r);
    EraseRect(&r);

    char buf[8] = {0};
    switch (f % 3) {
    case colCount: *NumToString(g->count, buf) = 0; break;
    case colDie:   buf[0] = 'd'; *NumToString(dieTypes[g->dieIndex], buf + 1) = 0; break;
    case colMod:   buf[0] = g->mod < 0 ? '-' : '+'; *NumToString(Abs(g->mod), buf + 1) = 0; break;
    }

    SetColor(BLACK);
    MoveTo(r.right - 3 - (i16)TextWidth(buf), r.top + 2 + info.ascent);
    Print(buf);
    // an active control draws a box around itself; selection is the cursor
    if (d->editing && f == d->sel) FrameRect(&r);

    if (f % 3 == 0 && g->label) {
      MoveTo(d->asView.bounds.left + 10, r.top + 2 + info.ascent);
      Print(g->label);
    }
  }
}

static void DrawChecks(RollDialog *d)
{
  FontInfo info;
  GetFontInfo(&info);
  i16 sz = CheckSize();
  SetBackground(WIN_BG);

  for (i16 i = 0; i < NumChecks(d); i++) {
    Rect row;
    CheckRect(d, i, &row);
    EraseRect(&row);

    char *label = IsTest(d) ? (i == 0 ? "Advantage" : "Disadvantage") : "Crit";
    bool on = (d->type & CheckBit(d, i)) != 0;

    i16 boxTop = row.top + 1 + (info.ascent - sz)/2;
    Rect box;
    SetRect(&box, row.left + 3, boxTop, row.left + 3 + sz, boxTop + sz);
    SetColor(BLACK);
    FrameRect(&box);
    if (on) {
      MoveTo(box.left + 1, box.top + 1); LineTo(box.right - 2, box.bottom - 2);
      MoveTo(box.right - 2, box.top + 1); LineTo(box.left + 1, box.bottom - 2);
    }
    MoveTo(box.right + labelGap, row.top + 1 + info.ascent);
    Print(label);
  }
}

/*
The results row: each die result with space between, the kept test die boxed,
"..." when they don't all fit, and the total at the far right. Results are in
spec order, so the test dice lead and are never truncated.
*/
static void DrawResults(RollDialog *d)
{
  FontInfo info;
  GetFontInfo(&info);

  Rect area;
  ResultsRect(d, &area);
  SetBackground(WIN_BG);
  EraseRect(&area);
  SetColor(BLACK);
  if (!d->rolled) return;

  i16 baseline = area.top + 2 + info.ascent;

  char totalBuf[16];
  totalBuf[0] = '='; totalBuf[1] = ' ';
  *NumToString(d->total, totalBuf + 2) = 0;
  i16 totalX = area.right - 4 - (i16)TextWidth(totalBuf);
  MoveTo(totalX, baseline);
  Print(totalBuf);

  i16 x = area.left + 12;  // gutter for the selection cursor
  i16 gap = 8;
  i16 dotsW = (i16)TextWidth("...");

  for (i16 i = 0; i < d->numResults; i++) {
    char buf[8];
    *NumToString(d->results[i], buf) = 0;
    i16 w = (i16)TextWidth(buf);

    // reserve room for "..." unless this is the last result
    i16 limit = totalX - gap - (i < d->numResults - 1 ? dotsW + gap : 0);
    if (x + w > limit) {
      MoveTo(x, baseline);
      Print("...");
      break;
    }

    MoveTo(x, baseline);
    Print(buf);
    if (i == d->keptSlot) {
      Rect box;
      SetRect(&box, x - 2, area.top + 1, x + w + 2, area.bottom - 1);
      FrameRect(&box);
    }
    x += w + gap;
  }
}

static void ButtonStrip(RollDialog *d, Rect *out)
{
  SetRect(out, d->asView.bounds.left + 6, d->buttonTop - 4,
      d->asView.bounds.right - 6, d->buttonTop + 18 + 4);
}

static void DrawButtons(RollDialog *d)
{
  FontInfo info;
  GetFontInfo(&info);
  SetBackground(WIN_BG);

  Rect clear;
  ButtonStrip(d, &clear);
  EraseRect(&clear);

  for (i16 i = 0; i < NumButtons(d); i++) {
    char *label = ButtonLabel(d, i);
    bool sel = OnButtons(d) && d->sel - SelButtons(d) == i;
    bool pressed = sel && d->pressed;

    Rect r;
    ButtonRect(d, i, &r);
    DrawButtonFrame(&r, pressed);
    MoveTo((r.left + r.right)/2 - (i16)TextWidth(label)/2,
        (r.top + r.bottom)/2 - LineHeight()/2 + info.ascent);
    if (pressed) Move(0, -1);
    SetColor(WHITE);
    Print(label);

    if (sel) DrawButtonSelect(&r, true, WIN_BG);
  }
}

// A boxed "NAT 20"/"NAT 1" under the die, only for a test whose first group
// is 1d20. The space is always reserved; the box appears when one is rolled.
static void DrawNat(RollDialog *d)
{
  FontInfo info;
  GetFontInfo(&info);
  i16 lh = LineHeight();
  i16 boxW = (i16)TextWidth("NAT 20") + 10;

  Rect area;
  SetRect(&area, d->colCenter - boxW/2, d->natTop, d->colCenter + boxW/2, d->natTop + lh + 4);
  SetBackground(WIN_BG);
  EraseRect(&area);
  if (d->nat == 0) return;

  char *text = d->nat == 20 ? "NAT 20" : "NAT 1";
  SetColor(BLACK);
  FrameRect(&area);
  MoveTo((area.left + area.right)/2 - (i16)TextWidth(text)/2, area.top + 2 + info.ascent);
  Print(text);
}

// the roll flow ----------------------------------------------------------

// the results list always matches the spec: one slot per die, 0 = unrolled
static void RecomputeShape(RollDialog *d)
{
  i16 mul = CritMul(d);
  bool twoTest = TwoTestDice(d);

  d->numResults = 0;
  for (i16 i = 0; i < d->numGroups; i++) {
    i16 slots = d->groups[i].count*mul + (i == 0 && twoTest ? 1 : 0);
    for (i16 n = 0; n < slots; n++) {
      Assert(d->numResults < maxResults);
      d->results[d->numResults++] = 0;
    }
  }
}

static i16 DieIndex(i32 size)
{
  for (u32 i = 0; i < ArrayCount(dieTypes); i++) {
    if (dieTypes[i] == size) return i;
  }
  Assert(false);
  return 5;
}

/*
Hook callbacks and actions get (spec, results) as lists, copied in per
evaluation and claimed back after, per design.md "Lists". The spec is
{type, {num, die, mod}...} — lists carry die sizes, not die indices.
*/
static void PushRollArgs(CalcState *st, RollDialog *d, u32 *specID, u32 *resultsID)
{
  i32 *spec = 0;
  VecPush(spec, d->type);
  for (i16 i = 0; i < d->numGroups; i++) {
    i32 *g = 0;
    VecPush(g, d->groups[i].count);
    VecPush(g, dieTypes[d->groups[i].dieIndex]);
    VecPush(g, d->groups[i].mod);
    VecPush(spec, (i32)AddList(st, g));
  }
  *specID = AddList(st, spec);

  i32 *res = 0;
  VecMakeRoom(res, 1);
  for (i16 i = 0; i < d->numResults; i++) {
    VecPush(res, d->results[i]);
  }
  *resultsID = AddList(st, res);

  st->stack[st->top++] = *specID;
  st->stack[st->top++] = *resultsID;
}

static void ClaimRollArgs(CalcState *st, RollDialog *d, u32 specID, u32 resultsID)
{
  i32 *spec = ClaimList(st, specID);
  Assert(VecCount(spec) >= 2);
  d->type = spec[0];
  d->numGroups = Min((i16)(VecCount(spec) - 1), MAX_DICE_GROUPS);
  for (i16 i = 0; i < d->numGroups; i++) {
    i32 *g = ClaimList(st, spec[i + 1]);
    Assert(VecCount(g) == 3);
    d->groups[i].label = nil;
    d->groups[i].count = Max(1, Min(maxDice, g[0]));
    d->groups[i].dieIndex = DieIndex(g[1]);
    d->groups[i].mod = Max(-99, Min(99, g[2]));
    FreeVec(g);
  }
  FreeVec(spec);

  i32 *res = ClaimList(st, resultsID);
  d->numResults = Min((i16)VecCount(res), (i16)maxResults);
  for (i16 i = 0; i < d->numResults; i++) {
    d->results[i] = res[i];
  }
  FreeVec(res);
}

/*
Fires a roll hook: each callback runs in its own state and context with the
roll copied in, its mutations claimed back, and its offer collected — either
(action, label) or 0, told apart by stack depth.
*/
static void CollectOffers(RollDialog *d, char *hookName, HookOffer *offers, i16 *numOffers)
{
  u32 hookId = HashStr(hookName);
  u32 count = NumHooks(hookId);

  *numOffers = 0;
  for (u32 n = 0; n < count; n++) {
    CalcState st;
    u32 specID, resultsID;
    InitCalcState(&st);
    PushRollArgs(&st, d, &specID, &resultsID);
    st.pc = GetHook(hookId, n);
    Eval(&st);

    if (st.top == 2) {
      u32 label = st.stack[--st.top];
      u8 *action = (u8*)st.stack[--st.top];
      if (*numOffers < maxOffers) {
        offers[*numOffers].action = action;
        offers[*numOffers].label = label;
        (*numOffers)++;
      }
    } else {
      Assert(st.top == 1 && st.stack[0] == 0);
      st.top = 0;
    }

    ClaimRollArgs(&st, d, specID, resultsID);
    FreeContext(&st);
  }
}

// Runs a chosen action after its dialog has closed. The action either ends
// the flow (leaving nothing) or continues it through ^Reroll.
static void RunRollAction(RollDialog *d, u8 *action)
{
  CalcState st;
  u32 specID, resultsID;
  InitCalcState(&st);
  PushRollArgs(&st, d, &specID, &resultsID);
  st.pc = action;
  Eval(&st);
  Assert(st.top == 0);
  FreeContext(&st);
}

static void ComputeRoll(RollDialog *d)
{
  bool twoTest = TwoTestDice(d);

  // roll every unrolled slot; nonzero slots (kept or substituted) stand
  i16 slot = 0;
  for (i16 i = 0; i < d->numGroups; i++) {
    DiceGroup *g = &d->groups[i];
    i16 slots = g->count*CritMul(d) + (i == 0 && twoTest ? 1 : 0);
    for (i16 n = 0; n < slots; n++, slot++) {
      Assert(slot < d->numResults);
      if (d->results[slot] == 0) {
        d->results[slot] = 1 + Random() % dieTypes[g->dieIndex];
      }
    }
  }
  Assert(slot == d->numResults);

  d->rolled = true;
  CollectOffers(d, "postroll", d->postOffers, &d->numPostOffers);

  // for a two-die test, keep the higher (advantage) or lower (disadvantage)
  i16 skipSlot = -1;
  d->keptSlot = -1;
  if (twoTest) {
    bool keepA = (d->type & ROLL_ADV) ? d->results[0] >= d->results[1]
                                      : d->results[0] <= d->results[1];
    d->keptSlot = keepA ? 0 : 1;
    skipSlot = keepA ? 1 : 0;
  }

  i32 sum = 0;
  for (i16 i = 0; i < d->numResults; i++) {
    if (i != skipSlot) sum += d->results[i];
  }
  for (i16 i = 0; i < d->numGroups; i++) {
    sum += d->groups[i].mod;
  }
  d->total = sum;

  d->nat = 0;
  if (IsTest(d) && d->groups[0].count == 1 && dieTypes[d->groups[0].dieIndex] == 20) {
    i32 die = d->results[d->keptSlot >= 0 ? d->keptSlot : 0];
    if (die == 20) d->nat = 20;
    else if (die == 1) d->nat = 1;
  }

  d->sel = SelButtons(d) + CurNumOffers(d);  // the default button
  PlaceCursor(d);

  DrawNat(d);
  DrawResults(d);
  DrawButtons(d);
}

// the results grid ------------------------------------------------------

/*
A scrollable grid of every result, opened from the results row. (This view
will also serve as the die picker for reroll flows.)
*/

#define gridCols     5
#define gridCellW    28
#define gridMaxRows  5

typedef struct {
  View asView;
  i32 *values;
  i16 count;
  i16 keptSlot;   // boxed in viewer mode, -1 for none
  bool picking;   // picker mode: choose a slot instead of scrolling
  i16 sel;        // picker selection
  i16 choice;     // picked slot, -1 on cancel
  i16 offset;     // first visible row
  i16 rows, visRows;
} ResultsGrid;

static ResultsGrid grid;
static bool gridInited = false;

#define gridPitch (LineHeight() + 6)

static void GridDraw(View *view)
{
  ResultsGrid *g = (ResultsGrid*)view;
  FontInfo info;
  GetFontInfo(&info);

  DrawWindow(&view->bounds);
  DrawDialogTitle(&view->bounds, g->picking ? "Pick a die" : "Results");

  i16 top = view->bounds.top + 3 + DialogTitleHeight() + 6;
  i16 left = view->bounds.left + 10;

  SetColor(BLACK);
  for (i16 row = 0; row < g->visRows; row++) {
    i16 gridRow = g->offset + row;
    for (i16 col = 0; col < gridCols; col++) {
      i16 i = gridRow*gridCols + col;
      if (i >= g->count) break;
      if (g->picking && g->values[i] == 0) continue;  // unavailable: blank

      char buf[8];
      *NumToString(g->values[i], buf) = 0;
      i16 w = (i16)TextWidth(buf);
      i16 cx = left + col*gridCellW + gridCellW/2;
      i16 y = top + row*gridPitch;
      MoveTo(cx - w/2, y + info.ascent);
      Print(buf);

      bool boxed = g->picking ? i == g->sel : i == g->keptSlot;
      if (boxed) {
        Rect box;
        SetRect(&box, cx - w/2 - 2, y - 1, cx + w/2 + 2, y + LineHeight() + 1);
        FrameRect(&box);
      }
    }
  }

  // scrollbar, when there are more rows than fit
  if (g->rows > g->visRows) {
    Rect *b = &view->bounds;
    Rect bar;
    SetRect(&bar, b->right - 6 - SCROLL_BAR_WIDTH, top, b->right - 6, b->bottom - 8);
    FillRect(&bar, BLACK);

    Rect track;
    SetRect(&track, bar.left + 1, bar.top + 1, bar.left + 2, bar.bottom - 1);
    i16 trackH = track.bottom - track.top;
    i16 thumbH = Max(1, trackH*g->visRows/g->rows);
    i16 thumbTop = track.top + (trackH - thumbH)*g->offset/(g->rows - g->visRows);

    Rect thumb;
    SetRect(&thumb, track.left, thumbTop, track.right, thumbTop + thumbH);
    FillRect(&thumb, LT_GRAY);
  }
}

// steps the picker selection, skipping unavailable (zero) cells
static i16 GridStep(ResultsGrid *g, i16 from, i16 delta)
{
  i16 sel = from + delta;
  while (sel >= 0 && sel < g->count && g->values[sel] == 0) sel += delta;
  return (sel >= 0 && sel < g->count) ? sel : from;
}

static bool GridInput(View *view, u16 input)
{
  ResultsGrid *g = (ResultsGrid*)view;

  if (g->picking) {
    i16 sel = g->sel;
    if (KeyFired(BTN_LEFT)) sel = GridStep(g, sel, -1);
    if (KeyFired(BTN_RIGHT)) sel = GridStep(g, sel, 1);
    if (KeyFired(BTN_UP)) sel = GridStep(g, sel, -gridCols);
    if (KeyFired(BTN_DOWN)) sel = GridStep(g, sel, gridCols);
    if (sel != g->sel) {
      g->sel = sel;
      i16 row = sel / gridCols;
      if (row < g->offset) g->offset = row;
      if (row >= g->offset + g->visRows) g->offset = row - g->visRows + 1;
      GridDraw(view);
    }
    if (KeyPressed(BTN_A)) { g->choice = g->sel; return true; }
    if (KeyPressed(BTN_B)) { g->choice = -1; return true; }
    return false;
  }

  if (KeyFired(BTN_UP) && g->offset > 0) {
    g->offset--;
    GridDraw(view);
  }
  if (KeyFired(BTN_DOWN) && g->offset < g->rows - g->visRows) {
    g->offset++;
    GridDraw(view);
  }
  if (KeyPressed(BTN_B) || KeyPressed(BTN_A)) return true;
  return false;
}

static void RunGrid(i32 *values, i16 count, i16 keptSlot, bool picking)
{
  if (!gridInited) {
    Rect z = {0, 0, 0, 0};
    InitView((View*)&grid, &z, GridDraw, GridInput, nil, nil);
    gridInited = true;
  }

  grid.values = values;
  grid.count = count;
  grid.keptSlot = keptSlot;
  grid.picking = picking;
  grid.sel = 0;
  while (picking && grid.sel < count - 1 && values[grid.sel] == 0) grid.sel++;
  grid.choice = -1;
  grid.rows = (count + gridCols - 1)/gridCols;
  grid.visRows = Min(grid.rows, gridMaxRows);
  grid.offset = 0;

  i16 w = gridCols*gridCellW + 20 + SCROLL_BAR_WIDTH + 4;
  i16 h = 3 + DialogTitleHeight() + 6 + grid.visRows*gridPitch + 8;
  Rect b;
  b.left = SCREEN_W/2 - w/2;
  b.right = b.left + w;
  b.top = SCREEN_H/2 - h/2;
  b.bottom = b.top + h;
  grid.asView.bounds = b;

  Run((View*)&grid);
}

static void RunResultsGrid(RollDialog *d)
{
  RunGrid(d->results, d->numResults, d->keptSlot, false);
}

// input -----------------------------------------------------------------

static i16 FieldValue(RollDialog *d, i16 field)
{
  DiceGroup *g = &d->groups[field/3];
  switch (field % 3) {
  case colCount: return g->count;
  case colDie:   return g->dieIndex;
  default:       return g->mod;
  }
}

static void SetFieldValue(RollDialog *d, i16 field, i16 v)
{
  DiceGroup *g = &d->groups[field/3];
  switch (field % 3) {
  case colCount: g->count = v; break;
  case colDie:   g->dieIndex = v; break;
  case colMod:   g->mod = v; break;
  }
}

static void AdjustField(RollDialog *d, i16 dir)
{
  DiceGroup *g = &d->groups[d->sel/3];
  switch (d->sel % 3) {
  case colCount: g->count = Max(1, Min(maxDice, g->count + dir)); break;
  case colDie:   g->dieIndex = Max(0, Min((i16)ArrayCount(dieTypes) - 1, g->dieIndex + dir)); break;
  case colMod:   g->mod = Max(-99, Min(99, g->mod + dir)); break;
  }
  DrawFields(d);
  if (d->sel % 3 == colDie && d->sel/3 == 0) LoadDie(d);
}

static void PlaceFieldArrows(RollDialog *d)
{
  Rect r;
  FieldRect(d, d->sel, &r);
  i16 cx = (r.left + r.right)/2 - 3;
  PlaceSprite(upArrow, cx, r.top - 5);
  PlaceSprite(downArrow, cx, r.bottom - 1);
}

static void ShowFieldArrows(RollDialog *d, bool show)
{
  if (show) {
    PlaceFieldArrows(d);
    ShowSprite(upArrow);
    ShowSprite(downArrow);
  } else {
    HideSprite(upArrow);
    HideSprite(downArrow);
  }
}

static void PlaceCursor(RollDialog *d)  // defined with the input handlers
{
  // no cursor on the buttons (the ring selects) or while editing a field
  if (OnButtons(d) || d->editing) {
    HideSprite(cursor);
    return;
  }

  i16 x, y;
  if (OnResults(d)) {
    Rect area;
    ResultsRect(d, &area);
    x = area.left + 1;
    y = (area.top + area.bottom)/2 - 4;
  } else if (OnChecks(d)) {
    Rect row;
    CheckRect(d, d->sel - SelChecks(d), &row);
    x = row.left - 11;
    y = row.top + 1 + (LineHeight() - 8)/2;
  } else {
    Rect r;
    FieldRect(d, d->sel, &r);
    x = r.left - 11;
    y = (r.top + r.bottom)/2 - 4;
  }
  PlaceSprite(cursor, x, y);
  ShowSprite(cursor);
}

// up/down move between rows: field rows, check rows, results, buttons
static void MoveSel(RollDialog *d, i16 dir)
{
  i16 sel = d->sel;

  if (dir < 0) {
    if (OnButtons(d)) sel = d->rolled ? SelResults(d) : SelResults(d) - 1;
    else if (OnResults(d)) sel = SelResults(d) - 1;
    else if (OnChecks(d)) {
      if (sel > SelChecks(d)) sel--;
      else sel = (d->numGroups - 1)*3;
    } else if (sel >= 3) {
      sel -= 3;
    }
  } else {
    if (d->sel < NumFields(d)) {
      sel = d->sel/3 < d->numGroups - 1 ? d->sel + 3 : SelChecks(d);
    } else if (OnChecks(d)) {
      if (sel < SelResults(d) - 1) sel++;
      else sel = d->rolled ? SelResults(d) : SelButtons(d) + CurNumOffers(d);
    } else if (OnResults(d)) {
      sel = SelButtons(d) + CurNumOffers(d);  // land on the default button
    }
  }

  if (sel != d->sel) {
    i16 oldBtn = OnButtons(d) ? d->sel - SelButtons(d) : -1;
    d->sel = sel;
    PlaceCursor(d);
    i16 newBtn = OnButtons(d) ? d->sel - SelButtons(d) : -1;
    if (oldBtn >= 0 && oldBtn != newBtn) {
      Rect r;
      ButtonRect(d, oldBtn, &r);
      DrawButtonSelect(&r, false, WIN_BG);
    }
    if (newBtn >= 0 && newBtn != oldBtn) {
      Rect r;
      ButtonRect(d, newBtn, &r);
      DrawButtonSelect(&r, true, WIN_BG);
    }
  }
}

static bool RollDialogInput(View *view, u16 input)
{
  RollDialog *d = (RollDialog*)view;

  if (d->animating) {
    AdvanceSprite(dieSprite);
    if (TickCount() >= d->animEnd) {
      d->animating = false;
      d->pressed = false;
      SetSpriteFrame(dieSprite, 0);  // settle on the resting face
      ComputeRoll(d);
    }
    return false;  // ignore input mid-roll
  }

  // editing a field: up/down adjust, A accepts, B cancels
  if (d->editing) {
    if (KeyFired(BTN_UP)) AdjustField(d, 1);
    if (KeyFired(BTN_DOWN)) AdjustField(d, -1);
    if (KeyPressed(BTN_A)) {
      d->editing = false;
      ShowFieldArrows(d, false);
      DrawFields(d);
      PlaceCursor(d);
    }
    if (KeyPressed(BTN_B)) {
      SetFieldValue(d, d->sel, d->editSaved);
      if (d->sel % 3 == colDie && d->sel/3 == 0) LoadDie(d);
      d->editing = false;
      ShowFieldArrows(d, false);
      DrawFields(d);
      PlaceCursor(d);
    }
    return false;
  }

  // left/right move within a field row or the button row
  if (KeyPressed(BTN_LEFT)) {
    if (d->sel < NumFields(d) && d->sel % 3 > 0) { d->sel--; PlaceCursor(d); }
    else if (OnButtons(d) && d->sel > SelButtons(d)) {
      d->sel--;
      Rect r;
      ButtonRect(d, d->sel - SelButtons(d) + 1, &r);
      DrawButtonSelect(&r, false, WIN_BG);
      ButtonRect(d, d->sel - SelButtons(d), &r);
      DrawButtonSelect(&r, true, WIN_BG);
    }
  }
  if (KeyPressed(BTN_RIGHT)) {
    if (d->sel < NumFields(d) && d->sel % 3 < colMod) { d->sel++; PlaceCursor(d); }
    else if (OnButtons(d) && d->sel < SelButtons(d) + NumButtons(d) - 1) {
      d->sel++;
      Rect r;
      ButtonRect(d, d->sel - SelButtons(d) - 1, &r);
      DrawButtonSelect(&r, false, WIN_BG);
      ButtonRect(d, d->sel - SelButtons(d), &r);
      DrawButtonSelect(&r, true, WIN_BG);
    }
  }
  if (KeyPressed(BTN_UP)) MoveSel(d, -1);
  if (KeyPressed(BTN_DOWN)) MoveSel(d, 1);

  if (OnButtons(d)) {
    i16 btn = d->sel - SelButtons(d);
    if (KeyPressed(BTN_A)) { d->pressed = true; DrawButtons(d); }
    if (KeyReleased(BTN_A) && d->pressed) {
      d->pressed = false;
      DrawButtons(d);
      if (btn < CurNumOffers(d)) {
        // capture first: a flow the action starts reuses this record
        u8 *action = CurOffers(d)[btn].action;
        RunRollAction(d, action);
        return false;  // the action decides dismissal via ^DismissModal
      }
      if (ButtonRolls(d)) {
        RecomputeShape(d);  // fresh slots for a fresh roll
        if (!seeded) { SeedRandom(TickCount()); seeded = true; }
        d->animating = true;
        d->animEnd = TickCount() + animTicks;
      } else {
        return true;  // OK: dismiss, keeping the roll as the return value
      }
    }
  } else if (KeyPressed(BTN_A)) {
    if (OnResults(d)) {
      RunResultsGrid(d);
    } else if (OnChecks(d)) {
      d->type ^= CheckBit(d, d->sel - SelChecks(d));
      DrawChecks(d);
    } else {
      d->editing = true;
      d->editSaved = FieldValue(d, d->sel);
      ShowFieldArrows(d, true);
      DrawFields(d);
      PlaceCursor(d);
    }
  }

  if (KeyPressed(BTN_B)) return true;
  return false;
}

static void RollDialogDraw(View *view)
{
  RollDialog *d = (RollDialog*)view;
  DrawWindow(&view->bounds);
  DrawDialogTitle(&view->bounds, d->title);
  DrawFields(d);
  DrawChecks(d);
  DrawNat(d);
  DrawResults(d);
  DrawButtons(d);
}

static void RollDialogActivate(View *view, bool active)
{
  RollDialog *d = (RollDialog*)view;

  if (!active) {
    if (spritesMade) {
      HideSprite(cursor);
      HideSprite(upArrow);
      HideSprite(downArrow);
      HideSprite(dieSprite);
    }
    return;
  }

  if (!spritesMade) {
    cursor = NewSprite(&cursorDef);
    upArrow = NewSprite(&arrowDef);
    downArrow = NewSprite(&arrowDef);
    FlipSprite(upArrow, false, true);
    dieSprite = NewSprite(&dieDef);
    spritesMade = true;
  }

  LoadDie(d);
  PlaceSprite(dieSprite, d->colCenter - dieSize/2, d->dieY);
  ShowSprite(dieSprite);
  ShowFieldArrows(d, d->editing);
  PlaceCursor(d);

  if (d->autoRoll) {
    d->autoRoll = false;
    if (!seeded) { SeedRandom(TickCount()); seeded = true; }
    bool anyUnrolled = false;
    for (i16 i = 0; i < d->numResults; i++) {
      if (d->results[i] == 0) anyUnrolled = true;
    }
    d->animating = true;
    // skip the tumble when there's nothing to roll
    d->animEnd = TickCount() + (anyUnrolled ? animTicks : 0);
  }
}

static void PrepareDialog(RollDialog *d)
{
  i16 lh = LineHeight();

  // two-column top: die and NAT badge left; group rows and checkboxes right
  i16 oTop = 3 + DialogTitleHeight() + 6;
  i16 oDieY = oTop;
  i16 oNatTop = oDieY + dieSize + 4;
  i16 oLeftBottom = oNatTop + lh + 4;

  i16 oRowsTop = oTop + 4;
  i16 oChecksTop = oRowsTop + d->numGroups*fieldPitch + 2;
  i16 oRightBottom = oChecksTop + NumChecks(d)*checkPitch;

  // full-width results row, then the button row
  i16 oResultsTop = Max(oLeftBottom, oRightBottom) + 4;
  i16 oButtonTop = oResultsTop + lh + 4 + 6;
  i16 h = oButtonTop + 18 + 10;

  Rect b;
  b.left = SCREEN_W/2 - winWidth/2;
  b.right = b.left + winWidth;
  b.top = SCREEN_H/2 - h/2;
  b.bottom = b.top + h;
  d->asView.bounds = b;

  d->dieY = b.top + oDieY;
  d->natTop = b.top + oNatTop;
  d->rowsTop = b.top + oRowsTop;
  d->checksTop = b.top + oChecksTop;
  d->resultsTop = b.top + oResultsTop;
  d->buttonTop = b.top + oButtonTop;
  d->colCenter = (b.left + 10 + RowsLeft(d) - 8)/2;

  d->sel = SelButtons(d) + CurNumOffers(d);  // the default button
  d->editing = false;
  d->pressed = false;
  d->animating = false;
  d->dieLoaded = -1;  // force a reload for this visit's die type
}

// entry points ----------------------------------------------------------

static void EnsureInited(void)
{
  if (inited) return;
  Rect z = {0, 0, 0, 0};
  InitView((View*)&dialog, &z, RollDialogDraw, RollDialogInput,
      RollDialogActivate, nil);
  inited = true;
}

// Runs the dialog. Actions run inline from the input handler, and their
// flows may reuse this record — the returned total is the last flow's.
static i32 RunFlow(RollDialog *d)
{
  PrepareDialog(d);
  Run((View*)d);
  if (spritesMade) { HideSprite(dieSprite); HideSprite(cursor); }
  return d->rolled ? d->total : -1;
}

// Runs the roll dialog. Returns the last-rolled total, or -1 if dismissed
// without rolling — note a negative-modifier pool can return a negative
// total, so flows that allow one should track "rolled" themselves.
i32 RunRoll(char *title, u32 type, DiceGroup *groups, u32 numGroups)
{
  EnsureInited();
  Assert(numGroups > 0 && numGroups <= MAX_DICE_GROUPS);

  dialog.title = title;
  dialog.type = type;
  dialog.numGroups = numGroups;
  for (u32 i = 0; i < numGroups; i++) dialog.groups[i] = groups[i];

  dialog.rolled = false;
  dialog.keptSlot = -1;
  dialog.nat = 0;
  dialog.autoRoll = false;
  dialog.numPreOffers = 0;
  dialog.numPostOffers = 0;

  // preroll sees all-zero results sized by the spec, and may transform it
  RecomputeShape(&dialog);
  CollectOffers(&dialog, "preroll", dialog.preOffers, &dialog.numPreOffers);

  return RunFlow(&dialog);
}

/*
^Roll: <spec> <results> ^Roll starts a new flow from the top — the preroll
hook re-fires and the edit state shows. Used by an action cancelling out of
a pre-roll offer, returning the player to the dialog they came from. (When
preroll handlers that transform the spec exist, re-firing them will need the
base spec retained; today's handlers only offer actions.)
*/
void TrapRoll(CalcState *state)
{
  RollDialog *d = &dialog;
  Assert(state->top >= 2);
  u32 resultsID = state->stack[--state->top];
  u32 specID = state->stack[--state->top];

  ClaimRollArgs(state, d, specID, resultsID);

  d->rolled = false;
  d->keptSlot = -1;
  d->nat = 0;
  d->autoRoll = false;
  d->numPreOffers = 0;
  d->numPostOffers = 0;

  RecomputeShape(d);
  CollectOffers(d, "preroll", d->preOffers, &d->numPreOffers);
  RunFlow(d);
}

/*
^Reroll: <spec> <results> ^Reroll starts a new flow at the roll step — no
preroll, no edit state — rolling the 0 slots and keeping the rest. The lists
are claimed into the flow's own storage, so an action may pass the roll it
was given or lists it built itself.
*/
void TrapReroll(CalcState *state)
{
  RollDialog *d = &dialog;
  Assert(state->top >= 2);
  u32 resultsID = state->stack[--state->top];
  u32 specID = state->stack[--state->top];

  ClaimRollArgs(state, d, specID, resultsID);

  d->rolled = false;
  d->keptSlot = -1;
  d->nat = 0;
  d->autoRoll = true;
  d->numPreOffers = 0;
  d->numPostOffers = 0;

  RunFlow(d);
}

/*
Mode traps: <spec> <results> ^SetAdv / ^SetDisadv OR an advantage bit into
the spec's type, keeping the results list consistent — when the effective
mode changes between one and two test dice, a 0 slot is inserted at index 1
or slot 1 is removed (never slot 0). The traps peek their arguments rather
than popping, so they can be called in sequence: Portent's "^SetAdv
^SetDisadv" forces an effective-normal roll from any starting mode.
*/

static bool SpecTwoTest(CalcState *state, i32 *spec)
{
  u32 type = spec[0];
  u32 mode = type & (ROLL_ADV | ROLL_DISADV);
  if (!(type & ROLL_D20TEST)) return false;
  if (mode != ROLL_ADV && mode != ROLL_DISADV) return false;
  i32 *g0 = GetList(state, spec[1]);
  return VecCount(g0) == 3 && g0[0] == 1 && g0[1] == 20;
}

static void SetModeBit(CalcState *state, u32 bit)
{
  Assert(state->top >= 2);
  u32 resultsID = state->stack[state->top - 1];
  u32 specID = state->stack[state->top - 2];
  i32 *spec = GetList(state, specID);
  Assert(VecCount(spec) >= 2);

  bool before = SpecTwoTest(state, spec);
  spec[0] |= bit;
  bool after = SpecTwoTest(state, spec);

  i32 *res = GetList(state, resultsID);
  if (after && !before) {
    VecPush(res, 0);
    for (u32 i = VecCount(res) - 1; i > 1; i--) res[i] = res[i - 1];
    res[1] = 0;
    state->lists[resultsID] = res;  // the push may have moved the vec
  } else if (before && !after) {
    Assert(VecCount(res) >= 2);
    VecDelete(res, 1);
  }
}

void TrapSetAdv(CalcState *state) { SetModeBit(state, ROLL_ADV); }
void TrapSetDisadv(CalcState *state) { SetModeBit(state, ROLL_DISADV); }

// ^PickDie: <list> ^PickDie runs the grid as a die picker and pushes the
// chosen slot index, or -1 if dismissed. Zero entries are unavailable and
// skipped; a single available die picks itself.
void TrapPickDie(CalcState *state)
{
  Assert(state->top >= 1);
  i32 *res = GetList(state, state->stack[--state->top]);
  i16 count = VecCount(res);

  i16 avail = 0, lastAvail = -1;
  for (i16 i = 0; i < count; i++) {
    if (res[i]) { avail++; lastAvail = i; }
  }

  i32 choice = -1;
  if (avail == 1) {
    choice = lastAvail;
  } else if (avail > 1) {
    RunGrid(res, count, -1, true);
    choice = grid.choice;
  }
  Assert(state->top < ArrayCount(state->stack));
  state->stack[state->top++] = choice;
}

// The generic roller keeps its spec across visits
void RunDiceDialog(void)
{
  static DiceGroup groups[1] = {{nil, 1, 5, 0}};  // 1 d20 + 0

  RunRoll("Roll Dice", 0, groups, 1);
  groups[0] = dialog.groups[0];
}

i32 RunPoolDialog(char *title, DiceGroup *groups, u32 numGroups)
{
  return RunRoll(title, 0, groups, numGroups);
}

void RunD20Test(char *title, i32 modifier)
{
  DiceGroup group = {nil, 1, 5, (i16)Max(-99, Min(99, modifier))};  // 1d20 + mod
  RunRoll(title, ROLL_CHECK, &group, 1);
}
