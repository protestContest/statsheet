#include "kit.h"
#include "ui.h"
#include "views.h"

/*
A modal yes/no confirm: a message over two buttons. [Left]/[Right] select,
[A] chooses, [B] declines. RunConfirm returns true for the yes button. The
no button sits rightmost and starts selected — the caller words yes as the
action being confirmed ("Cast") and no as the safe out ("Don't Cast"), so
a reflexive [A] never commits the risky path.
*/

#define windowPad 8
#define buttonH   18

typedef struct {
  View asView;
  char *text;
  char *labels[2];  // 0 = yes (left), 1 = no (right, default)
  i16 sel;          // selected button
  bool pressed;
  bool choseYes;
} ConfirmDialog;

static i16 ButtonW(ConfirmDialog *d, i16 n)
{
  return Max(44, (i16)TextWidth(d->labels[n]) + 14);
}

static void ButtonRect(ConfirmDialog *d, i16 n, Rect *out)
{
  i16 right = d->asView.bounds.right - windowPad - 2;
  if (n == 0) right -= ButtonW(d, 1) + 8;
  i16 top = d->asView.bounds.bottom - windowPad - buttonH;
  SetRect(out, right - ButtonW(d, n), top, right, top + buttonH);
}

static void DrawConfirmButtons(ConfirmDialog *d)
{
  FontInfo info;
  GetFontInfo(&info);
  SetBackground(WIN_BG);

  for (i16 n = 0; n < 2; n++) {
    Rect r;
    ButtonRect(d, n, &r);
    bool sel = d->sel == n;
    bool pressed = sel && d->pressed;
    DrawButtonFrame(&r, pressed);
    MoveTo((r.left + r.right)/2 - (i16)TextWidth(d->labels[n])/2,
        (r.top + r.bottom)/2 - LineHeight()/2 + info.ascent);
    if (pressed) Move(0, -1);
    SetColor(WHITE);
    Print(d->labels[n]);
    DrawButtonSelect(&r, sel, WIN_BG);
  }
}

static void ConfirmDraw(View *view)
{
  ConfirmDialog *d = (ConfirmDialog*)view;
  FontInfo info;
  GetFontInfo(&info);

  DrawWindow(&view->bounds);
  SetColor(BLACK);
  MoveTo(view->bounds.left + windowPad + 1, view->bounds.top + windowPad + 1 + info.ascent);
  Print(d->text);
  DrawConfirmButtons(d);
}

static bool ConfirmInput(View *view, u16 input)
{
  ConfirmDialog *d = (ConfirmDialog*)view;

  if ((KeyPressed(BTN_LEFT) && d->sel == 1)
      || (KeyPressed(BTN_RIGHT) && d->sel == 0)) {
    d->sel = 1 - d->sel;
    d->pressed = false;
    DrawConfirmButtons(d);
  }
  if (KeyPressed(BTN_A)) {
    d->pressed = true;
    DrawConfirmButtons(d);
  }
  if (KeyReleased(BTN_A) && d->pressed) {
    d->choseYes = d->sel == 0;
    return true;
  }
  if (KeyPressed(BTN_B)) {
    d->choseYes = false;
    return true;
  }
  return false;
}

bool RunConfirm(char *text, char *yesLabel, char *noLabel)
{
  ConfirmDialog d;
  d.text = text;
  d.labels[0] = yesLabel;
  d.labels[1] = noLabel;
  d.sel = 1;  // the safe out starts selected
  d.pressed = false;
  d.choseYes = false;

  i16 buttonsW = ButtonW(&d, 0) + 8 + ButtonW(&d, 1);
  i16 width = Max((i16)TextWidth(text) + 4, buttonsW + 4) + 2*windowPad;
  i16 height = windowPad + LineHeight() + 6 + buttonH + windowPad;

  Rect bounds;
  bounds.left = SCREEN_W/2 - width/2;
  bounds.top = SCREEN_H/2 - height/2;
  bounds.right = bounds.left + width;
  bounds.bottom = bounds.top + height;
  InitView(&d.asView, &bounds, ConfirmDraw, ConfirmInput, nil, nil);

  Run(&d.asView);
  return d.choseYes;
}
