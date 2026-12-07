#include "kit.h"
#include "ui.h"
#include "views.h"

/*
A modal question: a message over a row of buttons. [Left]/[Right] select,
[A] chooses, [B] backs out. RunButtons returns the chosen button, or -1 for
[B], starting on the first. RunConfirm is two of them: yes, and rightmost,
no, where it starts — the caller words yes as the action being confirmed
("Cast") and no as the safe out ("Don't Cast"), so a reflexive [A] never
commits the risky path.
*/

#define windowPad 8
#define buttonH   18

typedef struct {
  View asView;
  char *text;
  char **labels;    // left to right
  i16 num;
  i16 sel;          // selected button
  bool pressed;
  i32 chosen;       // -1: backed out
} ConfirmDialog;

static i16 ButtonW(ConfirmDialog *d, i16 n)
{
  return Max(44, (i16)TextWidth(d->labels[n]) + 14);
}

static void ButtonRect(ConfirmDialog *d, i16 n, Rect *out)
{
  i16 right = d->asView.bounds.right - windowPad - 2;
  for (i16 i = d->num - 1; i > n; i--) right -= ButtonW(d, i) + 8;
  i16 top = d->asView.bounds.bottom - windowPad - buttonH;
  SetRect(out, right - ButtonW(d, n), top, right, top + buttonH);
}

static void DrawConfirmButtons(ConfirmDialog *d)
{
  FontInfo info;
  GetFontInfo(&info);
  SetBackground(WIN_BG);

  for (i16 n = 0; n < d->num; n++) {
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

// the message's lines ("\n" separates them: the damage confirm's changes)
static u32 NumLines(char *text)
{
  u32 n = 1;
  for (char *c = text; *c; c++) n += *c == '\n';
  return n;
}

static i16 WidestLine(char *text)
{
  i16 widest = 0;
  for (char *c = text; *c; ) {
    char line[96];
    u32 n = 0;
    while (*c && *c != '\n' && n < sizeof line - 1) line[n++] = *c++;
    line[n] = 0;
    if (*c == '\n') c++;
    widest = Max(widest, (i16)TextWidth(line));
  }
  return widest;
}

static void ConfirmDraw(View *view)
{
  ConfirmDialog *d = (ConfirmDialog*)view;
  FontInfo info;
  GetFontInfo(&info);

  DrawWindow(&view->bounds);
  SetColor(BLACK);
  i16 y = view->bounds.top + windowPad + 1 + info.ascent;
  for (char *c = d->text; *c; y += LineHeight()) {
    MoveTo(view->bounds.left + windowPad + 1, y);
    while (*c && *c != '\n') DrawChar(*c++);
    if (*c == '\n') c++;
  }
  DrawConfirmButtons(d);
}

static bool ConfirmInput(View *view, u16 input)
{
  ConfirmDialog *d = (ConfirmDialog*)view;

  i16 move = KeyPressed(BTN_LEFT) && d->sel > 0 ? -1
      : KeyPressed(BTN_RIGHT) && d->sel + 1 < d->num ? 1 : 0;
  if (move) {
    d->sel += move;
    d->pressed = false;
    DrawConfirmButtons(d);
  }
  if (KeyPressed(BTN_A)) {
    d->pressed = true;
    DrawConfirmButtons(d);
  }
  if (KeyReleased(BTN_A) && d->pressed) {
    d->chosen = d->sel;
    return true;
  }
  if (KeyPressed(BTN_B)) return true;
  return false;
}

static i32 RunDialog(char *text, char **labels, u32 num, u32 start)
{
  ConfirmDialog d;
  d.text = text;
  d.labels = labels;
  d.num = (i16)num;
  d.sel = (i16)start;
  d.pressed = false;
  d.chosen = -1;

  i16 buttonsW = -8;
  for (i16 i = 0; i < d.num; i++) buttonsW += ButtonW(&d, i) + 8;
  i16 width = Max(WidestLine(text) + 4, buttonsW + 4) + 2*windowPad;
  width = Min(width, SCREEN_W);
  i16 height = windowPad + (i16)NumLines(text)*LineHeight() + 6 + buttonH + windowPad;

  Rect bounds;
  bounds.left = SCREEN_W/2 - width/2;
  bounds.top = SCREEN_H/2 - height/2;
  bounds.right = bounds.left + width;
  bounds.bottom = bounds.top + height;
  InitView(&d.asView, &bounds, ConfirmDraw, ConfirmInput, nil, nil);

  Run(&d.asView);
  return d.chosen;
}

i32 RunButtons(char *text, char **labels, u32 num)
{
  return RunDialog(text, labels, num, 0);
}

bool RunConfirm(char *text, char *yesLabel, char *noLabel)
{
  char *labels[] = {yesLabel, noLabel};
  return RunDialog(text, labels, 2, 1) == 0;
}
