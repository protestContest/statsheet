#include "kit.h"
#include "sprite.h"
#include "ui.h"
#include "views.h"

#define dieBaseTile 576  // shares the dice dialog's region; only one is open at once
#define dieFrames   4
#define dieTiles    64
#define animTicks   60
#define dieSize     48
#define winWidth    200
#define cursorTile  512

// focusable controls, in navigation order
#define ctrlMod     0
#define ctrlAdv     1
#define ctrlDis     2
#define ctrlRoll    3
#define numControls 4

typedef struct {
  View asView;
  char *title;
  EditNumView modCtrl;  // the modifier, edited in place like a stat row
  i32 mod;
  i16 sel;
  bool adv;
  bool dis;
  bool pressed;         // Roll button held
  bool animating;
  u32 animEnd;
  bool rolled;
  i32 totalA, totalB;  // the two dice totals, in roll order
  bool keptA;          // which of the two is the kept result
  bool twoDice;
  i16 nat;
  // layout
  i16 dieY, natTop, resultTop, ctrlTop, ctrlLeft, buttonTop, colCenter;
} D20Dialog;

static D20Dialog dialog;
static bool inited = false;
static bool seeded = false;

static SpriteDef dieDef = {
  SpriteSize64x64, 1, 5, dieFrames,
  {dieBaseTile, dieBaseTile + dieTiles, dieBaseTile + 2*dieTiles, dieBaseTile + 3*dieTiles},
};
static SpriteDef cursorDef = { SpriteSize8x8, 0, 0, 1, {cursorTile} };

static u32 dieSprite;
static u32 cursor;
static bool spritesMade = false;

#define ctrlPitch   (LineHeight() + 6)

#define boxGap      12  // between "Mod:" label and the value box
#define labelGap    5   // between a checkbox and its label

static i16 CheckSize(void) { return LineHeight() - 2; }

static i16 CtrlWidth(void)
{
  i16 modW = (i16)TextWidth("Mod:") + boxGap + (i16)TextWidth("+00") + 6;
  i16 checkW = CheckSize() + labelGap + (i16)TextWidth("Disadvantage");
  return Max(modW, checkW);
}

// callbacks so the modifier control edits the dialog's mod field directly
static i32 GetMod(View *v) { return *(i32*)((EditNumView*)v)->data; }
static void SetMod(View *v, i32 val)
{
  *(i32*)((EditNumView*)v)->data = Max(-99, Min(99, val));
}

static void RowRect(D20Dialog *d, i16 which, Rect *out)
{
  i16 lh = LineHeight();
  i16 top = d->ctrlTop + which*ctrlPitch;
  SetRect(out, d->ctrlLeft - 3, top - 1, d->ctrlLeft + CtrlWidth() + 3, top + lh + 2);
}

static void ButtonRect(D20Dialog *d, Rect *out)
{
  Rect *b = &d->asView.bounds;
  SetRect(out, b->right - 52, d->buttonTop, b->right - 12, d->buttonTop + 18);
}

static void PlaceCursor(D20Dialog *d)
{
  if (d->sel >= ctrlRoll) {
    HideSprite(cursor);
    return;
  }
  i16 lh = LineHeight();
  i16 y = d->ctrlTop + d->sel*ctrlPitch + (lh - 8)/2;
  PlaceSprite(cursor, d->ctrlLeft - 13, y);
  ShowSprite(cursor);
}

static void DrawControls(D20Dialog *d)
{
  FontInfo info;
  GetFontInfo(&info);
  SetBackground(WIN_BG);

  // modifier row: label plus the edit-num control
  Rect row;
  RowRect(d, ctrlMod, &row);
  EraseRect(&row);
  SetColor(BLACK);
  MoveTo(d->ctrlLeft, row.top + 1 + info.ascent);
  Print("Mod:");
  DrawView((View*)&d->modCtrl);

  // advantage / disadvantage checkboxes: a real box with an X when checked
  i16 sz = CheckSize();
  for (i16 i = ctrlAdv; i <= ctrlDis; i++) {
    RowRect(d, i, &row);
    EraseRect(&row);
    bool on = i == ctrlAdv ? d->adv : d->dis;
    char *label = i == ctrlAdv ? "Advantage" : "Disadvantage";

    // center the box on the label's ascent, not its baseline
    i16 boxTop = row.top + 1 + (info.ascent - sz)/2;
    Rect box;
    SetRect(&box, d->ctrlLeft, boxTop, d->ctrlLeft + sz, boxTop + sz);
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

static void DrawRollButton(D20Dialog *d)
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

  if (d->sel == ctrlRoll) {
    Rect ring = r;
    InsetRect(&ring, -3, -3);
    SetColor(BLACK);
    PenSize(1, 2);
    FrameRoundRect(&ring, 6, 6);
    PenSize(1, 1);
  }
}

static void DrawNat(D20Dialog *d)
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

static void DrawResult(D20Dialog *d)
{
  FontInfo info;
  GetFontInfo(&info);
  i16 lh = LineHeight();

  Rect area;
  SetRect(&area, d->asView.bounds.left + 6, d->resultTop - 1,
      d->colCenter*2 - (d->asView.bounds.left + 6), d->resultTop + lh + 1);
  SetBackground(WIN_BG);
  EraseRect(&area);
  if (!d->rolled) return;

  char aBuf[8], bBuf[8];
  *NumToString(d->totalA, aBuf) = 0;

  SetColor(BLACK);
  if (!d->twoDice) {
    MoveTo(d->colCenter - (i16)TextWidth(aBuf)/2, d->resultTop + info.ascent);
    Print(aBuf);
    return;
  }

  // both dice in roll order; box whichever one was kept
  *NumToString(d->totalB, bBuf) = 0;
  i16 aW = (i16)TextWidth(aBuf);
  i16 bW = (i16)TextWidth(bBuf);
  i16 gap = 12;
  i16 ax = d->colCenter - (aW + gap + bW)/2;
  i16 bx = ax + aW + gap;

  MoveTo(ax, d->resultTop + info.ascent);
  Print(aBuf);
  MoveTo(bx, d->resultTop + info.ascent);
  Print(bBuf);

  i16 kx = d->keptA ? ax : bx;
  i16 kw = d->keptA ? aW : bW;
  Rect box;
  SetRect(&box, kx - 3, d->resultTop - 1, kx + kw + 3, d->resultTop + lh + 1);
  FrameRect(&box);
}

static void ComputeRoll(D20Dialog *d)
{
  i32 a = 1 + Random() % 20;
  i32 keptDie;

  if (d->adv || d->dis) {
    i32 b = 1 + Random() % 20;
    d->totalA = a + d->mod;
    d->totalB = b + d->mod;
    // keep higher for advantage, lower for disadvantage, in roll order
    d->keptA = d->adv ? (a >= b) : (a <= b);
    keptDie = d->keptA ? a : b;
    d->twoDice = true;
  } else {
    keptDie = a;
    d->totalA = a + d->mod;
    d->twoDice = false;
  }

  d->nat = keptDie == 20 ? 20 : keptDie == 1 ? 1 : 0;
  d->rolled = true;

  DrawNat(d);
  DrawResult(d);
}

static void D20DialogDraw(View *view)
{
  D20Dialog *d = (D20Dialog*)view;
  DrawWindow(&view->bounds);
  DrawDialogTitle(&view->bounds, d->title);
  DrawControls(d);
  DrawNat(d);
  DrawResult(d);
  DrawRollButton(d);
}

static void Activate(D20Dialog *d)
{
  switch (d->sel) {
  case ctrlMod:
    Run((View*)&d->modCtrl);  // edit in place; commits to d->mod
    DrawControls(d);
    break;
  case ctrlAdv:
    d->adv = !d->adv; if (d->adv) d->dis = false;
    DrawControls(d);
    break;
  case ctrlDis:
    d->dis = !d->dis; if (d->dis) d->adv = false;
    DrawControls(d);
    break;
  }
}

static bool D20DialogInput(View *view, u16 input)
{
  D20Dialog *d = (D20Dialog*)view;

  if (d->animating) {
    AdvanceSprite(dieSprite);
    if (TickCount() >= d->animEnd) {
      d->animating = false;
      d->pressed = false;
      SetSpriteFrame(dieSprite, 0);
      DrawRollButton(d);
      ComputeRoll(d);
    }
    return false;
  }

  if (KeyPressed(BTN_UP) && d->sel > 0) { d->sel--; DrawRollButton(d); PlaceCursor(d); }
  if (KeyPressed(BTN_DOWN) && d->sel < numControls - 1) { d->sel++; DrawRollButton(d); PlaceCursor(d); }

  // the Roll button uses press-and-release; other controls activate on press
  if (d->sel == ctrlRoll) {
    if (KeyPressed(BTN_A)) { d->pressed = true; DrawRollButton(d); }
    if (KeyReleased(BTN_A) && d->pressed) {
      if (!seeded) { SeedRandom(TickCount()); seeded = true; }
      d->animating = true;
      d->animEnd = TickCount() + animTicks;
    }
  } else if (KeyPressed(BTN_A)) {
    Activate(d);
  }

  if (KeyPressed(BTN_B)) return true;
  return false;
}

static void D20DialogActivate(View *view, bool active)
{
  D20Dialog *d = (D20Dialog*)view;

  // The die stays visible while the modifier editor runs over the dialog (only
  // the selection cursor hides); sprites are hidden for good at close, in
  // RunD20Test after Run returns.
  if (!active) {
    if (spritesMade) HideSprite(cursor);
    return;
  }

  if (!spritesMade) {
    dieSprite = NewSprite(&dieDef);
    cursor = NewSprite(&cursorDef);
    spritesMade = true;
  }
  SetSpriteTiles(dieSprite, "d20.gif");
  PlaceSprite(dieSprite, d->colCenter - dieSize/2, d->dieY);
  ShowSprite(dieSprite);
  PlaceCursor(d);
}

static void PrepareDialog(D20Dialog *d)
{
  i16 lh = LineHeight();
  i16 oContentTop = 3 + DialogTitleHeight() + 8;  // border, title bar, pad

  d->dieY = oContentTop;
  d->natTop = d->dieY + dieSize + 4;
  d->resultTop = d->natTop + lh + 4 + 4;
  d->ctrlTop = oContentTop + 4;

  i16 leftBottom = d->resultTop + lh;
  i16 ctrlBottom = d->ctrlTop + 3*ctrlPitch;
  i16 oButtonTop = Max(leftBottom, ctrlBottom) + 2;
  i16 h = oButtonTop + 18 + 10;

  Rect b;
  b.left = SCREEN_W/2 - winWidth/2;
  b.right = b.left + winWidth;
  b.top = SCREEN_H/2 - h/2;
  b.bottom = b.top + h;
  d->asView.bounds = b;

  d->dieY += b.top;
  d->natTop += b.top;
  d->resultTop += b.top;
  d->ctrlTop += b.top;
  d->buttonTop = b.top + oButtonTop;

  d->ctrlLeft = b.right - 16 - CtrlWidth();
  d->colCenter = (b.left + 10 + d->ctrlLeft - 13)/2;

  // a compact value box after the "Mod:" label, with room for the edit arrow
  Rect modBounds;
  i16 modLeft = d->ctrlLeft + (i16)TextWidth("Mod:") + boxGap;
  SetRect(&modBounds, modLeft, d->ctrlTop, modLeft + (i16)TextWidth("+00") + 6, d->ctrlTop + lh + 2);
  InitEditNumView(&d->modCtrl, &modBounds);
  d->modCtrl.data = &d->mod;
  d->modCtrl.getDisplayValue = GetMod;
  d->modCtrl.getEditValue = GetMod;
  d->modCtrl.setValue = SetMod;
  d->modCtrl.showSign = true;

  d->sel = ctrlRoll;
  d->pressed = false;
  d->animating = false;
  d->rolled = false;
  d->nat = 0;
}

void RunD20Test(char *title, i32 modifier)
{
  if (!inited) {
    Rect z = {0, 0, 0, 0};
    InitView((View*)&dialog, &z, D20DialogDraw, D20DialogInput, D20DialogActivate, nil);
    inited = true;
  }
  dialog.title = title;
  dialog.mod = modifier;
  dialog.adv = false;
  dialog.dis = false;

  PrepareDialog(&dialog);
  Run((View*)&dialog);

  if (spritesMade) { HideSprite(dieSprite); HideSprite(cursor); }
}
