#include "ui.h"
#include "kit/canvas.h"
#include "kit/input.h"
#include "kit/sprite.h"
#include "kit/text.h"

// static const SpriteDef hCursorDef = {
//   SpriteSize8x8,
//   1,
//   0,
//   {512}
// };

// static const SpriteDef vCursorDef = {
//   SpriteSize8x8,
//   1,
//   0,
//   {513}
// };

void InitUI(void)
{
  SetBackground(BG);
  ClearScreen();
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
  EraseRect(&bounds);
}

#if 0
void ShowArrows(Rect *bounds, VHSelect selectDir)
{
  if (selectDir == dirH) {
    HideObj(arrowUpObj);
    HideObj(arrowDownObj);
    PlaceObj(arrowLeftObj, bounds->left - 7, bounds->top + (bounds->bottom - bounds->top)/2 - 3);
    ShowObj(arrowLeftObj);
    PlaceObj(arrowRightObj, bounds->right - 1, bounds->top + (bounds->bottom - bounds->top)/2 - 3);
    ShowObj(arrowRightObj);
  } else {
    HideObj(arrowLeftObj);
    HideObj(arrowRightObj);
    PlaceObj(arrowUpObj, bounds->left + (bounds->right - bounds->left)/2 - 4, bounds->top - 6);
    ShowObj(arrowUpObj);
    PlaceObj(arrowDownObj, bounds->left + (bounds->right - bounds->left)/2 - 4, bounds->bottom);
    ShowObj(arrowDownObj);
  }
}

void ShowUpArrow(i16 x, i16 y)
{
  PlaceObj(arrowUpObj, x-4, y);
  ShowObj(arrowUpObj);
}

void ShowDownArrow(i16 x, i16 y)
{
  PlaceObj(arrowDownObj, x-4, y);
  ShowObj(arrowDownObj);
}

void HideArrow(Direction arrow)
{
  switch (arrow) {
  case dirUp:
    HideObj(arrowUpObj);
    break;
  case dirDown:
    HideObj(arrowDownObj);
    break;
  case dirLeft:
    HideObj(arrowLeftObj);
    break;
  case dirRight:
    HideObj(arrowRightObj);
    break;
  }
}

void HideArrows(void)
{
  HideObj(arrowUpObj);
  HideObj(arrowDownObj);
  HideObj(arrowLeftObj);
  HideObj(arrowRightObj);
}

void HideAllObjs(void)
{
  for (u32 i = 0; i < 128; i++) {
    HideObj(i);
  }
}
#endif
