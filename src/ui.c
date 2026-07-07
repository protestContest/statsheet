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