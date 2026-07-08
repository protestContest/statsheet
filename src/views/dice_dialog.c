#include "kit.h"
#include "sprite.h"
#include "ui.h"
#include "views.h"

#define maxDice     40
#define colCount    0
#define colDie      1
#define colMod      2

#define arrowTile   513  // down arrow; the up arrow is the same tile V-flipped
#define dieBaseTile 576  // first OBJ tile past the resident static sheet
#define dieFrames   4
#define dieTiles    64   // 64x64 object = 8x8 tiles per frame
#define animTicks   60   // roll animation duration in ticks

#define dieSize     48   // die art is 48x48 within the 64x64 object
#define winWidth    200

static const i16 dieTypes[] = {4, 6, 8, 10, 12, 20, 100};
static const char *dieRes[] = {
  "d4.gif", "d6.gif", "d8.gif", "d10.gif", "d12.gif", "d20.gif", "d10.gif",
};

typedef struct {
  View asView;
  char *title;
  DiceGroup groups[MAX_DICE_GROUPS];
  i16 numGroups;
  i16 sel;        // 0..numFields-1 selects a field; numFields selects Roll
  bool editing;   // the selected field is being edited
  i16 editSaved;  // field value on entering edit, for cancel
  bool pressed;   // the Roll button is held down
  bool animating;
  u32 animEnd;
  bool rolled;
  i32 total;
  i16 nat;        // 20, 1, or 0 (only set for a lone d20)
  // layout, computed per visit
  i16 rowsTop;
  i16 dieY;
  i16 natTop;
  i16 resultTop;
  i16 buttonTop;
  i16 colCenter;  // horizontal center of the left column
  i16 dieLoaded;  // die index currently in the sprite, -1 if none
} DiceDialog;

static DiceDialog dialog;
static bool inited = false;
static bool seeded = false;

static SpriteDef arrowDef = {
  SpriteSize8x8, 0, 0, 1, {arrowTile}
};

// a 64x64 sprite reserving dieFrames contiguous frames; tiles are loaded at
// runtime to match the selected die (palette bank 1, not the static sheet's)
static SpriteDef dieDef = {
  SpriteSize64x64, 1, 5, dieFrames,
  {dieBaseTile, dieBaseTile + dieTiles, dieBaseTile + 2*dieTiles, dieBaseTile + 3*dieTiles},
};

static u32 upArrow;
static u32 downArrow;
static u32 dieSprite;
static bool spritesMade = false;

static i16 NumFields(DiceDialog *d) { return d->numGroups*3; }
static bool RollSelected(DiceDialog *d) { return d->sel == NumFields(d); }

static i16 RowWidth(void)
{
  return (i16)TextWidth("00") + 6 + 4 + (i16)TextWidth("d100") + 6 + 4
       + (i16)TextWidth("+00") + 6;
}

static i16 RowsLeft(DiceDialog *d)
{
  return d->asView.bounds.right - 12 - RowWidth();
}

static void FieldRect(DiceDialog *d, i16 field, Rect *out)
{
  Rect *b = &d->asView.bounds;
  i16 group = field / 3;
  i16 col = field % 3;
  i16 top = d->rowsTop + group*(LineHeight() + 14);
  i16 h = LineHeight() + 4;

  i16 countW = (i16)TextWidth("00") + 6;
  i16 dieW = (i16)TextWidth("d100") + 6;
  i16 modW = (i16)TextWidth("+00") + 6;

  // the row block is right-aligned, leaving the left of the modal for the die
  i16 x = b->right - 12 - RowWidth();
  if (col >= colDie) x += countW + 4;
  if (col >= colMod) x += dieW + 4;

  i16 w = col == colCount ? countW : col == colDie ? dieW : modW;
  SetRect(out, x, top, x + w, top + h);
}

static void ButtonRect(DiceDialog *d, Rect *out)
{
  Rect *b = &d->asView.bounds;
  SetRect(out, b->right - 50, d->buttonTop, b->right - 10, d->buttonTop + 18);
}

static void PlaceFieldArrows(DiceDialog *d)
{
  Rect r;
  FieldRect(d, d->sel, &r);
  i16 cx = (r.left + r.right)/2 - 3;
  PlaceSprite(upArrow, cx, r.top - 5);
  PlaceSprite(downArrow, cx, r.bottom - 1);
}

static void ShowFieldArrows(DiceDialog *d, bool show)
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

// loads the die art for the top row's die type if it isn't already loaded
static void LoadDie(DiceDialog *d)
{
  i16 idx = d->groups[0].dieIndex;
  if (idx == d->dieLoaded) return;
  SetSpriteTiles(dieSprite, (char*)dieRes[idx]);
  d->dieLoaded = idx;
}

static void DrawFields(DiceDialog *d)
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
    if (f == d->sel) FrameRect(&r);  // selection box

    if (f % 3 == 0 && g->label) {
      MoveTo(d->asView.bounds.left + 10, r.top + 2 + info.ascent);
      Print(g->label);
    }
  }
}

static void DrawRollButton(DiceDialog *d)
{
  FontInfo info;
  GetFontInfo(&info);

  Rect r;
  ButtonRect(d, &r);
  SetBackground(WIN_BG);

  Rect clear = r;
  InsetRect(&clear, -4, -4);
  EraseRect(&clear);

  DrawButtonFrame(&r, d->pressed);
  MoveTo((r.left + r.right)/2 - (i16)TextWidth("Roll")/2,
      (r.top + r.bottom)/2 - LineHeight()/2 + info.ascent);
  if (d->pressed) Move(0, -1);
  SetColor(WHITE);
  Print("Roll");

  if (RollSelected(d)) {
    Rect ring = r;
    InsetRect(&ring, -3, -3);
    SetColor(BLACK);
    PenSize(1, 2);
    FrameRoundRect(&ring, 6, 6);
    PenSize(1, 1);
  }
}

// A boxed "NAT 20"/"NAT 1" under the die, only for a lone d20. The space is
// always reserved; the box appears only when a natural 20 or 1 is rolled.
static void DrawNat(DiceDialog *d)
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

// "Result: N" centered in the left column, its bottom level with the button top
static void DrawResult(DiceDialog *d)
{
  FontInfo info;
  GetFontInfo(&info);
  i16 lh = LineHeight();

  Rect area;
  SetRect(&area, d->asView.bounds.left + 6, d->resultTop, RowsLeft(d) - 6, d->resultTop + lh);
  SetBackground(WIN_BG);
  EraseRect(&area);
  if (!d->rolled) return;

  char buf[24];
  char *cur = buf;
  cur[0]='R';cur[1]='e';cur[2]='s';cur[3]='u';cur[4]='l';cur[5]='t';cur[6]=':';cur[7]=' ';
  cur += 8;
  *NumToString(d->total, cur) = 0;

  SetColor(BLACK);
  MoveTo(d->colCenter - (i16)TextWidth(buf)/2, area.top + info.ascent);
  Print(buf);
}

static void ComputeRoll(DiceDialog *d)
{
  i32 sum = 0;
  for (i16 i = 0; i < d->numGroups; i++) {
    DiceGroup *g = &d->groups[i];
    sum += g->mod;
    for (i16 n = 0; n < g->count; n++) {
      sum += 1 + Random() % dieTypes[g->dieIndex];
    }
  }
  d->total = sum;
  d->rolled = true;

  // NAT only for a single d20; the lone die value is the total minus the mod
  d->nat = 0;
  if (d->numGroups == 1 && d->groups[0].count == 1 && dieTypes[d->groups[0].dieIndex] == 20) {
    i32 die = sum - d->groups[0].mod;
    if (die == 20) d->nat = 20;
    else if (die == 1) d->nat = 1;
  }

  DrawNat(d);
  DrawResult(d);
}

static i16 FieldValue(DiceDialog *d, i16 field)
{
  DiceGroup *g = &d->groups[field/3];
  switch (field % 3) {
  case colCount: return g->count;
  case colDie:   return g->dieIndex;
  default:       return g->mod;
  }
}

static void SetFieldValue(DiceDialog *d, i16 field, i16 v)
{
  DiceGroup *g = &d->groups[field/3];
  switch (field % 3) {
  case colCount: g->count = v; break;
  case colDie:   g->dieIndex = v; break;
  case colMod:   g->mod = v; break;
  }
}

static void AdjustField(DiceDialog *d, i16 dir)
{
  DiceGroup *g = &d->groups[d->sel/3];
  switch (d->sel % 3) {
  case colCount: g->count = Max(1, Min(maxDice, g->count + dir)); break;
  case colDie:   g->dieIndex = Max(0, Min((i16)ArrayCount(dieTypes) - 1, g->dieIndex + dir)); break;
  case colMod:   g->mod = Max(-99, Min(99, g->mod + dir)); break;
  }
  DrawFields(d);
  if (d->sel == colDie) LoadDie(d);  // editing the top row's die
}

static void DiceDialogDraw(View *view)
{
  DiceDialog *d = (DiceDialog*)view;
  DrawWindow(&view->bounds);
  DrawDialogTitle(&view->bounds, d->title);
  DrawFields(d);
  DrawNat(d);
  DrawResult(d);
  DrawRollButton(d);
}

static bool DiceDialogInput(View *view, u16 input)
{
  DiceDialog *d = (DiceDialog*)view;
  i16 nf = NumFields(d);

  if (d->animating) {
    AdvanceSprite(dieSprite);
    if (TickCount() >= d->animEnd) {
      d->animating = false;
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
    }
    if (KeyPressed(BTN_B)) {
      SetFieldValue(d, d->sel, d->editSaved);
      if (d->sel == colDie) LoadDie(d);
      d->editing = false;
      ShowFieldArrows(d, false);
      DrawFields(d);
    }
    return false;
  }

  // navigation: left/right within a row, up/down between rows and the button
  if (KeyPressed(BTN_LEFT) && d->sel < nf && d->sel % 3 > 0) {
    d->sel--; DrawFields(d);
  }
  if (KeyPressed(BTN_RIGHT) && d->sel < nf && d->sel % 3 < colMod) {
    d->sel++; DrawFields(d);
  }
  if (KeyPressed(BTN_UP)) {
    if (RollSelected(d)) d->sel = (d->numGroups - 1)*3;
    else if (d->sel >= 3) d->sel -= 3;
    DrawFields(d); DrawRollButton(d);
  }
  if (KeyPressed(BTN_DOWN)) {
    if (d->sel < nf) d->sel = d->sel/3 < d->numGroups - 1 ? d->sel + 3 : nf;
    DrawFields(d); DrawRollButton(d);
  }

  if (RollSelected(d)) {
    if (KeyPressed(BTN_A)) { d->pressed = true; DrawRollButton(d); }
    if (KeyReleased(BTN_A) && d->pressed) {
      d->pressed = false;
      DrawRollButton(d);
      if (!seeded) { SeedRandom(TickCount()); seeded = true; }
      d->animating = true;
      d->animEnd = TickCount() + animTicks;
    }
  } else if (KeyPressed(BTN_A)) {
    d->editing = true;
    d->editSaved = FieldValue(d, d->sel);
    ShowFieldArrows(d, true);
  }

  if (KeyPressed(BTN_B)) return true;
  return false;
}

static void DiceDialogActivate(View *view, bool active)
{
  DiceDialog *d = (DiceDialog*)view;

  if (!active) {
    if (spritesMade) {
      HideSprite(upArrow);
      HideSprite(downArrow);
      HideSprite(dieSprite);
    }
    return;
  }

  if (!spritesMade) {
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
}

static void PrepareDialog(DiceDialog *d)
{
  i16 lh = LineHeight();

  // left column stack: die, NAT box, result; button row sits below the result
  i16 oTop = 3 + DialogTitleHeight() + 6;  // border, title bar, pad
  i16 oDieY = oTop;
  i16 oNatTop = oDieY + dieSize + 4;
  i16 oResultTop = oNatTop + lh + 4 + 4;
  i16 oButtonTop = oResultTop + lh;

  // right column field rows must also fit above the button
  i16 oRowsTop = oTop + 4;
  i16 oRowsBottom = oRowsTop + d->numGroups*(lh + 14);
  if (oRowsBottom > oButtonTop) oButtonTop = oRowsBottom;

  i16 h = oButtonTop + 18 + 10;

  Rect b;
  b.left = SCREEN_W/2 - winWidth/2;
  b.right = b.left + winWidth;
  b.top = SCREEN_H/2 - h/2;
  b.bottom = b.top + h;
  d->asView.bounds = b;

  d->dieY = b.top + oDieY;
  d->natTop = b.top + oNatTop;
  d->resultTop = b.top + oResultTop;
  d->buttonTop = b.top + oButtonTop;
  d->rowsTop = b.top + oRowsTop;
  d->colCenter = (b.left + 10 + RowsLeft(d) - 8)/2;

  d->sel = NumFields(d);  // Roll selected by default
  d->editing = false;
  d->pressed = false;
  d->animating = false;
  d->rolled = false;
  d->nat = 0;
  d->dieLoaded = -1;  // force a reload for this visit's die type
}

static void EnsureInited(void)
{
  if (inited) return;
  Rect z = {0, 0, 0, 0};
  InitView((View*)&dialog, &z, DiceDialogDraw, DiceDialogInput,
      DiceDialogActivate, nil);
  dialog.numGroups = 1;
  dialog.groups[0] = (DiceGroup){nil, 1, 5, 0};  // 1 d20 + 0
  inited = true;
}

void RunDiceDialog(void)
{
  EnsureInited();
  dialog.title = "Roll Dice";
  PrepareDialog(&dialog);
  Run((View*)&dialog);
}

// Runs the dialog with the caller's groups (pre-filled but still editable).
// Returns the last-rolled total, or -1 if dismissed without rolling — note a
// negative-modifier pool can return a negative total, so flows that allow one
// should track "rolled" themselves.
i32 RunPoolDialog(char *title, DiceGroup *groups, u32 numGroups)
{
  EnsureInited();

  Assert(numGroups > 0 && numGroups <= MAX_DICE_GROUPS);
  dialog.title = title;
  dialog.numGroups = numGroups;
  for (u32 i = 0; i < numGroups; i++) dialog.groups[i] = groups[i];

  PrepareDialog(&dialog);
  Run((View*)&dialog);
  return dialog.rolled ? dialog.total : -1;
}
