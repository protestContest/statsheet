#include "ui.h"

void InitUI(void)
{
  SetBackground(BG);
  ClearScreen();
  SetFont("Geneva");
}

void DrawWindow(Rect *bounds)
{
  Rect r = *bounds;
  SetColor(RGB(48,48,48));
  FrameRect(&r);
  InsetRect(&r, 1, 1);
  FrameRect(&r);
  InsetRect(&r, 1, 1);
  SetColor(RGB(90,90,90));
  FrameRect(&r);
  InsetRect(&r, 1, 1);
  SetBackground(WIN_BG);
  EraseRect(&r);
}

// The classic beveled button: rounded corners, highlight/shadow bevel that
// inverts when pressed, dark gray face. The caller draws the label (white,
// centered, nudged up 1px when pressed).
static void DrawButtonUp(Rect *bounds)
{
  Rect r = *bounds;
  SetColor(RGB(48, 48, 48));
  MoveTo(r.left, r.bottom-3);
  LineTo(r.left, r.top+2);
  LineTo(r.left+2, r.top);
  LineTo(r.right-3, r.top);
  LineTo(r.right-1, r.top+2);
  LineTo(r.right-1, r.bottom-3);
  SetColor(BLACK);
  LineTo(r.right-3, r.bottom-1);
  LineTo(r.left+2, r.bottom-1);
  InsetRect(&r, 1, 1);
  SetColor(RGB(128, 128, 128));
  MoveTo(r.left, r.bottom-2);
  LineTo(r.left, r.top+1);
  LineTo(r.left+1, r.top);
  LineTo(r.right-2, r.top);
  SetColor(RGB(48, 48, 48));
  LineTo(r.right-1, r.top+1);
  LineTo(r.right-1, r.bottom-2);
  LineTo(r.right-2, r.bottom-1);
  LineTo(r.left, r.bottom-1);
  InsetRect(&r, 1, 1);
  FillRect(&r, RGB(90, 90, 90));
}

static void DrawButtonDown(Rect *bounds)
{
  Rect r = *bounds;
  InsetRect(&r, 2, 2);
  FillRect(&r, RGB(90,90,90));
  InsetRect(&r, -2, -2);

  SetColor(BLACK);
  MoveTo(r.left, r.bottom-3);
  LineTo(r.left, r.top+2);
  LineTo(r.left+2, r.top);
  LineTo(r.right-3, r.top);

  SetColor(RGB(48,48,48));
  MoveTo(r.left+1, r.bottom-2);
  LineTo(r.left+1, r.top+2);
  LineTo(r.left+2, r.top+2);
  LineTo(r.left+2, r.top+1);
  LineTo(r.right-2, r.top+1);
  LineTo(r.right-1, r.top+2);
  LineTo(r.right-1, r.bottom-3);
  LineTo(r.right-3, r.bottom-1);
  LineTo(r.left+2, r.bottom-1);
  LineTo(r.left+2, r.bottom-2);

  SetColor(RGB(128,128,128));
  MoveTo(r.right-2, r.top+2);
  LineTo(r.right-2, r.bottom-3);
  LineTo(r.right-3, r.bottom-2);
  LineTo(r.left+3, r.bottom-2);
}

void DrawButtonFrame(Rect *bounds, bool pressed)
{
  if (pressed) {
    DrawButtonDown(bounds);
  } else {
    DrawButtonUp(bounds);
  }
}

// A checkbox: a framed square with an X when checked
void DrawCheckbox(Rect *box, bool on)
{
  SetColor(BLACK);
  FrameRect(box);
  if (on) {
    MoveTo(box->left + 1, box->top + 1); LineTo(box->right - 2, box->bottom - 2);
    MoveTo(box->right - 2, box->top + 1); LineTo(box->left + 1, box->bottom - 2);
  }
}

// A button's selection ring: drawn black to select, or repainted in the
// surrounding background color (modal or page) to unselect — so selection
// changes touch only the ring's pixels.
void DrawButtonSelect(Rect *bounds, bool selected, u16 bg)
{
  Rect ring = *bounds;
  InsetRect(&ring, -3, -3);
  SetColor(selected ? BLACK : bg);
  PenSize(1, 2);
  FrameRoundRect(&ring, 6, 6);
  PenSize(1, 1);
}

// The height a dialog title bar occupies below the top border.
i16 DialogTitleHeight(void)
{
  return LineHeight() + 3;
}

// A centered title bar across the top interior of a dialog window, styled like
// the page title bar: dark gray fill, white text, a divider line below.
void DrawDialogTitle(Rect *bounds, char *title)
{
  FontInfo info;
  GetFontInfo(&info);

  Rect bar;
  SetRect(&bar, bounds->left + 3, bounds->top + 3,
      bounds->right - 3, bounds->top + 3 + DialogTitleHeight());
  FillRect(&bar, DK_GRAY);

  PenSize(1, 1);
  SetColor(RGB(56, 64, 56));
  MoveTo(bar.left, bar.bottom - 1);
  LineTo(bar.right - 1, bar.bottom - 1);

  SetColor(WHITE);
  MoveTo((bar.left + bar.right)/2 - (i16)TextWidth(title)/2, bar.top + info.ascent);
  Print(title);
}

void Alert(char *text)
{
  FontInfo info;
  GetFontInfo(&info);
  i16 width = TextWidth(text) + 16;
  i16 height = TextHeight(text) + 16;

  Rect bounds;
  bounds.left = SCREEN_W/2 - width/2;
  bounds.top = SCREEN_H/2 - height/2;
  bounds.right = bounds.left+width;
  bounds.bottom = bounds.top+height;

  DrawWindow(&bounds);
  SetColor(BLACK);
  MoveTo(bounds.left + 9, bounds.top + 9 + info.ascent);
  Print(text);
  SetColor(WHITE);
  MoveTo(bounds.left + 8, bounds.top + 8 + info.ascent);
  Print(text);

  WaitForInput();
  InvalRect(&bounds);
}